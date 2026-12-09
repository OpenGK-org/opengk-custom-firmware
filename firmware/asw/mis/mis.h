/*
 * The functions of asw/mis/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_MIS_MIS_H
#define ASW_MIS_MIS_H

/* mis_b4.c */
void ClrBits_lv_er_carb_b4_c7c(void) __asm__("CLRBITS_LV_ER_CARB_B4_C7C");
void NVM_Restore_s578(void) __asm__("NVM_RESTORE_S578");
void NVM_Save_s578(void) __asm__("NVM_SAVE_S578");
void Set_lv_er_carb_b4(void) __asm__("SET_LV_ER_CARB_B4");

/* mis_counters.c */
void Calc_Mis_Rate_Err(void) __asm__("CALC_MIS_RATE_ERR");
void Diag_DTC_dd496(void) __asm__("DIAG_DTC_DD496");
void Diag_DTC_dd4a4(void) __asm__("DIAG_DTC_DD4A4");
void Init_Misfire_Counters(void) __asm__("INIT_MISFIRE_COUNTERS");

#endif
