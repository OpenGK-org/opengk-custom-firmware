/*
 * Canister purge: the task entry (activation, state lookup, then the
 * interruption state machine and relative flow while active, else the
 * reset) and the resets of the deactivation state, all only with a purge
 * valve configured.
 *
 * Split from cp_deac.a66, which keeps CanPurge_Lookup_State (a `JMPI`
 * dispatcher) and the transition arms that end in L_B1FEE. Near functions
 * of the segment are called with CALLA, so this sits next to cp_deac.a66
 * in the layout. Callers read nothing afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"

void CanPurge_Deac_State(void) __asm__("CANPURGE_DEAC_STATE");
void CanPurge_Reset_Gated(void) __asm__("CANPURGE_RESET_GATED");
void CanPurge_Ctl_Entry(void) __asm__("CANPURGE_CTL_ENTRY");
void _near Reset_cp_norm_deac_state_d74(void) __asm__("RESET_CP_NORM_DEAC_STATE_D74");
void _near CanPurge_Reset(void) __asm__("CANPURGE_RESET");
void _near CanPurge_Lookup_State(void) __asm__("CANPURGE_LOOKUP_STATE");
void _near CanPurge_Control_SM(void) __asm__("CANPURGE_CONTROL_SM");
void _near CanPurge_Calc_RelFlow(void) __asm__("CANPURGE_CALC_RELFLOW");
void CanPurge_SetAct_3(void) __asm__("CANPURGE_SETACT_3");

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
    if (lv_cp_act & (1U << 5)) {
        CanPurge_Control_SM();
        CanPurge_Calc_RelFlow();
    } else {
        CanPurge_Reset();
    }
}

void _near Reset_cp_norm_deac_state_d74(void)
{
    cp_norm_deac_state = 0;
    ZS_U16(state_cp_ctl) = 0;
    cp_tra_state = 0;
}
