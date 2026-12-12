/*
 * Electric fuel pump control: relay output (CC5/P2.5), run-on timer
 * tmr_efp, request latch (state_out_fault/diag bit 13). Replaces
 * sw_pump.a66. Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/sw/sw.h"
#include "asw/sys/sys.h"
#include "bits.h"

#define diag_inh (ZS_U8(lv_sched_diag_inh) & 1)
#define efp_tmr  ZS_U16(tmr_efp)

/* the run-on time, when the pump is requested and the timer is out */
static void arm_run_on(void)
{
    if (TST(state_out_fault, 13) && efp_tmr == 0)
        efp_tmr = c_t_efp;
}

void Start_Tmr_Max_ECU(void)
{
    Output_CC5_P2_5_Enable();
    Output_CC12_P2_12_Disable();
    if (diag_inh)
        ZS_U16(tmr_max_ecu) = 1;
    else
        ZS_U16(tmr_max_ecu) = ZS_U8(imob_learn_act) == 1 ? c_t_max_ecu_imob : c_t_max_ecu;
    if (!diag_inh) {
        Init_Msk_Cyl_Tipr();
        arm_run_on();
        ZS_U16(tmr_trt) = 0;
    }
}

void Set_FuelPump_Latch(void)
{
    Diag_DTC_Crk();
    efp_tmr = 0;
    ZS_U8(state_fuel_req) &= 0xFE;
    if (ZS_U8(state_fuel_req) == 0) {
        _putbit(1, state_out_fault, 13);
        if (!TST(state_out_req, 4))
            _putbit(1, state_out_diag, 13);
    } else {
        _putbit(0, state_out_fault, 13);
        if (!TST(state_out_req, 4))
            _putbit(0, state_out_diag, 13);
    }
}

void Ctl_FuelPump(void)
{
    Output_CC5_P2_5_Enable();
    Output_CC12_P2_12_Disable();
    arm_run_on();
    Init_CC5_Output();
}

void Call_Init_CC5_Output(void)
{
    Init_CC5_Output();
}
