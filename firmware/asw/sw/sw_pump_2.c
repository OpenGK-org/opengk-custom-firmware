/*
 * Fuel pump relay output variants (CC5/P2.5 on, CC12/P2.12 off) with the
 * run-on time sw_timer_b and the ECU run time sw_timer_c. Replaces
 * sw_pump_2.a66. Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void FuelPump_Out_1(void) __asm__("FUELPUMP_OUT_1");
void FuelPump_Out_2(void) __asm__("FUELPUMP_OUT_2");
void FuelCut_TrailThrottle(void) __asm__("FUELCUT_TRAILTHROTTLE");
void FuelPump_Out_3(void) __asm__("FUELPUMP_OUT_3");
void FuelPump_Out_4(void) __asm__("FUELPUMP_OUT_4");
void Set_FuelPump_RunOn(void) __asm__("SET_FUELPUMP_RUNON");
void FuelPump_Out_5(void) __asm__("FUELPUMP_OUT_5");
void Diag_DTC_dd116(void) __asm__("DIAG_DTC_DD116");
void Diag_MAF_TPS_Ratio_d1be(void) __asm__("DIAG_MAF_TPS_RATIO_D1BE");
void EngState_TrailThrottle(void) __asm__("ENGSTATE_TRAILTHROTTLE");
void Init_CC5_Output(void) __asm__("INIT_CC5_OUTPUT");
void Output_CC12_P2_12_Disable(void) __asm__("OUTPUT_CC12_P2_12_DISABLE");
void Output_CC5_P2_5_Enable(void) __asm__("OUTPUT_CC5_P2_5_ENABLE");
void Read_Coding_Nibble(void) __asm__("READ_CODING_NIBBLE");
void Reset_Dfaae_b84(void) __asm__("RESET_DFAAE_B84");
void Set_TCO_Stop(void) __asm__("SET_TCO_STOP");
void Set_TOIL_Stop(void) __asm__("SET_TOIL_STOP");

#define timer_b ZS_U16(sw_timer_b)

static void relay_on(void)
{
    Output_CC5_P2_5_Enable();
    Output_CC12_P2_12_Disable();
}

/* the ECU run time: 1 with diagnosis held off, else by the immobiliser */
static void max_ecu(void)
{
    if (ZS_U8(lv_sched_diag_inh) & 1)
        ZS_U16(sw_timer_c) = 1;
    else
        ZS_U16(sw_timer_c) = ZS_U8(imob_ca2a) == 1 ? c_t_max_ecu_imob : c_t_max_ecu;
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
    Read_Coding_Nibble();
    timer_b = c_t_efp;
    ZS_U16(crank_tim_13) = 0;
    stop_temps();
}

void FuelCut_TrailThrottle(void)
{
    Diag_DTC_dd116();
    EngState_TrailThrottle();
}

void FuelPump_Out_3(void)
{
    relay_on();
    Diag_MAF_TPS_Ratio_d1be();
    timer_b = c_t_efp;
    Init_CC5_Output();
    Reset_Dfaae_b84();
    stop_temps();
}

void FuelPump_Out_4(void)
{
    relay_on();
    Diag_MAF_TPS_Ratio_d1be();
    if ((state_out_fault & (1U << 13)) && timer_b == 0)
        timer_b = c_t_efp;
    Diag_DTC_dd116();
    Init_CC5_Output();
    stop_temps();
}

void Set_FuelPump_RunOn(void)
{
    timer_b = c_t_efp;
}

void FuelPump_Out_5(void)
{
    relay_on();
    max_ecu();
    Read_Coding_Nibble();
    Diag_MAF_TPS_Ratio_d1be();
    ZS_U16(crank_tim_13) = 0;
    stop_temps();
}
