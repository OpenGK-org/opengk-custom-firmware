/*
 * The functions of asw/vs/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_VS_VS_H
#define ASW_VS_VS_H

/* vs_max.c */
void Init_Diag_Temp_Stuck(void) __asm__("INIT_DIAG_TEMP_STUCK");
void Diag_DTC_TCO_Rat(void) __asm__("DIAG_DTC_TCO_RAT");

/* vs_seq.c */
void Acq_TIA_TCO_Inputs(void) __asm__("ACQ_TIA_TCO_INPUTS");
void Calc_TIA_TCO_Plaus(void) __asm__("CALC_TIA_TCO_PLAUS");
void Calc_VS_RR(void) __asm__("CALC_VS_RR");
void Diag_TPS_Det(void) __asm__("DIAG_TPS_DET");
void EngSpeedLimit_Coord(void) __asm__("ENGSPEEDLIMIT_COORD");
void Reset_n_max_thd(void) __asm__("RESET_N_MAX_THD");

#endif
