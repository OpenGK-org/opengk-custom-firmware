/*
 * The functions of asw/mwss/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_MWSS_MWSS_H
#define ASW_MWSS_MWSS_H

/* mwss_sample.c */
void Reset_MWSS_Diag(void) __asm__("RESET_MWSS_DIAG");

/* mwss_vdif.c */
void Calc_MWSS_Vdif_2(void) __asm__("CALC_MWSS_VDIF_2");
void Diag_DTC_MWSS(void) __asm__("DIAG_DTC_MWSS");
void NVM_Save_s642(void) __asm__("NVM_SAVE_S642");

#endif
