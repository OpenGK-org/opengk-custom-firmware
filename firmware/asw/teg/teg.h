/*
 * The functions of asw/teg/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_TEG_TEG_H
#define ASW_TEG_TEG_H

/* teg_cold.c */
void Calc_TEG_Model(void) __asm__("CALC_TEG_MODEL");
void exhaust_gas_sub(void) __asm__("EXHAUST_GAS_SUB");
void Reset_ctr_cold_st_3c2(void) __asm__("RESET_CTR_COLD_ST_3C2");
void Tail_f0ae180_90e(void) __asm__("TAIL_F0AE180_90E");

/* teg_min.c */
void Calc_IGA_Min_TEG(void) __asm__("CALC_IGA_MIN_TEG");
void Calc_TEG_Dyn_Hys(void) __asm__("CALC_TEG_DYN_HYS");
void Reset_iga_min_teg_6dc(void) __asm__("RESET_IGA_MIN_TEG_6DC");

#endif
