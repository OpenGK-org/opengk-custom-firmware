/*
 * The functions of asw/imob/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_IMOB_IMOB_H
#define ASW_IMOB_IMOB_H

/* imob_bw.c */
void Imob_Init(void) __asm__("IMOB_INIT");

/* imob_cipher.c */
void SMARTRA_cipher_clock_bit(void) __asm__("SMARTRA_CIPHER_CLOCK_BIT");
void SMARTRA_load_response_compare(const unsigned char *key,
                                   const unsigned char *id,
                                   const unsigned char *chal)
    __asm__("SMARTRA_LOAD_RESPONSE_COMPARE");

/* imob_dtc.c */
void Diag_DTC_Imob(void) __asm__("DIAG_DTC_IMOB");
void Diag_DTC_Imob_D(void) __asm__("DIAG_DTC_IMOB_D");
void SMARTRA_cmd_Arm(void) __asm__("SMARTRA_CMD_ARM");
void SMARTRA_cmd_Arm_2(void) __asm__("SMARTRA_CMD_ARM_2");

/* imob_fmy.c */
void Imob_CommErr_DTC(void) __asm__("IMOB_COMMERR_DTC");
void Imob_DTC_Fmy(void) __asm__("IMOB_DTC_FMY");
void Imob_Cmd_Default(void) __asm__("IMOB_CMD_DEFAULT");
void Imob_Cmd_After_Exchange(void) __asm__("IMOB_CMD_AFTER_EXCHANGE");
void Reset_lv_fmy_imob(void) __asm__("RESET_LV_FMY_IMOB");

/* imob_smartra_4.c */
void SMARTRA_disable(void) __asm__("SMARTRA_DISABLE");
void SMARTRA_Save_data_to_EEPROM(void) __asm__("SMARTRA_SAVE_DATA_TO_EEPROM");

/* imob_smartra_5.c */
unsigned long SMARTRA_gen_challenge_lcg(void) __asm__("SMARTRA_GEN_CHALLENGE_LCG");
void SMARTRA_runtime_auth_sm(void) __asm__("SMARTRA_RUNTIME_AUTH_SM");

/* imob_warn.c */
void Imob_DTC_update_comms(void) __asm__("IMOB_DTC_UPDATE_COMMS");
void Imob_Update_WarnLamp(unsigned code) __asm__("IMOB_UPDATE_WARNLAMP");
void Imob_Ign_On(void) __asm__("IMOB_IGN_ON");
void Imob_Ign_Off(void) __asm__("IMOB_IGN_OFF");

#endif
