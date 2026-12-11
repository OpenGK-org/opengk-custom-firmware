/*
 * The functions of asw/iga/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_IGA_IGA_H
#define ASW_IGA_IGA_H

/* iga_av.c */
void Calc_EFF_IGA(void) __asm__("CALC_EFF_IGA");
void Calc_IGA_Av(void) __asm__("CALC_IGA_AV");
void ClrBits_lv_ch(void) __asm__("CLRBITS_LV_CH");
void Init_IGA_St_Ramp(void) __asm__("INIT_IGA_ST_RAMP");

/* iga_er.c */
void Calc_ER_Std(void) __asm__("CALC_ER_STD");
void Calc_FacTqReqClu_Hys(void) __asm__("CALC_FACTQREQCLU_HYS");
void Lookup_IGA_ER_Ad_Fac(void) __asm__("LOOKUP_IGA_ER_AD_FAC");
void Reset_ER_Std_Av(void) __asm__("RESET_ER_STD_AV");
void Reset_iga_er_ad_add(void) __asm__("RESET_IGA_ER_AD_ADD");

/* iga_ext.c */
void Calc_IGA_Bas(void) __asm__("CALC_IGA_BAS");
void Calc_IGA_Bas_Cor(void) __asm__("CALC_IGA_BAS_COR");
void Calc_IGA_Dif_Min_Ext_Lim(void) __asm__("CALC_IGA_DIF_MIN_EXT_LIM");
void Calc_IGA_Min(void) __asm__("CALC_IGA_MIN");
void Init_IGA_Dif_Min_Ext(void) __asm__("INIT_IGA_DIF_MIN_EXT");
void Calc_IGA_Min_Tco_Cor(void) __asm__("CALC_IGA_MIN_TCO_COR");
void Set_iga_bas_cor(void) __asm__("SET_IGA_BAS_COR");

/* iga_mpl.c */
void Calc_EFF_IGA_SP(void) __asm__("CALC_EFF_IGA_SP");
void Calc_IGA_Tra_Knk(void) __asm__("CALC_IGA_TRA_KNK");
void Calc_Inh_IGC(void) __asm__("CALC_INH_IGC");
void Lookup_IGA_Tra_Fac(void) __asm__("LOOKUP_IGA_TRA_FAC");
void Reset_ign_mpl_crk_max(void) __asm__("RESET_IGN_MPL_CRK_MAX");
void Reset_mpl_iga_act(void) __asm__("RESET_MPL_IGA_ACT");
void Set_iga_sp(void) __asm__("SET_IGA_SP");

/* iga_ref.c */
void Calc_IGA_Ref(void) __asm__("CALC_IGA_REF");
void Calc_IGA_Ref_Cor(void) __asm__("CALC_IGA_REF_COR");
void Calc_IGA_Temp_Cor(void) __asm__("CALC_IGA_TEMP_COR");
void Calc_IGA_TempFac(void) __asm__("CALC_IGA_TEMPFAC");
void Set_iga_ref_cor(void) __asm__("SET_IGA_REF_COR");

/* iga_window.c */
void Check_N_Window(unsigned char *w) __asm__("CHECK_N_WINDOW");

#endif
