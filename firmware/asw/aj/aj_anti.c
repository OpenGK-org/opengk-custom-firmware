/*
 * Anti-jerk control: the reference speed from the clutch torque and the
 * vehicle mass (n_ref_aj, 32 bits in n_ref_aj_lo / n_ref_aj_sword_1_), its
 * difference from the engine speed band-pass filtered (a second-order
 * filter with c_fil_aj_*: n_dif_ref_lpf_aj and its history n_dif_ref_aj_x1..
 * cd90), the torque intervention tq_dif_aj, and the activation logic
 * (lv_act_aj bits 1-5). Replaces aj_anti.a66. The assembly multiplied the
 * inverse mass (16 bits) by the sign-extended torque through mul32
 * (session.a66, operands in R4/R5 and R10/R11): its low 32 bits, computed
 * here as the unsigned product less factor << 16 for a negative torque.
 * Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "tables.h"
#include "cal.h"
#include "rt.h"
#include "asw/aj/aj.h"
#include "bits.h"

#define aj lv_act_aj
#define S16(n) ZS_S16(n)

/* a factor by gear (automatic or manual) from a far table */
static unsigned by_gear(unsigned at_off, unsigned at_pag, unsigned mt_off, unsigned mt_pag)
{
    if (TST(abs_def, 4)) {
        Get_Byte_Y_Axis(CAL_AT(ldpm_gr_at_2), gr_at);
        return Read_Word_Far(at_off, at_pag);
    }
    Get_Byte_Y_Axis(CAL_AT(ldpm_gr_mt_2), gr_mt);
    return Read_Word_Far(mt_off, mt_pag);
}

/* mul32 of (0:fac) and the sign-extended t: the low 32 bits */
static long mul_fac(unsigned fac, int t)
{
    unsigned long p = (unsigned long)fac * (unsigned)t;

    if (t < 0)
        p -= (unsigned long)fac << 16;
    return (long)p;
}

static int clamp16(long y)
{
    return y > 0x7FFF ? 0x7FFF : y < -0x8000L ? (int)0x8000 : (int)y;
}

void Calc_AntiJerk_Filt(void)
{
    if (TST(lv_cdn_diag_maf_dif_ch_int, 11)) {
        n_dif_ref_aj = 0;
        S16(n_dif_ref_aj_x1) = 0;
        n_dif_ref_lpf_aj = 0;
        S16(n_dif_ref_lpf_aj_y1) = 0;
        return;
    }
    if (TST(aj, 2)) {
        n_ref_aj_sword_1_ = n_eng;
        S16(n_ref_aj_lo) = 0;
        n_dif_ref_aj = 0;
        S16(n_dif_ref_aj_x1) = 0;
        n_dif_ref_lpf_aj = 0;
        S16(n_dif_ref_lpf_aj_y1) = 0;
    } else {
        int t, inter, x1, y1, y2;
        long n_ref, y;

        tq_fast_clu = Sat_Add_S16(tqi_fast, tq_loss);
        tq_mdl_de_aj = MulDiv_S16_Sat(n_dif_ref_aj, by_gear(CAL_AT(id_fac_tq_de_aj_at), CAL_AT(id_fac_tq_de_aj_mt)),
                                      0x100);
        t = Sat_Sub_S16(tq_fast_clu, tq_mdl_de_aj);
        n_ref = Asr_S32(mul_fac(by_gear(CAL_AT(id_fac_inv_veh_mass_at), CAL_AT(id_fac_inv_veh_mass_mt)), t), 5);
        n_ref = Sat_Add_S32(n_ref, (long)((unsigned long)(unsigned)n_ref_aj_sword_1_ << 16 |
                                          ZS_U16(n_ref_aj_lo)));
        ZS_U16(n_ref_aj_lo) = (unsigned)n_ref;
        n_ref_aj_sword_1_ = (int)((unsigned long)n_ref >> 16);

        S16(n_dif_ref_aj_x2) = S16(n_dif_ref_aj_x1);
        S16(n_dif_ref_aj_x1) = n_dif_ref_aj;
        inter = Sat_Sub_S16_Min(n_ref_aj_sword_1_, n_eng);
        n_dif_ref_aj_inter = inter;
        n_dif_ref_aj = inter > 0x1FF ? 0x1FF : inter < -0x200 ? -0x200 : inter;

        /* the second-order filter: inputs n_dif_ref_aj and its last two,
           outputs the last two (y1, y2) */
        y2 = S16(n_dif_ref_lpf_aj_y1);
        y1 = n_dif_ref_lpf_aj;
        S16(n_dif_ref_lpf_aj_y2) = y2;
        S16(n_dif_ref_lpf_aj_y1) = y1;
        x1 = S16(n_dif_ref_aj_x1);
        /* summed modulo 2^32 as the assembly's ADD/ADDC (no signed overflow) */
        y = (long)((unsigned long)((long)c_fil_aj_inp_0 * n_dif_ref_aj) +
                   (unsigned long)((long)c_fil_aj_inp_1 * x1) +
                   (unsigned long)((long)c_fil_aj_inp_2 * S16(n_dif_ref_aj_x2)) -
                   (unsigned long)((long)c_fil_aj_out_1 * y1) - (unsigned long)((long)c_fil_aj_out_2 * y2));
        n_dif_ref_lpf_aj = clamp16(Asr_S32(y, 14));
    }

    n_dif_aj = Sat_Sub_S16(n_dif_ref_aj, n_dif_ref_lpf_aj >> 6);
    if (!TST(aj, 1)) {
        tq_dif_aj = 0;
    } else {
        unsigned char gear = TST(abs_def, 4) ? 8 : gr_mt > 7 ? 7 : gr_mt;
        int r = MulDiv_S16_Sat_v2(n_dif_aj,
                                  Get_IP_Word_3D_Table_DWord_XByte_YByte(IP3D(ip3d_fac_tq_aj__near), n_32, gear) + 0x8000U,
                                  0x200);

        tq_dif_aj = r >= c_tq_dif_aj_max_thd || r <= c_tq_dif_aj_min_thd ? r : 0;
    }
}

