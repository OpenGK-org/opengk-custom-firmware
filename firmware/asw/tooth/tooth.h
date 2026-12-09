/*
 * The functions of asw/tooth/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_TOOTH_TOOTH_H
#define ASW_TOOTH_TOOTH_H

/* tooth_ac.c */
void AcComp_AccIn_Alt(void) __asm__("ACCOMP_ACCIN_ALT");
void AcComp_AccIn_Ctl(void) __asm__("ACCOMP_ACCIN_CTL");
void AcComp_AccIn_OffDelay(void) __asm__("ACCOMP_ACCIN_OFFDELAY");
void AcComp_AccIn_VS(void) __asm__("ACCOMP_ACCIN_VS");
void NVM_Save_s640(void) __asm__("NVM_SAVE_S640");
void Set_lv_conf_mis(void) __asm__("SET_LV_CONF_MIS");

/* tooth_ac_2.c */
void AcComp_AccIn_Reset(void) __asm__("ACCOMP_ACCIN_RESET");
void AcComp_PressureCutoff(void) __asm__("ACCOMP_PRESSURECUTOFF");
void AcComp_StartCond(void) __asm__("ACCOMP_STARTCOND");
void Calc_GS_Act_Delay(void) __asm__("CALC_GS_ACT_DELAY");
void Clr_Out_AJ(void) __asm__("CLR_OUT_AJ");

#endif
