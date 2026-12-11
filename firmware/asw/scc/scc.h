/*
 * The functions of asw/scc/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_SCC_SCC_H
#define ASW_SCC_SCC_H

/* scc_eff.c */
void Calc_Eff_SCC_Av(void) __asm__("CALC_EFF_SCC_AV");
void Calc_Eff_SCC_Pattern(void) __asm__("CALC_EFF_SCC_PATTERN");
void Reset_Eff_SCC(void) __asm__("RESET_EFF_SCC");

/* scc_eff_2.c */
void Calc_Eff_SCC_Upd(void) __asm__("CALC_EFF_SCC_UPD");
void Reset_Nr_IV_SCC(void) __asm__("RESET_NR_IV_SCC");

#endif
