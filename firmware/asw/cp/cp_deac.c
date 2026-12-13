/*
 * Canister purge: the task entry, the state lookup and the transitions
 * out of deactivation, all only with a purge valve configured.
 *
 * The task entry: activation, state lookup, then the interruption state
 * machine and relative flow while active, else the reset; and the resets
 * of the deactivation state.
 *
 * The state lookup: cp_state 0-6 to its step, out of range back to 1; the
 * transitions out of deactivation and into the ramp by flags_fd3a (bit 9 a
 * lean step, 7 or 8 a stop, 10 a lean request, 12 an interruption).
 *
 * The assembly dispatched through the table at 46A6H (data_0xa0500.a66)
 * into arms in this module and cp_purge.c, returning with their own RET.
 * Here the dispatcher is a switch calling the near arms; the table still
 * holds their offsets (nothing jumps through it now), so the module stays
 * at cp_deac.a66's place in the layout. Callers read nothing afterwards
 * (tools/callers.py). Replaces cp_deac.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "asw/asw.h"
#include "asw/cp/cp.h"
#include "bits.h"

void _near CanPurge_Trans_Deac(void) __asm__("CANPURGE_TRANS_DEAC");
void _near CanPurge_Trans_Act(void) __asm__("CANPURGE_TRANS_ACT");
void CanPurge_Ctl_Entry(void) __asm__("CANPURGE_CTL_ENTRY");

void CanPurge_Deac_State(void)
{
    if (conf_cp == 0)
        return;
    cp_state = 0;
    cp_tra_state = 0;
    cp_norm_deac_state = 0;
    ZS_U16(state_cp_ctl) = 0;
}

void CanPurge_Reset_Gated(void)
{
    if (conf_cp != 0)
        CanPurge_Reset();
}

void CanPurge_Ctl_Entry(void)
{
    if (conf_cp == 0)
        return;
    CanPurge_SetAct_3();
    CanPurge_Lookup_State();
    if (flags_fd3a & (1U << 5)) {
        CanPurge_Control_SM();
        CanPurge_Calc_RelFlow();
    } else {
        CanPurge_Reset();
    }
}

void _near Reset_cp_norm_deac_state(void)
{
    cp_norm_deac_state = 0;
    ZS_U16(state_cp_ctl) = 0;
    cp_tra_state = 0;
}

/* a lean step (bit 9) leaves it to the caller; a stop (bit 7) clears the
   interruption state */
static void stop(void)
{
    cp_tra_state = 0;
    if (FLAG(cp_hold_lam)) {
        ZS_U16(state_cp_ctl) = 0;
        cp_norm_deac_state = 0;
    }
}

/* an interruption (bit 12) or the end of a short one: 1 if handled */
static int interrupted(void)
{
    if (FLAG(cp_intr) || cp_norm_deac_state == 1) {
        cp_norm_deac_state = 0;
        return 1;
    }
    return 0;
}

void _near CanPurge_Trans_Deac(void)
{
    if (FLAG(cp_hold_phase) || FLAG(cp_hold_lam) || FLAG(cp_hold_stop)) {
        if (!FLAG(cp_hold_phase))
            stop();
        return;
    }
    if (FLAG(cp_hold_lam_state)) {
        cp_state = 2;
        cp_tra_state = 1;
        return;
    }
    if (interrupted())
        return;
    CanPurge_Reset();
    cp_state = 3;
    cp_tra_state = 0;
}

void _near CanPurge_Trans_Act(void)
{
    if (FLAG(cp_hold_lam_state))
        return;
    if (FLAG(cp_hold_phase) || FLAG(cp_hold_lam) || FLAG(cp_hold_stop)) {
        cp_state = 1;
        if (FLAG(cp_hold_phase))
            cp_tra_state = 2;
        else
            stop();
        return;
    }
    if (interrupted())
        return;
    if (c_t_wait_ramp_open == 0) {
        cp_state = 3;
        cp_tra_state = 0;
    } else {
        cp_state = 6;
        cp_tra_state = 11;
    }
}

void _near CanPurge_Lookup_State(void)
{
    switch ((unsigned)cp_state) {
    case 0: Reset_cp_norm_deac_state(); break;
    case 1: CanPurge_Trans_Deac(); break;
    case 2: CanPurge_Trans_Act(); break;
    case 3: CanPurge_Calc_LamSum(); break;
    case 4: CanPurge_Calc_Flow_2(); break;
    case 5: CanPurge_State_Upd(); break;
    case 6: CanPurge_State_Upd_2(); break;
    default: Set_cp_state_fe8(); break;
    }
}
