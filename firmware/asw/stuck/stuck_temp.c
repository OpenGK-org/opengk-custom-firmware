/*
 * Temperature sensor stuck-in-range diagnosis (DTC records 0D194H and
 * 0D1A2H) and the coolant substitute init. Replaces vs_max.a66 (it was asw/vs/vs_max.c). Three are
 * pointer-table targets; callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/dtc/dtc.h"
#include "asw/vs/vs.h"
#include "asw/stuck/stuck.h"
#include "bits.h"

void SetBits_lv_n_max_isa_err(void) __asm__("SETBITS_LV_N_MAX_ISA_ERR");
void Set_lv_n_max_isa_err(void) __asm__("SET_LV_N_MAX_ISA_ERR");
void Init_TCO_Sub(void) __asm__("INIT_TCO_SUB");

#define grp ZS_U16(dtc_ncpl_0_)

static void dtc_d194(void)
{
    DTC_Update_Imm_V2(dtc_rec_tia_tco__addr, DTC_DESC(DTC_ID_0x0E_TIA_TCO));
    PUTFLAG(TST(dtc_status_work, 6), lv_tco_stuck_rng_err);
    if (ZS_U8(dtc_done_tia_tco) & 0x20)
        grp &= 0xBFFF;
}

void Init_Diag_Temp_Stuck(void)
{
    dtc_d194();
    PUTFLAG(0, lv_end_diag_tco_stuck_rng);
}

void SetBits_lv_n_max_isa_err(void)
{
    _putbit(1, lv_n_max_isa_err, 4);
}

void Set_lv_n_max_isa_err(void)
{
    _putbit(0, lv_n_max_isa_err, 4);
    PUTFLAG(0, lv_tco_stuck_diag_end);
    if (!FLAG(lv_es) && !FLAG(lv_st) && !TST(lv_n_max_isa_err, 4))
        ZS_U16(tmr_tia_tco_diag) = c_t_tia_tco_diag;
}

void Init_TCO_Sub(void)
{
    if (!FLAG(conf_cat_eff_on))
        return;
    PUTFLAG(0, lv_tco_plaus_diag_end);
    ZS_U8(tco_sub_state) = 0;
    tco_sub_word = (unsigned)tco_st << 8;
    t_dly_tco_sub = c_t_dly_tco_sub;
}

/* after a stop warm enough and a start cold enough, a coolant temperature
   still high is stuck */
void Diag_DTC_TCO_Rat(void)
{
    if (FLAG(lv_inh_diag_tco_stuck_rng) || toil_stop <= c_toil_stop_min_stuck_rng ||
        tco_stop <= c_tco_stop_min_stuck_rng || toil_mes >= c_toil_mes_max_stuck_rng ||
        tia_mes >= c_tia_mes_max_stuck_rng) {
        PUTFLAG(0, lv_end_diag_tco_stuck_rng);
        return;
    }
    ZS_U8(dtc_test_result) = tco_mes > c_tco_mes_diag_stuck_rng ? 2 : 0;
    PUTFLAG(1, lv_end_diag_tco_stuck_rng);
    dtc_d194();
    if (!FLAG(lv_tco_stuck_rng_err))
        return;
    ZS_U8(dtc_test_result) = 2;
    DTC_Update_Immediate(dtc_rec_tco_rat__addr, DTC_DESC(DTC_ID_0x0F_P0116_TCO_RAT));
    _putbit(TST(dtc_status_work, 6), lv_cam_err, 15);
    if (ZS_U8(dtc_done_tco_rat) & 0x20)
        grp &= 0x7FFF;
}
