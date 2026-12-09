/*
 * The functions of asw/tps/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_TPS_TPS_H
#define ASW_TPS_TPS_H

/* tps_mmv.c */
void Calc_TPS_AD_MMV_IS(void) __asm__("CALC_TPS_AD_MMV_IS");
void Learn_TPS_AdMmv_IS(void) __asm__("LEARN_TPS_ADMMV_IS");
void NVM_Save_s1b0(void) __asm__("NVM_SAVE_S1B0");
void Restore_TPS_AdMmv_IS(void) __asm__("RESTORE_TPS_ADMMV_IS");

/* tps_sam.c */
void Acq_TPS(void) __asm__("ACQ_TPS");
void Calc_TPS_Av(void) __asm__("CALC_TPS_AV");
void Calc_TPS_ErrSubst(void) __asm__("CALC_TPS_ERRSUBST");
void Calc_TPS_GRD_SAM(void) __asm__("CALC_TPS_GRD_SAM");
void Calc_TPS_Seg(void) __asm__("CALC_TPS_SEG");

/* tps_vs.c */
void Acq_TPS_Mes_Mon(void) __asm__("ACQ_TPS_MES_MON");
void Calc_VS(void) __asm__("CALC_VS");
void Calc_VS_ConfLearn(void) __asm__("CALC_VS_CONFLEARN");
void NVM_Save_s641(void) __asm__("NVM_SAVE_S641");

#endif
