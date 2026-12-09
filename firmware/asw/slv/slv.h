/*
 * The functions of asw/slv/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_SLV_SLV_H
#define ASW_SLV_SLV_H

/* slv_mec.c */
void Calc_Inj_Pattern(void) __asm__("CALC_INJ_PATTERN");
void Diag_IVVT_Elec_Slv(void) __asm__("DIAG_IVVT_ELEC_SLV");
void Diag_IVVT_Mec_Eval(void) __asm__("DIAG_IVVT_MEC_EVAL");
void Diag_IVVT_Trip_d62c(void) __asm__("DIAG_IVVT_TRIP_D62C");

/* slv_sid35.c */
void Calc_IGA_St(void) __asm__("CALC_IGA_ST");
void Calc_IGA_ST_FF28(void) __asm__("CALC_IGA_ST_FF28");
void Calc_lamb_sp(void) __asm__("CALC_LAMB_SP");
void Calc_maf_sp(void) __asm__("CALC_MAF_SP");
void Set_lv_diag_trip_avl_ivvt(void) __asm__("SET_LV_DIAG_TRIP_AVL_IVVT");

#endif
