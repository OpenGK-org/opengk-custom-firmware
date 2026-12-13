/*
 * Canister purge state machine arms: the lambda disturbance sums and the
 * transitions into and out of purging (cp_state, cp_tra_state,
 * cp_norm_deac_state, flags_fd10 bits 6-12). All are near: cp_deac.c's
 * switch calls them (its assembly reached them through a jump table);
 * Nop_CP_Purge, the shared return it jumped to, is an empty near function as it
 * was in the assembly (a bare RET). Replaces cp_purge.a66.
 * Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/cp/cp.h"
#include "bits.h"

void _near Nop_CP_Purge(void) __asm__("NOP_CP_PURGE");

#define fast flags_fd10

static void set(int state, int tra)
{
    cp_state = state;
    cp_tra_state = tra;
}

/* purging off: by deactivation (bit 7), a lean step (bit 10) or a
   transition (bit 8 or not); cp_norm_deac_state says where from */
static void off(int lean_tra, int tra, int from)
{
    if (FLAG(cp_hold_lam_state)) {
        set(2, lean_tra);
    } else {
        cp_state = 1;
        cp_tra_state = FLAG(cp_hold_stop) ? 0 : tra;
    }
    cp_norm_deac_state = from;
}

void _near CanPurge_Calc_LamSum(void)
{
    if (FLAG(cp_flow_test)) {
        if (cp_t_state != 3)
            return;
        ZS_U8(lam_sum_cp) = 0;
        PUTFLAG(0, lv_ti_lam_cor_cp);
        _putbit(0, fast, 12);
        lam_p_sum_cp = 0;
        PUTFLAG(1, lv_ramp_open_end);
        PUTFLAG(1, lv_max_purge_end);
        ti_lam_cp_mmv = lam_bank_1_lam_up_ti_lam;
        set(5, 9);
        return;
    }
    PUTFLAG(0, lv_ti_lam_cor_cp);
    ZS_U8(lam_sum_cp) = 0;
    if (FLAG(cp_intr)) {
        cl_mmv_old = 0;
        rel_flow_cps_old = 0;
        rel_flow_cps_old_min = 0;
        ti_lam_cp_mmv = lam_bank_1_lam_up_ti_lam;
        set(4, 0);
        return;
    }
    _putbit(0, fast, 12);
    lam_p_sum_cp = 0;
    if (FLAG(cp_hold_lam)) {
        set(1, 0);
        PUTFLAG(0, lv_ramp_open_end);
        return;
    }
    off(4, 3, 1);
}

void _near CanPurge_Calc_Flow_2(void)
{
    if (FLAG(cp_intr) && cp_t_state != 3)
        return;
    if (FLAG(cp_hold_lam)) {
        set(1, 0);
        PUTFLAG(0, lv_ramp_open_end);
        return;
    }
    if (rel_flow_cps > ZS_U16(cp_flow_lim))
        rel_flow_cps = ZS_U16(cp_flow_lim);
    if (cp_t_state == 3) {
        PUTFLAG(1, lv_max_purge_end);
        PUTFLAG(1, lv_norm_purge_end_1);
        cl_mmv_norm_purge_end = cl_mmv;
        ZS_U8(lam_sum_cp) = 0;
        set(5, 10);
        return;
    }
    off(6, 5, 2);
}

void _near CanPurge_State_Upd(void)
{
    if (FLAG(cp_intr_max))
        return;
    if (FLAG(cp_hold_lam_state))
        set(2, 8);
    else
        set(1, FLAG(cp_hold_phase) ? 7 : 0);
}

void _near CanPurge_State_Upd_2(void)
{
    if (FLAG(lv_wait_ramp_open_cp))
        return;
    if (FLAG(cp_flow_test)) {
        set(3, 0);
        CanPurge_Reset();
    } else if (FLAG(cp_hold_lam_state)) {
        set(2, 12);
    } else {
        set(1, 0);
    }
}

void _near Set_cp_state_fe8(void)
{
    cp_state = 1;
}

void _near Nop_CP_Purge(void)
{
}
