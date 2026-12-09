/*
 * The functions of asw/is/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_IS_IS_H
#define ASW_IS_IS_H

/* is_cat.c */
void Calc_N_DIF(void) __asm__("CALC_N_DIF");
void Calc_N_SP_IS_Base(void) __asm__("CALC_N_SP_IS_BASE");
void Calc_N_SP_IS_Cor(void) __asm__("CALC_N_SP_IS_COR");
void Calc_N_SP_IS_Sel(void) __asm__("CALC_N_SP_IS_SEL");
void Init_N_SP_IS(void) __asm__("INIT_N_SP_IS");
void Tail_Calc_N_SP_Add_Cat_b92(void) __asm__("TAIL_CALC_N_SP_ADD_CAT_B92");

/* is_s5b2.c */
void Calc_N_SP_IS_MAX(void) __asm__("CALC_N_SP_IS_MAX");
void NVM_Save_s5b2(void) __asm__("NVM_SAVE_S5B2");
void Restore_TQ_Dif_IS_Ad(void) __asm__("RESTORE_TQ_DIF_IS_AD");

/* is_ti.c */
void Calc_TI_IS(void) __asm__("CALC_TI_IS");
void Reset_TI_IS(void) __asm__("RESET_TI_IS");

#endif
