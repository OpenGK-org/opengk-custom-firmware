/*
 * IVVT solenoid magnet temperature model, the driver torque-request
 * factors (pedal/TPS and the minimum from the air mass) and the indicated
 * torque limits. Replaces driv.a66.
 *
 * The flag bit is written with _putbit (BSET/BCLR), as in the assembly:
 * compiler issue 33. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_TMag_IVVT(void) __asm__("CALC_TMAG_IVVT");
void Calc_TMag_IVVT_Slv(void) __asm__("CALC_TMAG_IVVT_SLV");
void Calc_Fac_TQ_Req_TPS(void) __asm__("CALC_FAC_TQ_REQ_TPS");
void Calc_TQI_Max(void) __asm__("CALC_TQI_MAX");

#define BIT(n) (1U << (n))
#define TST(w, n) (((w) & BIT(n)) != 0)
#define ivvt_c21c ZS_U8(lv_ivvt_c21c)

/* descriptors in page 28H */
#define IP_TMAG_IVVT       IP3D(0x45F2)  /* over toil, tco */
#define IP_FAC_DRIV_PAS    IP3D(0x45FE)  /* over n_fil_driv, pv_av_h */
#define IP_FAC_DRIV_ACT    IP3D(0x460A)  /* over n_C93C, pv_av_h */
#define IP_FAC_DRIV_AT     IP3D(0x4616)  /* over n_C93C, pv_av_h */
#define IP_TQI_MIN_MAF     IP3D(0x4622)  /* over n_32, maf_min_cor */
#define IP_TQI_REF_MAX     IP3D(0x462E)  /* over n_32, maf_max_cor */

void Calc_TMag_IVVT(void)
{
    tmag_ivvt = Get_IP_Byte_3D_Table_DWord_XByte_YByte(IP_TMAG_IVVT, toil, tco);
}

/* the same; bit 9 of lv_act_cle_slv_ivvt is set when tmag_ivvt moved to
   another breakpoint of the magnet temperature axis (kept in
   lv_ivvt_c21c), cleared otherwise */
void Calc_TMag_IVVT_Slv(void)
{
    tmag_ivvt = Get_IP_Byte_3D_Table_DWord_XByte_YByte(IP_TMAG_IVVT, toil, tco);
    if (TST(lv_act_cle_slv_ivvt, 9))
        _putbit(0, lv_act_cle_slv_ivvt, 9);
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tmag_ivvt_1_ivvt), tmag_ivvt);
    if (ZS_U8(ip_idx) != ivvt_c21c) {
        _putbit(1, lv_act_cle_slv_ivvt, 9);
        ivvt_c21c = ZS_U8(ip_idx);
    }
}

/* the torque-request factor from the pedal: the automatic map (abs_def
   bit 4), or the active and passive maps blended by the vehicle-speed
   slope fac_slop_driv */
static void fac_pv(void)
{
    if (TST(abs_def, 4) && lc_inh_fac_tq_req_driv_at == 0) {
        fac_tq_req_driv_at = Get_IP_Word_3D_Table_DWord_XWord_YWord(IP_FAC_DRIV_AT,
                                                                    n_C93C, pv_av_h);
        fac_tq_req_pv = fac_tq_req_driv_at;
        return;
    }
    n_fil_driv = Interp_U16(n_fil_driv, n_C93C, (unsigned)c_fil_n_driv << 8);
    fac_tq_req_driv_pas = Get_IP_Word_3D_Table_DWord_XWord_YWord(IP_FAC_DRIV_PAS,
                                                                 n_fil_driv, pv_av_h);
    fac_tq_req_driv_act = Get_IP_Word_3D_Table_DWord_XWord_YWord(IP_FAC_DRIV_ACT,
                                                                 n_C93C, pv_av_h);
    if (vs < c_vs_thd_min)
        fac_slop_driv = sub_r12_r13_rets_r4(fac_slop_driv, c_fac_slop_driv_dec);
    else if (vs > c_vs_thd_max)
        fac_slop_driv = Add_r12_r13_Return_r4(fac_slop_driv, c_fac_slop_driv_inc);
    fac_tq_req_pv = Interp_U16(fac_tq_req_driv_act, fac_tq_req_driv_pas, fac_slop_driv);
}

