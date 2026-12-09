/*
 * The functions of asw/evap/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_EVAP_EVAP_H
#define ASW_EVAP_EVAP_H

/* evap_ratio.c */
void Calc_Evap_RBM_Cond(void) __asm__("CALC_EVAP_RBM_COND");
void Reset_lv_err_maf_tps_ratio_2_24e(void) __asm__("RESET_LV_ERR_MAF_TPS_RATIO_2_24E");

/* evap_s200.c */
void NVM_Save_s200(void) __asm__("NVM_SAVE_S200");
void Restore_Evap_Ctrs(void) __asm__("RESTORE_EVAP_CTRS");

#endif
