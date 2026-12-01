/*
 * Minimum clutch torque, driver torque request and gear-shift torque
 * reduction. Replaces tq_gs.a66.
 *
 * The flag bits are written with _putbit (BSET/BCLR), as in the assembly:
 * compiler issue 33. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_TQ_Min_Clu(void) __asm__("CALC_TQ_MIN_CLU");
void Init_TQ_Lamb_Defaults(void) __asm__("INIT_TQ_LAMB_DEFAULTS");
void Reset_Df748_14e(void) __asm__("RESET_DF748_14E");
void Calc_TQI_Req_Driv(void) __asm__("CALC_TQI_REQ_DRIV");
void Reset_tqi_gs_slow_dec_196(void) __asm__("RESET_TQI_GS_SLOW_DEC_196");
void Calc_TQI_GS_FAST_DEC(void) __asm__("CALC_TQI_GS_FAST_DEC");

#define BIT(n) (1U << (n))
#define TST(w, n) (((w) & BIT(n)) != 0)

/* descriptors in page 28H */
#define IP_FAC_N_DIF_IS  IP2D(0x4B6E)   /* over n_sp_is_ratio */
#define IP_TQI_MIN_PU    IP3D(0x4B76)   /* over n_32, tco */
#define IP_TQI_MIN_AMP   IP2D(0x4B82)   /* over amp */
#define IP_TQI_GS_DEC    IP3D(0x4B8A)   /* over n_32, lv_iga_cc2b */
#define IP_TQI_GS_DEC_ASR IP3D(0x4B96)

#define tq_ctr ZS_U8(lv_tq_c32a)

/* a map value without its 8000h offset */
static inline __attribute__((always_inline)) int ofs(unsigned v)
{
    return (int)(v + 0x8000U);
}

/* While the pull-up (lv_ast bit 5) holds and neither start bit of lv_pl is
   set, the counter lv_tq_c32a counts 1-3 and the torques are computed on
   0 only (every fourth call); otherwise every call. The minimum clutch
   torque is the start torque, the pull-up torque tq_min_clu_2 or the loss
   (at start). */
void Calc_TQ_Min_Clu(void)
{
    int f, t;

    if (TST(lv_cdn_diag_maf_dif_ch_int, 14) || !TST(lv_ast, 5) || TST(lv_pl, 1) ||
        TST(lv_pl, 2)) {
        tq_ctr = 0;
    } else {
        tq_ctr++;
        if (tq_ctr == 4)
            tq_ctr = 0;
    }
    if (tq_ctr != 0)
        return;
    f = ofs(Get_IP_Word_2D_Table_DWord_YWord(IP_FAC_N_DIF_IS, n_sp_is_ratio));
    fac_n_dif_is = f > (int)0xF000 ? f : (int)0xF000;
    tq_min_clu_1 = Sat_Add_S16(tq_conv, MulDiv_S16_Sat_v2(
        Sat_Sub_S16(tq_conv, tq_loss_req_clu), fac_n_dif_is, 0x1000));
    t = (int)Get_IP_Word_3D_Table_DWord_XByte_YByte(IP_TQI_MIN_PU, n_32, tco);
    tqi_min_req_pu = Sat_Add_S16(t, ofs(Get_IP_Word_2D_Table_DWord_YWord(IP_TQI_MIN_AMP, amp)));
    tq_min_req_pu = Sat_Add_S16(tqi_min_req_pu, tq_loss_req_clu);
    t = tq_min_req_pu > tq_min_clu_1 ? tq_min_req_pu : tq_min_clu_1;
    tq_min_clu_2 = Sat_Add_S16(t, tq_dif_i_is);
    if (TST(lv_cdn_diag_maf_dif_ch_int, 11))
        _putbit(0, lv_ast, 5);
    else if ((n_dif_st <= c_n_dif_tq_st_1 && tq_st < tq_min_clu_2) ||
             n_dif_st <= c_n_dif_tq_st_2)
        _putbit(1, lv_ast, 5);
    if ((lc_inh_pu_req == 0 && TST(lv_pl, 1)) || TST(lv_pl, 2))
        tq_min_clu = tq_loss;
    else if (TST(lv_ast, 5))
        tq_min_clu = tq_min_clu_2;
    else
        tq_min_clu = tq_st;
}

