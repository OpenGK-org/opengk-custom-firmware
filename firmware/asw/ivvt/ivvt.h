/*
 * The functions of asw/ivvt/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_IVVT_IVVT_H
#define ASW_IVVT_IVVT_H

/* ivvt_cam.c */
void Calc_IVVT_CamAd_Pos(const unsigned *rec) __asm__("CALC_IVVT_CAMAD_POS");
void IVVT_Set_RamPtr_3(void) __asm__("IVVT_SET_RAMPTR_3");

/* ivvt_cam_2.c */
void Calc_Cam_Sp_Add(void) __asm__("CALC_CAM_SP_ADD");
void Calc_Cam_Sp_Add_2(void) __asm__("CALC_CAM_SP_ADD_2");
void Calc_IVVT_CamSp_Add(void) __asm__("CALC_IVVT_CAMSP_ADD");

/* ivvt_cam_3.c */
void IVVT_CamSp_Group(void) __asm__("IVVT_CAMSP_GROUP");
void IVVT_Diag_Group(void) __asm__("IVVT_DIAG_GROUP");
void IVVT_MesStep_Tick(void) __asm__("IVVT_MESSTEP_TICK");
void IVVT_Reset_CamSp(void) __asm__("IVVT_RESET_CAMSP");
void IVVT_Save_CamDif(void) __asm__("IVVT_SAVE_CAMDIF");
void IVVT_Task_Group_1(void) __asm__("IVVT_TASK_GROUP_1");
void IVVT_Task_Group_2(void) __asm__("IVVT_TASK_GROUP_2");

/* ivvt_clc.c */
void Calc_Cam_Sp_Clc(void) __asm__("CALC_CAM_SP_CLC");
void Calc_Cam_Sp_Ctl(void) __asm__("CALC_CAM_SP_CTL");
void Calc_IVVT_CamSp_Clc_2(void) __asm__("CALC_IVVT_CAMSP_CLC_2");
void Calc_IVVT_CamSp_Fac(void) __asm__("CALC_IVVT_CAMSP_FAC");

/* ivvt_freq.c */
void Calc_IVVT_HPWM_Freq(void) __asm__("CALC_IVVT_HPWM_FREQ");
void Calc_IVVT_PWM_Freq(const unsigned *p) __asm__("CALC_IVVT_PWM_FREQ");
void Calc_IVVT_PWM_Freq_2(const unsigned *p) __asm__("CALC_IVVT_PWM_FREQ_2");
void IVVT_OCV_Meas_2(const unsigned *p) __asm__("IVVT_OCV_MEAS_2");

/* ivvt_hold.c */
void Calc_IVVT_CamAd_Hold(const unsigned *p) __asm__("CALC_IVVT_CAMAD_HOLD");
void Calc_IVVT_HPWM_Adapt(const unsigned *p) __asm__("CALC_IVVT_HPWM_ADAPT");
void IVVT_MesStep_a(void) __asm__("IVVT_MESSTEP_A");
void IVVT_MesStep_b(void) __asm__("IVVT_MESSTEP_B");
void Set_IVVT_Cam_M_D0(const unsigned *p) __asm__("SET_IVVT_CAM_M_D0");

/* ivvt_inci.c */
_Bool Diag_DTC_AD_Mec_Ref_IVVT(unsigned r) __asm__("DIAG_DTC_AD_MEC_REF_IVVT");
void Diag_IVVT_CamDif_Inci(void) __asm__("DIAG_IVVT_CAMDIF_INCI");
_Bool Diag_DTC_Tooth_Off_IVVT(unsigned r) __asm__("DIAG_DTC_TOOTH_OFF_IVVT");
_Bool Diag_DTC_Cam_Dif_IVVT(unsigned r) __asm__("DIAG_DTC_CAM_DIF_IVVT");

/* ivvt_meas.c */
void Diag_DTC_P0016(const unsigned *rec) __asm__("DIAG_DTC_P0016");
void Diag_IVVT_Elec_SetDTC(void) __asm__("DIAG_IVVT_ELEC_SETDTC");
void IVVT_CamMeas_Dispatch(const unsigned *rec) __asm__("IVVT_CAMMEAS_DISPATCH");
void Set_cam_dif_int_save_ivvt_in_1(void) __asm__("SET_CAM_DIF_INT_SAVE_IVVT_IN_1");

/* ivvt_ocv.c */
void Calc_IVVT_Delay(void) __asm__("CALC_IVVT_DELAY");
void IVVT_MesStep_d(void) __asm__("IVVT_MESSTEP_D");
void IVVT_MesStep_e(void) __asm__("IVVT_MESSTEP_E");
void IVVT_OCV_Meas_1(const unsigned *rec, unsigned r6 __attribute__((c166_regparam("R6"))))
    __asm__("IVVT_OCV_MEAS_1");

/* ivvt_ptrs.c */
void IVVT_Set_RamPtrs(unsigned char *const *src) __asm__("IVVT_SET_RAMPTRS");
void Reset_Cam_Ad_IVVT(void) __asm__("RESET_CAM_AD_IVVT");

/* ivvt_pwm.c */
void Calc_IVVT_HPWM_Base(void) __asm__("CALC_IVVT_HPWM_BASE");
void Ctl_IVVT_OCV_PWM(const unsigned *c) __asm__("CTL_IVVT_OCV_PWM");
void IVVT_MesStep_c(void) __asm__("IVVT_MESSTEP_C");
void Set_IVVT_PWM_State(void) __asm__("SET_IVVT_PWM_STATE");

/* ivvt_ram.c */
void IVVT_CamAd_State(void) __asm__("IVVT_CAMAD_STATE");
void IVVT_Set_RamPtr_1(void) __asm__("IVVT_SET_RAMPTR_1");
void IVVT_Set_RamPtr_2(void) __asm__("IVVT_SET_RAMPTR_2");
void Nop_b4872(void) __asm__("NOP_B4872");
void Set_Idx_Cam_Ad(unsigned char *const *src) __asm__("SET_IDX_CAM_AD");

/* ivvt_raw.c */
void Acq_Cam_Raw(void) __asm__("ACQ_CAM_RAW");
void Calc_fac_vvt_1(void) __asm__("CALC_FAC_VVT_1");
void Snapshot_MAF_IVVT(void) __asm__("SNAPSHOT_MAF_IVVT");

/* ivvt_short.c */
void Diag_IVVT_ShortTrip(void) __asm__("DIAG_IVVT_SHORTTRIP");
_Bool Set_IVVT_Trip_Avl(unsigned r12) __asm__("SET_IVVT_TRIP_AVL");

/* ivvt_transition.c */
void IdleSpeedAdapt_Cond(void) __asm__("IDLESPEEDADAPT_COND");
void IVVT_Set_Inhibit(void) __asm__("IVVT_SET_INHIBIT");
void IVVT_State_Transition(void) __asm__("IVVT_STATE_TRANSITION");
void Reset_state_ivvt(void) __asm__("RESET_STATE_IVVT");
void Start_Tmr_IVVT_Toil(void) __asm__("START_TMR_IVVT_TOIL");

/* ivvt_tmag.c */
void Calc_TMag_IVVT(void) __asm__("CALC_TMAG_IVVT");
void Calc_TMag_IVVT_Slv(void) __asm__("CALC_TMAG_IVVT_SLV");

#endif
