/*
 * The functions of asw/bank/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_BANK_BANK_H
#define ASW_BANK_BANK_H

/* bank_s1b4.c */
void Calc_Conf_CatEff(void) __asm__("CALC_CONF_CATEFF");
void LamAdapt_TI_NVM_Restore(void) __asm__("LAMADAPT_TI_NVM_RESTORE");
void NVM_Save_s1b4(void) __asm__("NVM_SAVE_S1B4");
void Reset_ctr_cold_st_b96(void) __asm__("RESET_CTR_COLD_ST_B96");

#endif
