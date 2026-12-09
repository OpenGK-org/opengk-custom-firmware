/*
 * The functions of asw/tqi/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_TQI_TQI_H
#define ASW_TQI_TQI_H

/* tqi_msr.c */
void Calc_TQI_ASR_FAST(void) __asm__("CALC_TQI_ASR_FAST");
void Calc_TQI_Min_Pu(void) __asm__("CALC_TQI_MIN_PU");
void Calc_TQI_MSR(void) __asm__("CALC_TQI_MSR");
void Calc_TQI_Req_MinMax(void) __asm__("CALC_TQI_REQ_MINMAX");
void ClrBits_lv_asr_act_30e(void) __asm__("CLRBITS_LV_ASR_ACT_30E");
void Reset_tq_msr_int_306(void) __asm__("RESET_TQ_MSR_INT_306");
void Reset_tqi_req_slow_2d6(void) __asm__("RESET_TQI_REQ_SLOW_2D6");

/* tqi_tq.c */
int Calc_TQ_Add_Coord(void) __asm__("CALC_TQ_ADD_COORD");
void Calc_TQ_Add_Tra(void) __asm__("CALC_TQ_ADD_TRA");

/* tqi_tqe.c */
void Calc_TQE(void) __asm__("CALC_TQE");
void Calc_TQI_Ref_Bas(void) __asm__("CALC_TQI_REF_BAS");
void Calc_TQI_Sp(void) __asm__("CALC_TQI_SP");
void Set_eff_tot_bas_21e(void) __asm__("SET_EFF_TOT_BAS_21E");

#endif
