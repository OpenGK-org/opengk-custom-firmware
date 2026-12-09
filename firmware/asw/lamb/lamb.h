/*
 * The functions of asw/lamb/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_LAMB_LAMB_H
#define ASW_LAMB_LAMB_H

/* lamb_afl.c */
void Calc_Cam_Sp_AFL(void) __asm__("CALC_CAM_SP_AFL");
void Calc_Eff_Lamb(void) __asm__("CALC_EFF_LAMB");
void Calc_Lamb_Ref_Add_TCO(void) __asm__("CALC_LAMB_REF_ADD_TCO");
void Reset_Eff_Lamb(void) __asm__("RESET_EFF_LAMB");

/* lamb_er.c */
void Lookup_Lamb_ER_Ad_Fac(void) __asm__("LOOKUP_LAMB_ER_AD_FAC");
void Reset_ti_er_ad_f4a(void) __asm__("RESET_TI_ER_AD_F4A");
void Set_ti_er_ad_f5c(void) __asm__("SET_TI_ER_AD_F5C");

#endif
