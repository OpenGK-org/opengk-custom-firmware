/*
 * The functions of asw/cat/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_CAT_CAT_H
#define ASW_CAT_CAT_H

/* cat_eff.c */
void Calc_Cat_Eff_Ratio(void) __asm__("CALC_CAT_EFF_RATIO");
void Calc_Cat_MMV(void) __asm__("CALC_CAT_MMV");
void Diag_Cat_Eff_Main(void) __asm__("DIAG_CAT_EFF_MAIN");

/* cat_rbm.c */
void Calc_RBM_Cat_Diag(void) __asm__("CALC_RBM_CAT_DIAG");
void Set_RBM_Cat_Diag_State(void) __asm__("SET_RBM_CAT_DIAG_STATE");
void Set_RBM_Cat_Diag_State_2(void) __asm__("SET_RBM_CAT_DIAG_STATE_2");

#endif
