/*
 * MAF sensor range DTC (record 0D0ECH) and the MAF/throttle ratio
 * monitors' conditions: the release (lv_err_maf_tps_ratio_2 bit 2), the
 * throttle direction (bit 3), the ratio window (lv_amp_ad_rst bit 15),
 * the choice between the two plausibility monitors (bit 4) and the idle
 * actuator opening limit. Replaces maf_tps.a66. The assembly's BCMP/BMOV
 * PSW.V copies the OR of two bits. lv_tps_f78f is the high byte of
 * tps_ad_mmv_is (volatile here, see tps_mmv.c). Callers read no registers
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Reset_sum_maf_tps_plaus_diag_2_9f0(void) __asm__("RESET_SUM_MAF_TPS_PLAUS_DIAG_2_9F0");
void Diag_MAF_Sensor(void) __asm__("DIAG_MAF_SENSOR");
void Diag_MAF_TPS_Ratio(void) __asm__("DIAG_MAF_TPS_RATIO");
void DTC_Update_Debounced(unsigned rec, unsigned dtc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED");
void Diag_MAF_TPS_Plaus_1(void) __asm__("DIAG_MAF_TPS_PLAUS_1");
void Diag_MAF_TPS_Plaus_2(void) __asm__("DIAG_MAF_TPS_PLAUS_2");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define err2 lv_err_maf_tps_ratio_2
#define amp lv_amp_ad_rst
#define ad_hi (*(volatile unsigned char *)lv_tps_f78f__addr)
#define cyc ZS_U8(lv_maf_c387)

static void dtc_maf_range(void)
{
    DTC_Update_Debounced(0xD0EC, 0x525A, c_abc_inc_maf, c_abc_max_maf);
    _putbit(TST(dtc_status_work, 6), lv_cam_err, 2);
    if (ZS_U8(lv_maf_d0f6) & 0x20)
        ZS_U16(dtc_grp_maf_dif) &= 0xFFFB;
}

static void either_dtc(void)
{
    _putbit(TST(lv_cam_err, 3) || TST(lv_cam_err, 1), amp, 14);
}

void Reset_sum_maf_tps_plaus_diag_2_9f0(void)
{
    sum_maf_tps_plaus_diag_2 = 0;
    sum_maf_tps_plaus_diag_1 = 0;
    sum_lam_plaus_diag_2 = 0;
    sum_lam_plaus_diag_1 = 0;
    _putbit(1, err2, 3);
    _putbit(1, err2, 4);
    either_dtc();
    opg_sp_lim_isa = 0xFFFF;
    cyc = c_cycnr_opg_lim_isa;
}

void Diag_MAF_Sensor(void)
{
    if (TST(can_fd58, 9) && !TST(lv_cdn_diag_maf_dif_ch_int, 11) && !TST(lv_pl, 4) &&
        TST(can_fd58, 11) &&
        !(ZS_U8(g_f4c4) == 2 && TST(lv_dur_igc_0_err, 14) && (ZS_U8(g_f4c3) == 4 || ZS_U8(g_f4c3) == 1))) {
        if (maf_kgh_mes > c_maf_max_diag) {
            ZS_U8(dtc_test_result) = 1;
            dtc_maf_range();
        } else if (n_32 >= c_n_min_maf_diag && n_32 <= c_n_max_maf_diag) {
            if (maf_kgh_mes < c_maf_min_diag)
                ZS_U8(dtc_test_result) = 6;
            dtc_maf_range();
        } else if (ZS_U8(obd_ff_ctl) & 1) {
            dtc_maf_range();
        }
    }
    _putbit(ZS_U8(lv_maf_d0ed) != 0, amp, 11);
}

/* the cylinder charge against the full-load MAF over the ratio limits
   (lv_amp_ad_rst bit 15), the throttle direction choosing which */
