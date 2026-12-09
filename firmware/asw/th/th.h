/*
 * The functions of asw/th/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_TH_TH_H
#define ASW_TH_TH_H

/* th_det.c */
void Calc_RBM_Th_Det(void) __asm__("CALC_RBM_TH_DET");
void ClrBits_state_rbm_th_det_750(void) __asm__("CLRBITS_STATE_RBM_TH_DET_750");
void Reset_state_rbm_th_det_746(void) __asm__("RESET_STATE_RBM_TH_DET_746");
void Set_Df97e_702(void) __asm__("SET_DF97E_702");

/* th_thermostat.c */
void Calc_Thermostat_Diag_State(void) __asm__("CALC_THERMOSTAT_DIAG_STATE");

#endif
