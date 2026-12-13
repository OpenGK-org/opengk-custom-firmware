/*
 * The functions of asw/stuck/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_STUCK_STUCK_H
#define ASW_STUCK_STUCK_H

/* stuck_tco.c */
void Calc_RBM_TCO_Stuck(void) __asm__("CALC_RBM_TCO_STUCK");
void ClrBits_state_rbm_tco_stuck(void) __asm__("CLRBITS_STATE_RBM_TCO_STUCK");
void Reset_state_rbm_tco_stuck(void) __asm__("RESET_STATE_RBM_TCO_STUCK");
void Set_lv_n_max_isa_err_b12(void) __asm__("SET_LV_N_MAX_ISA_ERR_B12");

/* stuck_toil.c */
void Calc_RBM_TOil_Stuck(void) __asm__("CALC_RBM_TOIL_STUCK");
void ClrBits_state_rbm_toil_stuck(void) __asm__("CLRBITS_STATE_RBM_TOIL_STUCK");

/* stuck_temp.c (was vs/vs_max.c) */
void Init_Diag_Temp_Stuck(void) __asm__("INIT_DIAG_TEMP_STUCK");
void Diag_DTC_TCO_Rat(void) __asm__("DIAG_DTC_TCO_RAT");

#endif
