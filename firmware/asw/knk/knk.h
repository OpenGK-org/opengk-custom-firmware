/*
 * The functions of asw/knk/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_KNK_KNK_H
#define ASW_KNK_KNK_H

/* knk_iga.c */
void Dec_IGA_Knk_Diag_Dly(void) __asm__("DEC_IGA_KNK_DIAG_DLY");
void Init_IGA_Knk_Adapt(void) __asm__("INIT_IGA_KNK_ADAPT");
void Init_Knock_State(void) __asm__("INIT_KNOCK_STATE");
void Restore_Knks_Gain_NVM(void) __asm__("RESTORE_KNKS_GAIN_NVM");

/* knk_iga_2.c */
void Calc_IGA_Ad2_Knk(void) __asm__("CALC_IGA_AD2_KNK");
void Calc_Knk_Ad_Ast(void) __asm__("CALC_KNK_AD_AST");
void Store_IGA_Knk_Ad_NVM(void) __asm__("STORE_IGA_KNK_AD_NVM");

/* knk_maps.c */
void Calc_Fac_IGA_Max_Knk(void) __asm__("CALC_FAC_IGA_MAX_KNK");
void Clamp_IGA_Knk_Maps(void) __asm__("CLAMP_IGA_KNK_MAPS");
void Store_Knks_Gain_NVM(void) __asm__("STORE_KNKS_GAIN_NVM");

#endif
