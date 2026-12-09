/*
 * The functions of asw/dtc/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_DTC_DTC_H
#define ASW_DTC_DTC_H

/* dtc_activation.c */
void DTC_Calc_Activation_MIL(unsigned mask) __asm__("DTC_CALC_ACTIVATION_MIL");
void DTC_Update_Immediate(unsigned rec, unsigned desc) __asm__("DTC_UPDATE_IMMEDIATE");

/* dtc_adaptive.c */
unsigned char Count_DTC_By_Status_2(unsigned code) __asm__("COUNT_DTC_BY_STATUS_2");
unsigned Read_FreezeFrame_1(unsigned i) __asm__("READ_FREEZEFRAME_1");
unsigned char Reset_Adaptive_LearnedValues(void) __asm__("RESET_ADAPTIVE_LEARNEDVALUES");

/* dtc_debounced.c */
void DTC_Update_Debounced(unsigned rec, unsigned desc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED");
void DTC_Update_Debounced_OBD(unsigned rec, unsigned desc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED_OBD");
void DTC_Update_Imm_V2(unsigned rec, unsigned desc) __asm__("DTC_UPDATE_IMM_V2");
void DTC_Update_Status_MIL(unsigned rec, unsigned desc) __asm__("DTC_UPDATE_STATUS_MIL");

/* dtc_fsd.c */
void Diag_Cat_Eff_SetDTC(void) __asm__("DIAG_CAT_EFF_SETDTC");
void Diag_CP_FSD_SetDTC(void) __asm__("DIAG_CP_FSD_SETDTC");
void Diag_DTC_dd1be(void) __asm__("DIAG_DTC_DD1BE");
void Diag_DTC_dd266(void) __asm__("DIAG_DTC_DD266");
void Diag_DTC_dd274(void) __asm__("DIAG_DTC_DD274");
void Diag_DTC_dd282(void) __asm__("DIAG_DTC_DD282");
void Diag_DTC_dd290(void) __asm__("DIAG_DTC_DD290");
void Diag_DTC_dd29e(void) __asm__("DIAG_DTC_DD29E");
void Diag_DTC_dd2c8(void) __asm__("DIAG_DTC_DD2C8");

#endif
