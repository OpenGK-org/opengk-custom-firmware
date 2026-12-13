/*
 * The functions of asw/tcu/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_TCU_TCU_H
#define ASW_TCU_TCU_H

/* tcu_default.c */
void Calc_MAF_Dif_CH_Upd(void) __asm__("CALC_MAF_DIF_CH_UPD");
void CAN1_SetDefault_TcsSignals(void) __asm__("CAN1_SETDEFAULT_TCSSIGNALS");
void CAN1_SetDefault_TcuSignals(void) __asm__("CAN1_SETDEFAULT_TCUSIGNALS");
void CAN1_SetDefault_WheelSpeeds(void) __asm__("CAN1_SETDEFAULT_WHEELSPEEDS");

/* tcu_s5aa.c */
void NVM_Restore_s5aa(void) __asm__("NVM_RESTORE_S5AA");
void NVM_Restore_s5ae(void) __asm__("NVM_RESTORE_S5AE");
void NVM_Save_s5aa(void) __asm__("NVM_SAVE_S5AA");
void NVM_Save_s5ae(void) __asm__("NVM_SAVE_S5AE");
void Reset_Conf_TCS(void) __asm__("RESET_CONF_TCS");
void Reset_Conf_TCU(void) __asm__("RESET_CONF_TCU");

#endif
