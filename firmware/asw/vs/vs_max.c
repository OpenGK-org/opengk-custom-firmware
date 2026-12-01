/*
 * Temperature sensor stuck-in-range diagnosis (DTC records 0D194H and
 * 0D1A2H) and the coolant substitute init. Replaces vs_max.a66. Three are
 * pointer-table targets; callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Diag_Cam_N_Max_d194(void) __asm__("DIAG_CAM_N_MAX_D194");
void SetBits_lv_n_max_isa_err_e54(void) __asm__("SETBITS_LV_N_MAX_ISA_ERR_E54");
void Set_lv_n_max_isa_err(void) __asm__("SET_LV_N_MAX_ISA_ERR");
void Init_TCO_Sub(void) __asm__("INIT_TCO_SUB");
void Diag_DTC_dd1a2(void) __asm__("DIAG_DTC_DD1A2");
void DTC_Update_Imm_V2(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_IMM_V2");
void DTC_Update_Immediate(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_IMMEDIATE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define grp ZS_U16(dtc_grp_maf_dif)

static void dtc_d194(void)
{
    DTC_Update_Imm_V2(0xD194, 0x5362);
    _putbit(TST(dtc_status_work, 6), lv_cam_err, 14);
    if (ZS_U8(g_d19e) & 0x20)
        grp &= 0xBFFF;
}

void Diag_Cam_N_Max_d194(void)
{
    dtc_d194();
    _putbit(0, lv_n_max_isa_err, 13);
}

void SetBits_lv_n_max_isa_err_e54(void)
{
    _putbit(1, lv_n_max_isa_err, 4);
}

void Set_lv_n_max_isa_err(void)
{
    _putbit(0, lv_n_max_isa_err, 4);
    _putbit(0, lv_n_max_isa_err, 9);
    if (!TST(lv_cdn_diag_maf_dif_ch_int, 11) && !TST(lv_pl, 4) && !TST(lv_n_max_isa_err, 4))
        ZS_U16(t_tia_tco_diag) = c_t_tia_tco_diag;
}

void Init_TCO_Sub(void)
{
    if (!TST(lv_conf_mis, 1))
        return;
    _putbit(0, lv_inh_fsd_cp, 9);
    ZS_U8(tco_sub_state) = 0;
    tco_sub_word = (unsigned)tco_st << 8;
    t_dly_tco_sub = c_t_dly_tco_sub;
}

/* after a stop warm enough and a start cold enough, a coolant temperature
   still high is stuck */
void Diag_DTC_dd1a2(void)
{
    if (TST(lv_n_max_isa_err, 12) || toil_stop <= c_toil_stop_min_stuck_rng ||
        tco_stop <= c_tco_stop_min_stuck_rng || toil_mes >= c_toil_mes_max_stuck_rng ||
        tia_mes >= c_tia_mes_max_stuck_rng) {
        _putbit(0, lv_n_max_isa_err, 13);
        return;
    }
    ZS_U8(dtc_test_result) = tco_mes > c_tco_mes_diag_stuck_rng ? 2 : 0;
    _putbit(1, lv_n_max_isa_err, 13);
    dtc_d194();
    if (!TST(lv_cam_err, 14))
        return;
    ZS_U8(dtc_test_result) = 2;
    DTC_Update_Immediate(0xD1A2, 0x5378);
    _putbit(TST(dtc_status_work, 6), lv_cam_err, 15);
    if (ZS_U8(dtc_done_tco_rat) & 0x20)
        grp &= 0x7FFF;
}
