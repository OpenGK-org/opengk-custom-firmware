/*
 * The functions of asw/stuck/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_STUCK_STUCK_H
#define ASW_STUCK_STUCK_H

/* stuck_tco.c */
void Calc_RBM_TCO_Stuck(void) __asm__("CALC_RBM_TCO_STUCK");
void ClrBits_state_rbm_tco_stuck_054(void) __asm__("CLRBITS_STATE_RBM_TCO_STUCK_054");
void Reset_state_rbm_tco_stuck_04a(void) __asm__("RESET_STATE_RBM_TCO_STUCK_04A");
void Set_lv_n_max_isa_err_c903(void) __asm__("SET_LV_N_MAX_ISA_ERR_C903");

/* stuck_toil.c */
void Calc_RBM_TOil_Stuck(void) __asm__("CALC_RBM_TOIL_STUCK");
void ClrBits_state_rbm_toil_stuck_37e(void) __asm__("CLRBITS_STATE_RBM_TOIL_STUCK_37E");

#endif
