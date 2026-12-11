/*
 * Fuel pump relay output variants (CC5/P2.5 on, CC12/P2.12 off) with the
 * run-on time tmr_efp and the ECU run time tmr_max_ecu. Replaces
 * sw_pump_2.a66. Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/diag/diag.h"
#include "asw/maf/maf.h"
#include "asw/sw/sw.h"
#include "asw/sys/sys.h"
#include "asw/toil/toil.h"

#define efp_tmr ZS_U16(tmr_efp)

static void relay_on(void)
{
    Output_CC5_P2_5_Enable();
    Output_CC12_P2_12_Disable();
}

/* the ECU run time: 1 with diagnosis held off, else by the immobiliser */
static void max_ecu(void)
{
    if (ZS_U8(lv_sched_diag_inh) & 1)
        ZS_U16(tmr_max_ecu) = 1;
    else
        ZS_U16(tmr_max_ecu) = ZS_U8(imob_learn_act) == 1 ? c_t_max_ecu_imob : c_t_max_ecu;
}

static void stop_temps(void)
{
    Set_TOIL_Stop();
    Set_TCO_Stop();
}

void FuelPump_Out_1(void)
{
    relay_on();
    Init_CC5_Output();
}

void FuelPump_Out_2(void)
{
    relay_on();
    max_ecu();
    Init_Msk_Cyl_Tipr();
    efp_tmr = c_t_efp;
    ZS_U16(tmr_trt) = 0;
    stop_temps();
}

void FuelCut_TrailThrottle(void)
{
    Diag_DTC_Crk();
    EngState_TrailThrottle();
}

void FuelPump_Out_3(void)
{
    relay_on();
    Diag_MAF_TPS_Ratio_d1be();
    efp_tmr = c_t_efp;
    Init_CC5_Output();
    Reset_Crk_Sync_Err();
    stop_temps();
}

void FuelPump_Out_4(void)
{
    relay_on();
    Diag_MAF_TPS_Ratio_d1be();
    if ((state_out_fault & (1U << 13)) && efp_tmr == 0)
        efp_tmr = c_t_efp;
    Diag_DTC_Crk();
    Init_CC5_Output();
    stop_temps();
}

void Set_FuelPump_RunOn(void)
{
    efp_tmr = c_t_efp;
}

void FuelPump_Out_5(void)
{
    relay_on();
    max_ecu();
    Init_Msk_Cyl_Tipr();
    Diag_MAF_TPS_Ratio_d1be();
    ZS_U16(tmr_trt) = 0;
    stop_temps();
}
