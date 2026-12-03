/*
 * Canister purge state machine arms: the lambda disturbance sums and the
 * transitions into and out of purging (cp_state, cp_tra_state,
 * cp_norm_deac_state, lv_fcut_fast bits 6-12). All are near: cp_deac.a66
 * reaches them through its jump table (JMPI) and returns to its caller
 * with their RET; L_B1FEE, the shared return it jumps to, is an empty near
 * function as it was in the assembly (a bare RET). Replaces cp_purge.a66.
 * Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"

void _near CanPurge_Calc_LamSum(void) __asm__("CANPURGE_CALC_LAMSUM");
void _near CanPurge_Calc_Flow_2(void) __asm__("CANPURGE_CALC_FLOW_2");
void _near CanPurge_State_Upd(void) __asm__("CANPURGE_STATE_UPD");
void _near CanPurge_State_Upd_2(void) __asm__("CANPURGE_STATE_UPD_2");
void _near Set_cp_state_fe8(void) __asm__("SET_CP_STATE_FE8");
void _near L_B1FEE(void) __asm__("L_B1FEE");
void _near CanPurge_Reset(void) __asm__("CANPURGE_RESET");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define act lv_cp_act
#define fast lv_fcut_fast

static void set(int state, int tra)
{
    cp_state = state;
    cp_tra_state = tra;
}

/* purging off: by deactivation (bit 7), a lean step (bit 10) or a
   transition (bit 8 or not); cp_norm_deac_state says where from */
static void off(int lean_tra, int tra, int from)
{
    if (TST(act, 10)) {
        set(2, lean_tra);
    } else {
        cp_state = 1;
        cp_tra_state = TST(act, 8) ? 0 : tra;
    }
    cp_norm_deac_state = from;
}

void _near CanPurge_Calc_LamSum(void)
{
    if (TST(act, 11)) {
        if (cp_t_state != 3)
            return;
        ZS_U8(lam_sum_cp) = 0;
        _putbit(0, fast, 6);
        _putbit(0, fast, 12);
        lam_p_sum_cp = 0;
        _putbit(1, fast, 7);
        _putbit(1, fast, 9);
        ti_lam_cp_mmv = lam_bank_1_lam_up_ti_lam;
        set(5, 9);
        return;
    }
    _putbit(0, fast, 6);
    ZS_U8(lam_sum_cp) = 0;
    if (TST(act, 12)) {
        cl_mmv_old = 0;
        rel_flow_cps_old = 0;
        rel_flow_cps_old_min = 0;
        ti_lam_cp_mmv = lam_bank_1_lam_up_ti_lam;
        set(4, 0);
        return;
    }
    _putbit(0, fast, 12);
    lam_p_sum_cp = 0;
    if (TST(act, 7)) {
        set(1, 0);
        _putbit(0, fast, 7);
        return;
    }
    off(4, 3, 1);
}

void _near CanPurge_Calc_Flow_2(void)
{
    if (TST(act, 12) && cp_t_state != 3)
        return;
    if (TST(act, 7)) {
        set(1, 0);
        _putbit(0, fast, 7);
        return;
    }
    if (rel_flow_cps > ZS_U16(cp_flow_lim))
        rel_flow_cps = ZS_U16(cp_flow_lim);
    if (cp_t_state == 3) {
        _putbit(1, fast, 9);
        _putbit(1, fast, 10);
        cl_mmv_norm_purge_end = cl_mmv;
        ZS_U8(lam_sum_cp) = 0;
        set(5, 10);
        return;
    }
    off(6, 5, 2);
}

void _near CanPurge_State_Upd(void)
{
    if (TST(act, 13))
        return;
    if (TST(act, 10))
        set(2, 8);
    else
        set(1, TST(act, 9) ? 7 : 0);
}

void _near CanPurge_State_Upd_2(void)
{
    if (TST(fast, 11))
        return;
    if (TST(act, 11)) {
        set(3, 0);
        CanPurge_Reset();
    } else if (TST(act, 10)) {
        set(2, 12);
    } else {
        set(1, 0);
    }
}

void _near Set_cp_state_fe8(void)
{
    cp_state = 1;
}

void _near L_B1FEE(void)
{
}
