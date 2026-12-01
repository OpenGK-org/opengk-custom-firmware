/*
 * Electric fuel pump control: relay output (CC5/P2.5), run-on timer
 * sw_timer_b, request latch (state_out_fault/diag bit 13). Replaces
 * sw_pump.a66. Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void c_t_max_ecu_sub(void) __asm__("C_T_MAX_ECU_SUB");
void Set_FuelPump_Latch(void) __asm__("SET_FUELPUMP_LATCH");
void Ctl_FuelPump(void) __asm__("CTL_FUELPUMP");
void Tail_f0a52cc_b26(void) __asm__("TAIL_F0A52CC_B26");
void Diag_DTC_dd116(void) __asm__("DIAG_DTC_DD116");
void Init_CC5_Output(void) __asm__("INIT_CC5_OUTPUT");
void Output_CC12_P2_12_Disable(void) __asm__("OUTPUT_CC12_P2_12_DISABLE");
void Output_CC5_P2_5_Enable(void) __asm__("OUTPUT_CC5_P2_5_ENABLE");
void Read_Coding_Nibble(void) __asm__("READ_CODING_NIBBLE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define diag_inh (ZS_U8(lv_sched_diag_inh) & 1)
#define timer_b  ZS_U16(sw_timer_b)

/* the run-on time, when the pump is requested and the timer is out */
static void arm_run_on(void)
{
    if (TST(state_out_fault, 13) && timer_b == 0)
        timer_b = c_t_efp;
}

void c_t_max_ecu_sub(void)
{
    Output_CC5_P2_5_Enable();
    Output_CC12_P2_12_Disable();
    if (diag_inh)
        ZS_U16(sw_timer_c) = 1;
    else
        ZS_U16(sw_timer_c) = ZS_U8(imob_ca2a) == 1 ? c_t_max_ecu_imob : c_t_max_ecu;
    if (!diag_inh) {
        Read_Coding_Nibble();
        arm_run_on();
        ZS_U16(crank_tim_13) = 0;
    }
}

void Set_FuelPump_Latch(void)
{
    Diag_DTC_dd116();
    timer_b = 0;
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

void Tail_f0a52cc_b26(void)
{
    Init_CC5_Output();
}
