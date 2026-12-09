/*
 * The functions of asw/toil/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_TOIL_TOIL_H
#define ASW_TOIL_TOIL_H

/* toil_fca.c */
void Acq_TOIL_2(void) __asm__("ACQ_TOIL_2");
void Diag_TOIL(void) __asm__("DIAG_TOIL");
void Reset_state_rbm_toil_stuck_374(void) __asm__("RESET_STATE_RBM_TOIL_STUCK_374");
void Reset_toil_mes_max_diag_fca(void) __asm__("RESET_TOIL_MES_MAX_DIAG_FCA");

/* toil_s62e.c */
void Acq_TOIL(void) __asm__("ACQ_TOIL");
void NVM_Restore_s62e(void) __asm__("NVM_RESTORE_S62E");
void NVM_Save_s62e(void) __asm__("NVM_SAVE_S62E");
void Set_TOIL_Stop(void) __asm__("SET_TOIL_STOP");

#endif
