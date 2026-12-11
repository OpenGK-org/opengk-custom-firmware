/*
 * The functions of asw/seg/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_SEG_SEG_H
#define ASW_SEG_SEG_H

/* seg_er.c */
void Calc_ER_Seg_Ad(void) __asm__("CALC_ER_SEG_AD");
void Calc_ER_Seg_Nr(void) __asm__("CALC_ER_SEG_NR");
void Calc_ER_Thd_Adapt(void) __asm__("CALC_ER_THD_ADAPT");
void Calc_Mis_Ctr_Voltage(void) __asm__("CALC_MIS_CTR_VOLTAGE");
void Calc_Mis_FadeOut_TPS(void) __asm__("CALC_MIS_FADEOUT_TPS");
void Dec_T_Seg_Ad_Dly(void) __asm__("DEC_T_SEG_AD_DLY");
void Lookup_Fac_Thd_Er_Tco_Ch(void) __asm__("LOOKUP_FAC_THD_ER_TCO_CH");

/* seg_er_2.c */
void _near Calc_ER_Av_Seg(void) __asm__("CALC_ER_AV_SEG");
void _near Calc_ER_Thd_Adapt_2(void) __asm__("CALC_ER_THD_ADAPT_2");
void _near Calc_IV_Off_ER(void) __asm__("CALC_IV_OFF_ER");
void _near Calc_Mis_Detect_Cond(void) __asm__("CALC_MIS_DETECT_COND");
void _near Diag_IV_Misfire(void) __asm__("DIAG_IV_MISFIRE");

#endif