static int ratio_out(void)
{
    if (!TST(err2, 3) ||
        Get_IP_Word_2D_Table_DWord_YByte(IP2D(0x500A), n_32) < tps_seg) {
        if (Read_MulDiv_MD(maf_max_tot, c_fac_ratio_max) < maf_cyl_stk &&
            Read_MulDiv_MD(maf_max_tot, c_fac_ratio_max_diag) > maf_mes)
            return 1;
    }
    return TST(err2, 3) && Read_MulDiv_MD(maf_max_tot, c_fac_ratio_min) > maf_cyl_stk &&
           Read_MulDiv_MD(maf_max_tot, c_fac_ratio_min_diag) < maf_mes;
}

void Diag_MAF_TPS_Ratio(void)
{
    if (n_32 <= c_n_min_ratio_chk || !TST(can_fd58, 12)) {
        _putbit(0, err2, 2);
    } else if (TST(lv_cps_err, 5) || TST(lv_cps_err, 6) || TST(lv_err_tps_det, 4) || TST(amp, 11) ||
               TST(lv_dur_igc_0_err, 13) || TST(lv_dur_igc_0_err, 14) || TST(lv_cam_err, 10) ||
               TST(lv_cam_err, 11) || TST(lv_cam_err, 12) || TST(lv_cam_err, 13) ||
               TST(lv_cam_err, 14) || TST(lv_lam_lim_1_err, 0) || TST(lv_lam_lim_1_err, 1)) {
        _putbit(0, err2, 2);
        ZS_U16(dtc_grp_tco) &= 0xFFF5;
    } else {
        _putbit(1, err2, 2);
    }

    if (tps_grd_sam > c_tps_grd_tra && TST(err2, 3))
        _putbit(0, err2, 3);
    if (Sat_Add_S16(tps_grd_sam, c_tps_grd_tra) < 0 && !TST(err2, 3))
        _putbit(1, err2, 3);

    _putbit(TST(err2, 2) && sum_maf_tps_plaus_diag_2 <= c_sum_maf_tps_plaus_min_diag_2 && ratio_out(),
            amp, 15);
    _putbit(TST(err2, 2) && sum_maf_tps_plaus_diag_1 == 0 &&
            Abs_S16(maf_mdl_dif) > Get_IP_Word_2D_Table_DWord_YByte(IP2D(0x5012), n_32),
            err2, 0);
    _putbit(TST(amp, 15) && (unsigned char)sub_r12_13_ret_r4(ZS_U8(tps_mes), ad_hi) > c_tps_max_ratio,
            err2, 1);

    if (TST(err2, 4)) {
        Diag_MAF_TPS_Plaus_1();
    } else if (c_sum_maf_tps_plaus_min_diag_2 >= c_sum_maf_tps_plaus_max_diag_2 || !TST(amp, 15)) {
        Diag_MAF_TPS_Plaus_2();
    } else {
        _putbit(1, err2, 4);
        _putbit(0, err2, 0);
        sum_maf_tps_plaus_2 = 0;
        sum_maf_tps_plaus_diag_2 = 0;
        sum_lam_plaus_diag_2 = 0;
        Diag_MAF_TPS_Plaus_1();
    }
    either_dtc();

    /* the idle actuator opening limit while the MAF falls short of the model */
    if ((int)(Get_IP_Word_2D_Table_DWord_YByte(IP2D(0x5026), n_32) + 0x8000U) > maf_mdl_dif) {
        if (cyc != 0)
            cyc--;
    } else {
        cyc = c_cycnr_opg_lim_isa;
    }
    if (cyc != 0 && ar_red_dif_rel >= c_ar_red_dif_rel_opg_lim_isa)
        opg_sp_lim_isa = 0xFFFF;
    else if (n_C93C > n_sp_is)
        opg_sp_lim_isa = Get_IP_Word_3D_Table_DWord_XByte_YWord(IP3D(0x501A), tps_av, tco);
    else
        opg_sp_lim_isa = 0xFFFF;
}
