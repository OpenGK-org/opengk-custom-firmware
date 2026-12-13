/*
 * The functions of asw/ti/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_TI_TI_H
#define ASW_TI_TI_H

/* ti_cast.c */
void Calc_AST_Enrich_2(void) __asm__("CALC_AST_ENRICH_2");
unsigned Calc_TI_Base_Map(void) __asm__("CALC_TI_BASE_MAP");
void Calc_TI_AS(void) __asm__("CALC_TI_AS");
void Calc_TI_CAST(void) __asm__("CALC_TI_CAST");
void Calc_TI_WUP(void) __asm__("CALC_TI_WUP");
void Calc_TIB(void) __asm__("CALC_TIB");

/* ti_hom.c */
void Calc_AST_Enrich(void) __asm__("CALC_AST_ENRICH");
void Calc_TI_ADD_DLY_VB(void) __asm__("CALC_TI_ADD_DLY_VB");
void Calc_TI_Hom_Base(void) __asm__("CALC_TI_HOM_BASE");
void Calc_TI_Pos_WallFilm(void) __asm__("CALC_TI_POS_WALLFILM");

/* ti_vo.c */
void Calc_Fac_WF_VO(void) __asm__("CALC_FAC_WF_VO");
void Calc_FAC_WF_VO_Fdout(void) __asm__("CALC_FAC_WF_VO_FDOUT");
void Init_WF_VO(void) __asm__("INIT_WF_VO");
void WallFilm_VO_Comp(void) __asm__("WALLFILM_VO_COMP");

#endif
