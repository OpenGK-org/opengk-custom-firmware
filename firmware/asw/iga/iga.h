/*
 * The functions of asw/iga/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_IGA_IGA_H
#define ASW_IGA_IGA_H

/* iga_av.c */
void Calc_EFF_IGA(void) __asm__("CALC_EFF_IGA");
void Calc_IGA_Av(void) __asm__("CALC_IGA_AV");
void ClrBits_lv_ch_060(void) __asm__("CLRBITS_LV_CH_060");
void Init_IGA_St_Ramp(void) __asm__("INIT_IGA_ST_RAMP");

/* iga_er.c */
void Calc_ER_Std(void) __asm__("CALC_ER_STD");
void Calc_FacTqReqClu_Hys(void) __asm__("CALC_FACTQREQCLU_HYS");
void Lookup_IGA_ER_Ad_Fac(void) __asm__("LOOKUP_IGA_ER_AD_FAC");
void Reset_ER_Std_Av(void) __asm__("RESET_ER_STD_AV");
void Reset_iga_er_ad_add_b4a(void) __asm__("RESET_IGA_ER_AD_ADD_B4A");

/* iga_ext.c */
void Calc_IGA_Bas(void) __asm__("CALC_IGA_BAS");
void Calc_IGA_Bas_Cor(void) __asm__("CALC_IGA_BAS_COR");
void Calc_IGA_Dif_Min_Ext_Lim(void) __asm__("CALC_IGA_DIF_MIN_EXT_LIM");
void Calc_IGA_Min(void) __asm__("CALC_IGA_MIN");
void Init_IGA_Dif_Min_Ext(void) __asm__("INIT_IGA_DIF_MIN_EXT");
void Reset_cVar1_bb2(void) __asm__("RESET_CVAR1_BB2");
void Set_iga_bas_cor_a10(void) __asm__("SET_IGA_BAS_COR_A10");

/* iga_mpl.c */
void Calc_EFF_IGA_SP(void) __asm__("CALC_EFF_IGA_SP");
void Calc_IGA_Tra_Knk(void) __asm__("CALC_IGA_TRA_KNK");
void Calc_Inh_IGC(void) __asm__("CALC_INH_IGC");
void Lookup_IGA_Tra_Fac(void) __asm__("LOOKUP_IGA_TRA_FAC");
void Reset_ign_mpl_crk_max_c7e(void) __asm__("RESET_IGN_MPL_CRK_MAX_C7E");
void Reset_mpl_iga_act_c8a(void) __asm__("RESET_MPL_IGA_ACT_C8A");
void Set_iga_sp_e36(void) __asm__("SET_IGA_SP_E36");

/* iga_ref.c */
void Calc_IGA_Ref(void) __asm__("CALC_IGA_REF");
void Calc_IGA_Ref_Cor(void) __asm__("CALC_IGA_REF_COR");
void Calc_IGA_Temp_Cor(void) __asm__("CALC_IGA_TEMP_COR");
void Calc_IGA_TempFac(void) __asm__("CALC_IGA_TEMPFAC");
void Set_iga_ref_cor_f66(void) __asm__("SET_IGA_REF_COR_F66");

/* iga_window.c */
void Check_N_Window(unsigned char *w) __asm__("CHECK_N_WINDOW");

#endif
