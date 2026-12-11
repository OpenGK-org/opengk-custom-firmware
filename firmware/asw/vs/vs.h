/*
 * The functions of asw/vs/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_VS_VS_H
#define ASW_VS_VS_H

/* vs_max.c */
void Diag_Cam_N_Max_d194(void) __asm__("DIAG_CAM_N_MAX_D194");
void Diag_DTC_TCO_Rat(void) __asm__("DIAG_DTC_TCO_RAT");

/* vs_seq.c */
void Acq_TIA_TCO_Inputs(void) __asm__("ACQ_TIA_TCO_INPUTS");
void Calc_TIA_TCO_Plaus(void) __asm__("CALC_TIA_TCO_PLAUS");
void Calc_VS_RR(void) __asm__("CALC_VS_RR");
void Diag_TPS_Det(void) __asm__("DIAG_TPS_DET");
void EngSpeedLimit_Coord(void) __asm__("ENGSPEEDLIMIT_COORD");
void Reset_n_max_thd_49e(void) __asm__("RESET_N_MAX_THD_49E");

#endif
