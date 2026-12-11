/*
 * The functions of asw/maf/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_MAF_MAF_H
#define ASW_MAF_MAF_H

/* maf_dif.c */
void Calc_RBM_MAF_Dif_CH(void) __asm__("CALC_RBM_MAF_DIF_CH");
void Calc_TQ_Loss_ECF(void) __asm__("CALC_TQ_LOSS_ECF");
void ClrBits_state_rbm_maf_dif_ch_20a(void) __asm__("CLRBITS_STATE_RBM_MAF_DIF_CH_20A");
void Diag_DTC_MAF_Dif_Ch(void) __asm__("DIAG_DTC_MAF_DIF_CH");
void Diag_MAF_Dif_CH(void) __asm__("DIAG_MAF_DIF_CH");
void Diag_MAF_TPS_Ratio_d1be(void) __asm__("DIAG_MAF_TPS_RATIO_D1BE");
void Set_state_rbm_maf_dif_ch_204(void) __asm__("SET_STATE_RBM_MAF_DIF_CH_204");

/* maf_pu.c */
void Calc_MAF_Dif_CH_Cond(void) __asm__("CALC_MAF_DIF_CH_COND");
void Calc_PL_State_FromVS(void) __asm__("CALC_PL_STATE_FROMVS");
void Calc_t_pu(void) __asm__("CALC_T_PU");
void EngState_TrailThrottle(void) __asm__("ENGSTATE_TRAILTHROTTLE");

/* maf_thr.c */
void Acq_MAF_Mes(void) __asm__("ACQ_MAF_MES");
void Calc_AR_Red_Bas_Thr(void) __asm__("CALC_AR_RED_BAS_THR");
void Detect_MAF_Puls(void) __asm__("DETECT_MAF_PULS");
void Reset_ar_red_bas_thr_530(void) __asm__("RESET_AR_RED_BAS_THR_530");
void Reset_ar_red_bas_thr_ivs_522(void) __asm__("RESET_AR_RED_BAS_THR_IVS_522");
void Reset_MAF_Min_Max(void) __asm__("RESET_MAF_MIN_MAX");

/* maf_tps.c */
void Diag_MAF_Sensor(void) __asm__("DIAG_MAF_SENSOR");
void Diag_MAF_TPS_Ratio(void) __asm__("DIAG_MAF_TPS_RATIO");
void Reset_sum_maf_tps_plaus_diag_2_9f0(void) __asm__("RESET_SUM_MAF_TPS_PLAUS_DIAG_2_9F0");

/* maf_trim.c */
void Calc_MAF_Trim_EOL(void) __asm__("CALC_MAF_TRIM_EOL");
void Calc_MAF_Trim_State(void) __asm__("CALC_MAF_TRIM_STATE");
void NVM_Restore_s632(void) __asm__("NVM_RESTORE_S632");
void NVM_Save_s632(void) __asm__("NVM_SAVE_S632");

/* maf_variables.c */
void Calc_AMP_Pred(void) __asm__("CALC_AMP_PRED");
void Calc_MAF_Model_Const(void) __asm__("CALC_MAF_MODEL_CONST");
void Calc_MAF_Variables(void) __asm__("CALC_MAF_VARIABLES");
void Set_lv_maf_puls(void) __asm__("SET_LV_MAF_PULS");

#endif
