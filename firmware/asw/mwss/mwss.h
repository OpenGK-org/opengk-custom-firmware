/*
 * The functions of asw/mwss/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_MWSS_MWSS_H
#define ASW_MWSS_MWSS_H

/* mwss_sample.c */
void Reset_Df380_408(void) __asm__("RESET_DF380_408");

/* mwss_vdif.c */
void Calc_MWSS_Vdif_2(void) __asm__("CALC_MWSS_VDIF_2");
void Diag_DTC_dd140(void) __asm__("DIAG_DTC_DD140");
void NVM_Save_s642(void) __asm__("NVM_SAVE_S642");

#endif