/* the minimum factor that keeps the torque at the minimum from the air
   mass, faded in over the pedal up to c_pv_thd_fac_tq_req_red */
static void fac_min_maf(void)
{
    unsigned f, m, d;

    if (pv_av_h == 0) {
        fac_tq_req_min_maf = 0;
        return;
    }
    f = Mul_Q15_Sat(c_fac_tqi_min_maf, Mul_Q15_Sat(eff_iga_bas_cor, eff_lamb_bas_cor));
    tqi_min_maf = Mul_Q15_Sat_Signed(
        (int)Get_IP_Word_3D_Table_DWord_XWord_YByte(IP_TQI_MIN_MAF, n_32, maf_min_cor), f);
    tq_min_clu_maf = Sat_Add_S16(tqi_min_maf, tq_loss_req_clu);
    m = (unsigned)Max0_S16(Sat_Sub_S16(tq_min_clu_maf, tq_min_clu));
    d = (unsigned)Max0_S16(Sat_Sub_S16(tq_max_clu, tq_min_clu));
    fac_tq_req_min_maf_1 = multipied_r12_r13_UGT_r14_rets_r4(m, 0x8000, d);
    d = c_pv_thd_fac_tq_req_red > 1 ? c_pv_thd_fac_tq_req_red : 1;
    f = Min_U16(0x8000, multipied_r12_r13_UGT_r14_rets_r4(pv_av_h, 0x8000, d));
    fac_tq_req_min_maf = Mul_Q15_Sat(f, fac_tq_req_min_maf_1);
}

/* With the TPS failed (lv_err_tps_det bit 5) the factor is the one that
   gives the base torque over the clutch range (at least the calibrated
   minimum), 0 below the pedal threshold; otherwise the pedal factor, at
   least the air-mass minimum. */
void Calc_Fac_TQ_Req_TPS(void)
{
    int range;
    long s;

    fac_pv();
    if (!TST(lv_err_tps_det, 5)) {
        fac_min_maf();
        fac_tq_req_driv = fac_tq_req_pv > fac_tq_req_min_maf ? fac_tq_req_pv
                                                             : fac_tq_req_min_maf;
        return;
    }
    if (pv_av_h <= c_pv_thd_fac_tq_req_tps_lih) {
        fac_tq_req_tps_lih = 0;
    } else {
        range = Sat_Sub_S16(tq_max_clu, tq_min_clu);
        if (range <= 0) {
            fac_tq_req_tqi_bas = 0xFFFF;
        } else {
            s = (long)tqi_bas + tq_loss - tq_min_clu;
            if (s <= 0)
                fac_tq_req_tqi_bas = 0;
            else
                fac_tq_req_tqi_bas = Div_U32_U16_Round((unsigned long)s << 15,
                                                       (unsigned)range);
        }
        fac_tq_req_tps_lih = fac_tq_req_tqi_bas > c_fac_tq_req_tqi_bas_min
                                 ? fac_tq_req_tqi_bas : c_fac_tq_req_tqi_bas_min;
    }
    fac_tq_req_driv = fac_tq_req_tps_lih;
}

/* the reference maximum over n_32 and the air mass, the full-load factor,
   the losses and the base efficiency */
void Calc_TQI_Max(void)
{
    tqi_ref_max = (int)Get_IP_Word_3D_Table_DWord_XWord_YByte(IP_TQI_REF_MAX, n_32, maf_max_cor);
    tqi_max = Mul_Q15_Sat_Signed(tqi_ref_max, c_tqi_fac_fl);
    tq_max_clu = Sat_Add_S16(tqi_max, tq_loss_req_clu);
    tqi_bas_max = Mul_Q15_Sat_Signed(tqi_ref_max, eff_tot_bas);
}
