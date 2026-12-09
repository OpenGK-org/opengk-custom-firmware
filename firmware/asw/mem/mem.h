/*
 * The functions of asw/mem/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_MEM_MEM_H
#define ASW_MEM_MEM_H

/* mem_cppwm.c */
void CanPurge_Adapt_Flow(void) __asm__("CANPURGE_ADAPT_FLOW");
void Reset_cppwm_ad_mem_ee0(void) __asm__("RESET_CPPWM_AD_MEM_EE0");

/* mem_s57c.c */
void Calc_ER_Adapt_Upd(void) __asm__("CALC_ER_ADAPT_UPD");
void NVM_Save_s57c(void) __asm__("NVM_SAVE_S57C");
void Reset_iga_er_ad_mem_142(void) __asm__("RESET_IGA_ER_AD_MEM_142");

#endif