void Init_TQ_Lamb_Defaults(void)
{
    ZS_U16(lv_lam_f74e) = 0x8000;
    ZS_U16(lamb_mv) = 0x400;
    lamb_sp = 0x400;
    ZS_U16(lv_lam_f74a) = 0xFFFF;
    ZS_U8(lv_lam_f495) = 0x61;
    _putbit(1, lv_ast, 6);
    ZS_U8(lv_lam_f494) = 0;
    ZS_U8(lv_lam_c32b) = 0;
    _putbit(1, lv_ast, 9);
    _putbit(1, lv_fcut_fast, 4);
    ZS_U16(lv_lam_f754) = 0x7FFF;
    ZS_U16(lv_lam_f740) = 0x7FFF;
    ZS_U16(lamb_mv_max) = 0x7FFF;
    ZS_U16(lv_lam_cd44) = 0x400;
    _putbit(0, lv_lam_fd2c, 8);
    eff_egr_hom = 0x8000;
    _putbit(0, lv_lam_fd2c, 9);
    _putbit(0, lv_lam_fd2c, 13);
    ZS_U16(lv_lam_f756) = 0;
    _putbit(0, lv_lam_fd2c, 14);
    ZS_U16(lv_lam_f758) = 0x8000;
    _putbit(0, lv_lam_fd2c, 10);
}

void Reset_Df748_14e(void)
{
    ZS_S16(g_f748) = tq_max_clu;
    _putbit(TST(lv_ch, 3), lv_lam_fd2c, 15);
    _putbit(TST(lv_ch, 3), lv_ast, 10);
    isapwm = opg_av_isa;
}

/* the clutch request above the losses, at least 0 */
void Calc_TQI_Req_Driv(void)
{
    int d;

    tqi_req_tra_slow = tqi_req_tra;
    d = Sat_Sub_S16(tq_req_clu, tq_loss);
    tqi_req_driv = d > 0 ? (unsigned)d : 0;
}

void Reset_tqi_gs_slow_dec_196(void)
{
    tqi_gs_slow_dec = 0x7FFF;
    tqi_gs_fast_dec = 0x7FFF;
    tqi_gs_slow_inc = 0;
    tqi_gs_fast_inc = 0;
}

/* The fast gear-shift reduction (lv_asr_act bit 1) while the transmission
   asks (abs_def bit 2, tqi_tcu_can below FFh; in gears 2-3 under condition
   bit 14): at least the map over n_32 and lv_iga_cc2b (the ASR map under
   an ASR request). 7FFFh (none) otherwise. */
void Calc_TQI_GS_FAST_DEC(void)
{
    const struct ip3d *m;

    if (!TST(lv_cdn_diag_maf_dif_ch_int, 11) && !TST(lv_pl, 4) &&
        (!TST(lv_cdn_diag_maf_dif_ch_int, 14) || tar_gc == 3 || tar_gc == 2) &&
        TST(abs_def, 2) && tqi_tcu_can < 0xFF) {
        _putbit(1, lv_asr_act, 1);
        m = TST(lv_asr_req, 4) || TST(lv_asr_req, 7) ? IP_TQI_GS_DEC_ASR : IP_TQI_GS_DEC;
        tqi_gs_fast_dec = Max_U16(tqi_gs_req, Get_IP_Word_3D_Table_DWord_XByte_YByte(
            m, n_32, ZS_U8(lv_iga_cc2b)));
        return;
    }
    _putbit(0, lv_asr_act, 1);
    tqi_gs_fast_dec = 0x7FFF;
}
