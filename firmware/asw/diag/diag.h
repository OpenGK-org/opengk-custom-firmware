/*
 * The functions of asw/diag/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_DIAG_DIAG_H
#define ASW_DIAG_DIAG_H

/* diag_by.c */
unsigned Count_DTC_By_Status(unsigned code) __asm__("COUNT_DTC_BY_STATUS");
void Find_DTC_By_Status(unsigned code) __asm__("FIND_DTC_BY_STATUS");

/* diag_dur.c */
void Clamp_IGC_Dur_Min(void) __asm__("CLAMP_IGC_DUR_MIN");
void Clamp_IGC_Dur_Min_2(void) __asm__("CLAMP_IGC_DUR_MIN_2");
void Diag_DTC_ISA(void) __asm__("DIAG_DTC_ISA");

/* diag_nvm.c */
unsigned _near Parse_Serial_Nibbles(void) __asm__("PARSE_SERIAL_NIBBLES");
void Set_Conf_Ad_Rst(void) __asm__("SET_CONF_AD_RST");
void Set_PL_Flags(void) __asm__("SET_PL_FLAGS");

/* diag_output.c */
void Diag_Output_EGR(void) __asm__("DIAG_OUTPUT_EGR");
void Diag_Output_SecAir(void) __asm__("DIAG_OUTPUT_SECAIR");
void Reset_Output_Stage_Diag(void) __asm__("RESET_OUTPUT_STAGE_DIAG");
void Reset_Relay_Diag(void) __asm__("RESET_RELAY_DIAG");

/* diag_s1a4.c */
void NVM_Restore_s1a4(void) __asm__("NVM_RESTORE_S1A4");
void NVM_Save_s1a4(void) __asm__("NVM_SAVE_S1A4");
void Set_maf_fac_alti_mmv_7a6(void) __asm__("SET_MAF_FAC_ALTI_MMV_7A6");

/* diag_s1a8.c */
void NVM_Restore_s1a8(void) __asm__("NVM_RESTORE_S1A8");
void NVM_Save_s1a8(void) __asm__("NVM_SAVE_S1A8");
void Tail_f0c400c_918(void) __asm__("TAIL_F0C400C_918");

/* diag_s1ce.c */
void Calc_LS_Down_OBD2_Mod6(void) __asm__("CALC_LS_DOWN_OBD2_MOD6");
void NVM_Restore_s1ce_MisCtr(void) __asm__("NVM_RESTORE_S1CE_MISCTR");
void NVM_Save_s1ce_MisCtr(void) __asm__("NVM_SAVE_S1CE_MISCTR");

/* diag_s3da.c */
void Diag_VS_Plaus(void) __asm__("DIAG_VS_PLAUS");
void NVM_Restore_s3da(void) __asm__("NVM_RESTORE_S3DA");

/* diag_s4aa.c */
void NVM_Save_s4aa(void) __asm__("NVM_SAVE_S4AA");
void Restore_ER_Adapt(void) __asm__("RESTORE_ER_ADAPT");

/* diag_s4c2.c */
void NVM_Restore_s4c2(void) __asm__("NVM_RESTORE_S4C2");
void NVM_Save_s210b(void) __asm__("NVM_SAVE_S210B");
void NVM_Save_s5dc(void) __asm__("NVM_SAVE_S5DC");

/* diag_s56e.c */
void NVM_Restore_s56e(void) __asm__("NVM_RESTORE_S56E");
void NVM_Restore_s574(void) __asm__("NVM_RESTORE_S574");

/* diag_s56e_2.c */
void NVM_Save_s56e(void) __asm__("NVM_SAVE_S56E");
void NVM_Save_s574(void) __asm__("NVM_SAVE_S574");

/* diag_s582.c */
void NVM_Save_s582_CamAd(void) __asm__("NVM_SAVE_S582_CAMAD");

/* diag_s5c6.c */
void Calc_Fcut_State(void) __asm__("CALC_FCUT_STATE");
void NVM_Restore_s5c6(void) __asm__("NVM_RESTORE_S5C6");
void NVM_Save_s1fa(void) __asm__("NVM_SAVE_S1FA");
void NVM_Save_s5c6(void) __asm__("NVM_SAVE_S5C6");
void Reset__ctr_km_mil_on_166(void) __asm__("RESET__CTR_KM_MIL_ON_166");

/* diag_s5ce.c */
void NVM_Restore_s5ce(void) __asm__("NVM_RESTORE_S5CE");
void NVM_Save_s5ce(void) __asm__("NVM_SAVE_S5CE");

/* diag_s62eb.c */
void NVM_Restore_s62eb(void) __asm__("NVM_RESTORE_S62EB");
void NVM_Save_s62eb(void) __asm__("NVM_SAVE_S62EB");
void Set_TCO_Stop(void) __asm__("SET_TCO_STOP");

#endif
