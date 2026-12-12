/*
 * The functions of asw/sw/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_SW_SW_H
#define ASW_SW_SW_H

/* sw_pump.c */
void Start_Tmr_Max_ECU(void) __asm__("START_TMR_MAX_ECU");
void Ctl_FuelPump(void) __asm__("CTL_FUELPUMP");
void Set_FuelPump_Latch(void) __asm__("SET_FUELPUMP_LATCH");
void Call_Init_CC5_Output(void) __asm__("CALL_INIT_CC5_OUTPUT");

/* sw_pump_2.c */
void FuelCut_TrailThrottle(void) __asm__("FUELCUT_TRAILTHROTTLE");
void FuelPump_Out_1(void) __asm__("FUELPUMP_OUT_1");
void FuelPump_Out_2(void) __asm__("FUELPUMP_OUT_2");
void FuelPump_Out_3(void) __asm__("FUELPUMP_OUT_3");
void FuelPump_Out_4(void) __asm__("FUELPUMP_OUT_4");
void FuelPump_Out_5(void) __asm__("FUELPUMP_OUT_5");
void Set_FuelPump_RunOn(void) __asm__("SET_FUELPUMP_RUNON");

#endif
