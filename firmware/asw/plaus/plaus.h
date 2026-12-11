/*
 * The functions of asw/plaus/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_PLAUS_PLAUS_H
#define ASW_PLAUS_PLAUS_H

/* plaus_tia.c */
void Calc_RBM_TIA_Plaus(void) __asm__("CALC_RBM_TIA_PLAUS");
void ClrBits_state_rbm_tia_plaus_178(void) __asm__("CLRBITS_STATE_RBM_TIA_PLAUS_178");
void Reset_state_rbm_tia_plaus_16e(void) __asm__("RESET_STATE_RBM_TIA_PLAUS_16E");

/* plaus_tps.c */
void Diag_MAF_TPS_Plaus_1(void) __asm__("DIAG_MAF_TPS_PLAUS_1");
void Diag_MAF_TPS_Plaus_2(void) __asm__("DIAG_MAF_TPS_PLAUS_2");
void Queue_DiagCP_Task_Group(void) __asm__("QUEUE_DIAGCP_TASK_GROUP");

/* plaus_vls.c */
void Calc_RBM_VLS_Up_Plaus(void) __asm__("CALC_RBM_VLS_UP_PLAUS");
void ClrBits_state_rbm_vls_up_plaus_5b2(void) __asm__("CLRBITS_STATE_RBM_VLS_UP_PLAUS_5B2");
void Reset_state_rbm_vls_up_plaus_50e(void) __asm__("RESET_STATE_RBM_VLS_UP_PLAUS_50E");

#endif
