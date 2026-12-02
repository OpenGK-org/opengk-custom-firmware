/*
 * The idle actuator during catalyst heating with an ignition coil
 * fault (isapwm_lih, opg_av_lih_isa), the idle speed deviation DTCs
 * (records 0D450H high, 0D442H low) and the purge valve close request
 * (lv_cp_set_close bit 0) on any of the faults that falsify the purge
 * diagnosis. L_CD90C, a pointer-table target, is an empty function as it
 * was in the assembly. Replaces isapwm.a66. Callers read no registers
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_IGC_Dur_Fault(void) __asm__("CALC_IGC_DUR_FAULT");
void L_CD90C(void) __asm__("L_CD90C");
void Calc_ISA_CatHeat(void) __asm__("CALC_ISA_CATHEAT");
void Diag_IGC_Dur(void) __asm__("DIAG_IGC_DUR");
void CanPurge_Set_Close(void) __asm__("CANPURGE_SET_CLOSE");
void DTC_Update_Debounced(unsigned rec, unsigned dtc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define coil1 ZS_U8(g_f4c3)
#define coil2 ZS_U8(g_f4c4)
#define dly ZS_U8(lv_iga_cf8e)

void Calc_IGC_Dur_Fault(void)
{
    if (TST(lv_dur_igc_0_err, 13))
        coil1 = ZS_U8(g_d426) & 0x0F;
    if (TST(lv_dur_igc_0_err, 14))
        coil2 = ZS_U8(g_d434) & 0x0F;
}

void L_CD90C(void)
{
}

static void set_lih(unsigned isa, unsigned opg)
{
    isapwm_lih = isa;
    opg_av_lih_isa = opg;
}

void Calc_ISA_CatHeat(void)
{
    unsigned char a = coil1, b = coil2;

    _putbit(0, lv_cat_diag_inh_1, 15);
    if (a != 0) {
        _putbit(1, lv_cat_diag_inh_1, 15);
        if (b != 0) {
            if ((a & 2) && (b & 2))
                set_lih(c_isapwm_isa_diag_4, c_opg_av_lih_isa_4);
            else
                set_lih(c_isapwm_isa_diag_2, c_opg_av_lih_isa_2);
        } else if (coil1 & 2) {
            set_lih(c_isapwm_isa_diag_1, c_opg_av_lih_isa_1);
        } else {
            set_lih(c_isapwm_isa_diag_3, c_opg_av_lih_isa_3);
        }
    } else if (b != 0) {
        _putbit(1, lv_cat_diag_inh_1, 15);
        if (b & 2)
            set_lih(c_isapwm_isa_diag_3, c_opg_av_lih_isa_3);
        else
            set_lih(c_isapwm_isa_diag_4, c_opg_av_lih_isa_4);
    } else {
        set_lih(0, 0);
    }
}

static void dtc_high(void)
{
    DTC_Update_Debounced(0xD450, 0x57AE, c_abc_inc_isapwm_h, c_abc_max_isapwm_h);
    _putbit(TST(dtc_status_work, 6), lv_ecu_err, 0);
    if (ZS_U8(lv_iga_d45a) & 0x20)
        ZS_U16(dtc_st_grp_ecu) &= 0xFFFE;
}

static void dtc_low(void)
{
    DTC_Update_Debounced(0xD442, 0x5798, c_abc_inc_isapwm_l, c_abc_max_isapwm_l);
    _putbit(TST(dtc_status_work, 6), lv_dur_igc_0_err, 15);
    if (ZS_U8(lv_iga_d44c) & 0x20)
        ZS_U16(dtc_st_grp_igc) &= 0x7FFF;
}

/* a deviation lasting c_t_dly_isapwm_diag_2 calls: its DTC */
static void deviation(int high)
{
    if (t_dly_isapwm_diag < c_t_dly_isapwm_diag_2) {
        t_dly_isapwm_diag++;
    } else {
        ZS_U8(dtc_test_result) = 8;
        if (high)
            dtc_high();
        else
            dtc_low();
    }
}

void Diag_IGC_Dur(void)
{
    /* standstill time at idle before the diagnosis may run */
    if (TST(lv_ct, 0) && vs == 0 && t_vs_min_diag < c_t_vs_min_is_diag) {
        if (dly < c_t_dly_isapwm_diag_1)
            dly++;
    } else {
        dly = 0;
    }

    if (!TST(can_fd58, 11) || !TST(can_fd58, 9) || TST(lv_cdn_diag_maf_dif_ch_int, 11) ||
        TST(lv_pl, 4) || dly < c_t_dly_isapwm_diag_1 || tco <= c_tco_min_is_diag ||
        tco >= c_tco_max_is_diag || TST(lv_ast, 1) || ZS_U8(lv_iga_cc2b) >= c_maf_max_is_diag ||
        (cppwm >> 7) >= c_cppwm_max_is_diag) {
        t_dly_isapwm_diag = 0;
        return;
    }
    if (TST(lv_cam_err, 2) || TST(lv_cps_err, 5) || TST(lv_dur_igc_0_err, 13) ||
        TST(lv_dur_igc_0_err, 14) || TST(lv_cam_err, 3) || TST(lv_lam_lim_1_err, 7) ||
        TST(lv_cps_err, 6) || TST(lv_cam_err, 7) || TST(lv_cam_err, 8) || TST(lv_cam_err, 0) ||
        TST(lv_cam_err, 1) || TST(lv_lam_lim_1_err, 3) || TST(lv_cps_err, 4) ||
        TST(lv_iga_tra_knk, 15) || TST(lv_er_carb_b4, 4) || TST(lv_er_carb_b4, 5)) {
        t_dly_isapwm_diag = 0;
        ZS_U16(lv_iga_f878) &= 0xFFFE;
        ZS_U16(g_f876) &= 0x7FFF;
        return;
    }

    if (Add_r12_r13_Return_r4(n_sp_is, c_n_dif_max_diag) < n_C93C) {
        deviation(1);
    } else if (sub_r12_r13_rets_r4(n_sp_is, c_n_dif_min_diag) > n_C93C) {
        deviation(0);
    } else {
        t_dly_isapwm_diag = 0;
        dtc_high();
        dtc_low();
    }
}

void CanPurge_Set_Close(void)
{
    _putbit(0, lv_cp_set_close, 1);
    _putbit((lv_dur_igc_0_err & 0x60FF) || (lv_cam_err & 0x7D8F) ||
            (lv_lam_lim_1_err & 0x288B) || TST(lv_er_carb_b4, 4) || TST(lv_ecu_err, 1) ||
            TST(lv_can_bus_off_err, 6) || TST(lv_cps_err, 5) || TST(lv_cps_err, 6),
            lv_cp_set_close, 0);
}
