/*
 * The functions of asw/ar/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_AR_AR_H
#define ASW_AR_AR_H

/* ar_amp.c */
void Nop_c4080(void) __asm__("NOP_C4080");
void Reset_amp_ad_00c(void) __asm__("RESET_AMP_AD_00C");
void Reset_amp_mdl_026(void) __asm__("RESET_AMP_MDL_026");
void Reset_ar_red_ad_add_048(void) __asm__("RESET_AR_RED_AD_ADD_048");
void Store_AR_Red_Ad_Prev(void) __asm__("STORE_AR_RED_AD_PREV");

/* ar_amp_2.c */
void Calc_AMP_Adapt(void) __asm__("CALC_AMP_ADAPT");
void Calc_AMP_Mdl_Dif_I(void) __asm__("CALC_AMP_MDL_DIF_I");
void Calc_AMP_Model_PI(void) __asm__("CALC_AMP_MODEL_PI");
void Calc_AR_Red(void) __asm__("CALC_AR_RED");
void Calc_HFM_TimeConst(void) __asm__("CALC_HFM_TIMECONST");
void ReducedArea_Adapt(void) __asm__("REDUCEDAREA_ADAPT");
void Reset_uVar1_082(void) __asm__("RESET_UVAR1_082");

/* ar_kgh.c */
void Calc_MAF_HB(void) __asm__("CALC_MAF_HB");
void Calc_MAF_Kgh_Fac(void) __asm__("CALC_MAF_KGH_FAC");
void Calc_MAF_TQI_Ref(void) __asm__("CALC_MAF_TQI_REF");
void Set_lv_cp_set_close_d074(void) __asm__("SET_LV_CP_SET_CLOSE_D074");

#endif
