/*
 * The functions of asw/rbm/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_RBM_RBM_H
#define ASW_RBM_RBM_H

/* rbm_soft.c */
void Calc_RBM_State(void) __asm__("CALC_RBM_STATE");
void RBM_Inc_IgnCyc_Ctr(void) __asm__("RBM_INC_IGNCYC_CTR");
void Reset_RBM_Full(void) __asm__("RESET_RBM_FULL");
void Reset_RBM_Soft(void) __asm__("RESET_RBM_SOFT");

/* rbm_states.c */
void Set_Cat_Diag_Inh_2(void) __asm__("SET_CAT_DIAG_INH_2");
void Snapshot_RBM_States(void) __asm__("SNAPSHOT_RBM_STATES");

/* rbm_swt.c */
void Calc_RBM_LS_Down_Swt(void) __asm__("CALC_RBM_LS_DOWN_SWT");
void Calc_RBM_VLS_Down_Plaus(void) __asm__("CALC_RBM_VLS_DOWN_PLAUS");
void ClrBits_state_rbm_ls_down_swt_efa(void) __asm__("CLRBITS_STATE_RBM_LS_DOWN_SWT_EFA");
void ClrBits_state_rbm_vls_down_plaus_f94(void) __asm__("CLRBITS_STATE_RBM_VLS_DOWN_PLAUS_F94");
void Reset_state_rbm_ls_down_swt_ef0(void) __asm__("RESET_STATE_RBM_LS_DOWN_SWT_EF0");
void Reset_state_rbm_vls_down_plaus_f8a(void) __asm__("RESET_STATE_RBM_VLS_DOWN_PLAUS_F8A");

/* rbm_tmp.c */
unsigned char OBD_Mode09_CountItems(unsigned char *dst) __asm__("OBD_MODE09_COUNTITEMS");

#endif
