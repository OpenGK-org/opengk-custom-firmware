/*
 * The functions of asw/tq/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_TQ_TQ_H
#define ASW_TQ_TQ_H

/* tq_dif.c */
void Calc_TQ_DIF_IS_AD(void) __asm__("CALC_TQ_DIF_IS_AD");
void Reset_TQ_Dif_IS_Ad(void) __asm__("RESET_TQ_DIF_IS_AD");

/* tq_gs.c */
void Calc_TQ_Min_Clu(void) __asm__("CALC_TQ_MIN_CLU");
void Calc_TQI_GS_FAST_DEC(void) __asm__("CALC_TQI_GS_FAST_DEC");
void Calc_TQI_Req_Driv(void) __asm__("CALC_TQI_REQ_DRIV");
void Init_TQ_Lamb_Defaults(void) __asm__("INIT_TQ_LAMB_DEFAULTS");
void Reset_Df748_14e(void) __asm__("RESET_DF748_14E");
void Reset_tqi_gs_slow_dec_196(void) __asm__("RESET_TQI_GS_SLOW_DEC_196");

/* tq_isc.c */
void Calc_TQ_Add_IS_Pred(void) __asm__("CALC_TQ_ADD_IS_PRED");
void Calc_TQ_DIF_I_IS(void) __asm__("CALC_TQ_DIF_I_IS");
void Calc_TQ_DIF_P_D_IS(void) __asm__("CALC_TQ_DIF_P_D_IS");
void ClrBits_lv_dc_rbm_5d0(void) __asm__("CLRBITS_LV_DC_RBM_5D0");
void Init_ISC_State(void) __asm__("INIT_ISC_STATE");

/* tq_req.c */
void Calc_Fac_TQ_Req(void) __asm__("CALC_FAC_TQ_REQ");
void Calc_TQ_Req_Clu(void) __asm__("CALC_TQ_REQ_CLU");

/* tq_st.c */
void Calc_Fcut_Fast(void) __asm__("CALC_FCUT_FAST");
void Calc_TQ_St(void) __asm__("CALC_TQ_ST");

/* tq_t1.a66 */
void Read_T1_Extended(void *t) __asm__("READ_T1_EXTENDED");
void Reset_CC26IC_f1a(void) __asm__("RESET_CC26IC_F1A");
void Reset_CC26IC_f38(void) __asm__("RESET_CC26IC_F38");

#endif
