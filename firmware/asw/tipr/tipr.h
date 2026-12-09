/*
 * The functions of asw/tipr/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_TIPR_TIPR_H
#define ASW_TIPR_TIPR_H

/* tipr_rest.c */
void Calc_TI_Cor_IVVT(void) __asm__("CALC_TI_COR_IVVT");
void Calc_TI_St_Rest(void) __asm__("CALC_TI_ST_REST");

/* tipr_ti.c */
void Calc_Cyl_InjPhase(void) __asm__("CALC_CYL_INJPHASE");
void Calc_TI_CatHeat(void) __asm__("CALC_TI_CATHEAT");
void Reset_TI_CH(void) __asm__("RESET_TI_CH");
void Reset_ti_ch_9f0(void) __asm__("RESET_TI_CH_9F0");

#endif
