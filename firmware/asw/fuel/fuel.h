/*
 * The functions of asw/fuel/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_FUEL_FUEL_H
#define ASW_FUEL_FUEL_H

/* fuel_flow.c */
void Calc_Fcut_Fast(void) __asm__("CALC_FCUT_FAST");
void Calc_FuelFlow_Add_CP(void) __asm__("CALC_FUELFLOW_ADD_CP");
unsigned _near Calc_FuelFlow_Lgrd(unsigned tgt, unsigned cur) __asm__("CALC_FUELFLOW_LGRD");
void Calc_TQ_St(void) __asm__("CALC_TQ_ST");

/* fuel_lih.c */
void Calc_Crank_Err_LIH(void) __asm__("CALC_CRANK_ERR_LIH");
void Nop_e5d32(void) __asm__("NOP_E5D32");
void Nop_e5d34(void) __asm__("NOP_E5D34");
void Set_FuelPump_Latch_2(void) __asm__("SET_FUELPUMP_LATCH_2");
void Set_Out_FuelReq_4(void) __asm__("SET_OUT_FUELREQ_4");
void Call_Diag_DTC_Crk(void) __asm__("CALL_DIAG_DTC_CRK");

#endif
