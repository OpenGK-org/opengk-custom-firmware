/*
 * The functions of asw/lam/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_LAM_LAM_H
#define ASW_LAM_LAM_H

/* lam_close.c */
void Calc_Lam_Ctl_Limits(unsigned r7 __attribute__((c166_regparam("R7"))))
    __asm__("CALC_LAM_CTL_LIMITS");
void Calc_TI_AD_ADD_MMV(unsigned r6 __attribute__((c166_regparam("R6"))))
    __asm__("CALC_TI_AD_ADD_MMV");
void CanPurge_Set_Close_2(void) __asm__("CANPURGE_SET_CLOSE_2");
void Reset_Dc788_c76(void) __asm__("RESET_DC788_C76");
void Reset_Dfd66_c88(void) __asm__("RESET_DFD66_C88");
void Reset_lam_bank_1_lam_up_ti_ad_ad_c6c(void) __asm__("RESET_LAM_BANK_1_LAM_UP_TI_AD_AD_C6C");

/* lam_close_2.c */
void CanPurge_Set_Close_3(void) __asm__("CANPURGE_SET_CLOSE_3");
void ClrBits_Dfd66_a1a(void) __asm__("CLRBITS_DFD66_A1A");

/* lam_dly.c */
void Calc_Cat_VLS_Diag(void) __asm__("CALC_CAT_VLS_DIAG");
void Calc_Lam_Dly_CatFac(void) __asm__("CALC_LAM_DLY_CATFAC");
void Calc_MAF_MMV_Dly(void) __asm__("CALC_MAF_MMV_DLY");
void Filt_Lam_Dly_I_Ad(void) __asm__("FILT_LAM_DLY_I_AD");
void Reset_Lam_Dly_T_Dly_I(void) __asm__("RESET_LAM_DLY_T_DLY_I");

/* lam_ls.c */
void Calc_LS_Up_Amplitude(void) __asm__("CALC_LS_UP_AMPLITUDE");
void Calc_LS_Up_Switching(void) __asm__("CALC_LS_UP_SWITCHING");
void CanPurge_Set_Close_4(void) __asm__("CANPURGE_SET_CLOSE_4");
void Init_LS_Up_Struct(void) __asm__("INIT_LS_UP_STRUCT");
void Reset_Dfd6a_070(void) __asm__("RESET_DFD6A_070");

#endif
