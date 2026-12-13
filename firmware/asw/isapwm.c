/*
 * The idle actuator during catalyst heating with an ignition coil
 * fault (isapwm_lih, opg_av_lih_isa), the idle speed deviation DTCs
 * (records 0D450H high, 0D442H low) and the idle adaptation's inhibit
 * (lv_is_ad_inh_obd) on any of the faults that falsify it (coils, cam,
 * lambda limits, CAN bus-off, the purge valve). Nop_ISAPWM_Task, a pointer-table target, is an empty function as it
 * was in the assembly. Replaces isapwm.a66. Callers read no registers
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/dtc/dtc.h"
#include "bits.h"

void Nop_ISAPWM_Task(void) __asm__("NOP_ISAPWM_TASK");

#define coil1 ZS_U8(res_isa_1)
#define coil2 ZS_U8(res_isa_2)
#define dly ZS_U8(t_dly_isapwm_diag_1)

void Calc_IGC_Dur_Fault(void)
{
    if (FLAG(lv_isa_1_err))
        coil1 = ZS_U8(dtc_rec_isa_1) & 0x0F;
    if (FLAG(lv_isa_2_err))
        coil2 = ZS_U8(dtc_rec_isa_2) & 0x0F;
}

void Nop_ISAPWM_Task(void)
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

    PUTFLAG(0, lv_isapwm_lih_act);
    if (a != 0) {
        PUTFLAG(1, lv_isapwm_lih_act);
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
        PUTFLAG(1, lv_isapwm_lih_act);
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
    DTC_Update_Debounced(dtc_rec_isapwm_h__addr, DTC_DESC(DTC_ID_0x40_P0507_ISAPWM_H), c_abc_inc_isapwm_h, c_abc_max_isapwm_h);
    PUTFLAG(TST(dtc_status_work, 6), lv_isapwm_h_err);
    if (ZS_U8(dtc_done_isapwm_h) & 0x20)
        ZS_U16(dtc_ncpl_4_) &= 0xFFFE;
}

static void dtc_low(void)
{
    DTC_Update_Debounced(dtc_rec_isapwm_l__addr, DTC_DESC(DTC_ID_0x3F_P0506_ISAPWM_L), c_abc_inc_isapwm_l, c_abc_max_isapwm_l);
    PUTFLAG(TST(dtc_status_work, 6), lv_isapwm_l_err);
    if (ZS_U8(dtc_done_isapwm_l) & 0x20)
        ZS_U16(dtc_ncpl_3_) &= 0x7FFF;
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
    if (FLAG(lv_ct) && vs == 0 && t_vs_min_diag < c_t_vs_min_is_diag) {
        if (dly < c_t_dly_isapwm_diag_1)
            dly++;
    } else {
        dly = 0;
    }

    if (!FLAG(lv_cdn_vb_obd1) || !FLAG(lv_igk) || FLAG(lv_es) ||
        FLAG(lv_st) || dly < c_t_dly_isapwm_diag_1 || tco <= c_tco_min_is_diag ||
        tco >= c_tco_max_is_diag || FLAG(lv_ti_ast) || ZS_U8(maf_word_byte_1_) >= c_maf_max_is_diag ||
        (cppwm >> 7) >= c_cppwm_max_is_diag) {
        t_dly_isapwm_diag = 0;
        return;
    }
    if (FLAG(lv_maf_err) || FLAG(lv_cps_err) || FLAG(lv_isa_1_err) ||
        FLAG(lv_isa_2_err) || FLAG(lv_maf_plaus_err) || FLAG(lv_lam_lim_1_err) ||
        FLAG(lv_cps_mecha_err) || FLAG(lv_vs_err) || FLAG(lv_mwss_err) || FLAG(lv_tps_err) ||
        FLAG(lv_tps_plaus_err) || FLAG(lv_vls_up_1_err) || FLAG(lv_fsd_1_err) ||
        FLAG(lv_err_slv_ivvt_in_1) || FLAG(lv_mis_state_a) || FLAG(lv_mis_state_b)) {
        t_dly_isapwm_diag = 0;
        ZS_U16(dtc_nena_4_) &= 0xFFFE;
        ZS_U16(dtc_nena_3_) &= 0x7FFF;
        return;
    }

    if (Sat_Add_U16_FFFF(n_sp_is, c_n_dif_max_diag) < n_eng) {
        deviation(1);
    } else if (Sat_Sub_U16(n_sp_is, c_n_dif_min_diag) > n_eng) {
        deviation(0);
    } else {
        t_dly_isapwm_diag = 0;
        dtc_high();
        dtc_low();
    }
}

void Calc_IS_AD_Inh(void)
{
    PUTFLAG(0, lv_is_ad_inh);
    PUTFLAG((lv_dur_igc_0_err & 0x60FF) || (lv_cam_err & 0x7D8F) ||
            (lv_lam_lim_1_err & 0x288B) || TST(lv_er_carb_b4, 4) || TST(lv_ecu_err, 1) ||
            TST(lv_can_bus_off_err, 6) || TST(lv_cps_err, 5) || TST(lv_cps_err, 6), lv_is_ad_inh_obd);
}