void Calc_Act_AJ(void)
{
    unsigned char mode;

    if (TST(lv_cdn_diag_maf_dif_ch_int, 11))
        return;
    _putbit(TST(lv_cam_err, 6) || TST(lv_cam_err, 5) || TST(lv_cam_err, 7) || TST(lv_cam_err, 8) ||
            (lv_dur_igc_0_err & 0xFF) || TST(lv_er_carb_b4, 4) || TST(lv_er_carb_b4, 5), aj, 3);
    _putbit(!((lc_aj_inh_dt != 0 || TST(lv_ch, 6)) && !TST(lv_asr_req, 4) && !TST(lv_asr_req, 5) &&
              !TST(lv_iga_tra_knk, 12) && (lc_aj_inh_at != 0 || !TST(abs_def, 4))),
            aj, 5);
    if (ZS_U8(lv_act_aj_5_prev) != 0 && !TST(aj, 5)) {
        ZS_U8(t_pas_aj_dly) = c_t_pas_aj_dly;
        _putbit(1, aj, 2);
    } else {
        _putbit(0, aj, 2);
    }

    if (ZS_U8(t_pas_aj_dly) != 0) {
        ZS_U8(t_pas_aj_dly)--;
    } else {
        switch (c_mod_aj_act) {
        case 1: mode = 1; break;
        case 3: mode = TST(lv_cdn_diag_vs_plaus, 6); break;
        case 4: mode = TST(lv_cdn_diag_vs_plaus, 5); break;
        default: mode = 0; break;
        }
        _putbit(!TST(aj, 5) && !TST(aj, 3) && !TST(lv_dc_rbm, 10) && n_eng < c_n_thd_max_aj &&
                n_eng > c_n_thd_min_aj && mode != 0, aj, 4);
    }

    if (ZS_U8(aj_act_max_end) != 0 || !TST(aj, 4)) {
        _putbit(0, aj, 1);
        ZS_U8(aj_act_max_end) = 0;
        ZS_U16(tmr_act_max_aj) = 0;
    } else {
        if (TST(abs_def, 4)) {
            S16(n_dif_aj_thd_ac) = Get_Word_2D_Table_DWord_YByte(IP2D(ip2d_n_dif_aj_thd_ac_at__near), gr_at);
            S16(n_dif_aj_thd_deacc) = Get_Word_2D_Table_DWord_YByte(IP2D(ip2d_n_dif_aj_thd_deacc_at__near), gr_at);
        } else {
            S16(n_dif_aj_thd_ac) = Get_Word_2D_Table_DWord_YByte(IP2D(ip2d_n_dif_aj_thd_ac_mt__near), gr_mt);
            S16(n_dif_aj_thd_deacc) = Get_Word_2D_Table_DWord_YByte(IP2D(ip2d_n_dif_aj_thd_deacc_mt__near), gr_mt);
        }
        if (n_dif_aj < S16(n_dif_aj_thd_ac) || n_dif_aj > S16(n_dif_aj_thd_deacc))
            _putbit(1, aj, 1);
    }
    if (TST(aj, 1) && ZS_U8(lv_act_aj_1_prev) == 0)
        ZS_U16(tmr_act_max_aj) = c_t_act_max_aj;
    ZS_U8(lv_act_aj_5_prev) = TST(aj, 5);
    ZS_U8(lv_act_aj_1_prev) = TST(aj, 1);
}
