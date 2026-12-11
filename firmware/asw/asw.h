/*
 * The functions of asw/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_ASW_H
#define ASW_ASW_H

/* acc.c */
void Calc_TQ_Loss_Acc(void) __asm__("CALC_TQ_LOSS_ACC");
void Calc_TQI_AV_EMS(void) __asm__("CALC_TQI_AV_EMS");
void Reset_t_acc_fast_862(void) __asm__("RESET_T_ACC_FAST_862");

/* acp.c */
void Calc_ACP(void) __asm__("CALC_ACP");
void Calc_ACP_State(void) __asm__("CALC_ACP_STATE");
void Diag_ACP_Sensor(void) __asm__("DIAG_ACP_SENSOR");
void Set_Conf_ACP(void) __asm__("SET_CONF_ACP");

/* alti.c */
void Calc_MAF_Alti_Cor(void) __asm__("CALC_MAF_ALTI_COR");
void Calc_maf_fac_alti_mmv(void) __asm__("CALC_MAF_FAC_ALTI_MMV");

/* avl.c */
void Calc_AR_Red_Avl(void) __asm__("CALC_AR_RED_AVL");
void Calc_MAF_Max_Tot(void) __asm__("CALC_MAF_MAX_TOT");

/* backup.c */
void Backup_ER_Adapt(void) __asm__("BACKUP_ER_ADAPT");
void Backup_ER_Adapt_Seg(void) __asm__("BACKUP_ER_ADAPT_SEG");
void Init_DTC_Shadow_Table(void) __asm__("INIT_DTC_SHADOW_TABLE");
void NVM_Save_s3da(void) __asm__("NVM_SAVE_S3DA");

/* comm/comm_lid.c */
unsigned char Calc_Inh_IV_AS(unsigned char lid) __asm__("CALC_INH_IV_AS");
unsigned KWP_App_IOControl_By_LocalId(unsigned char lid, unsigned char *out)
    __asm__("KWP_APP_IOCONTROL_BY_LOCALID");
void KWP_SID21_ResolveLID_Descriptor(unsigned char lid) __asm__("KWP_SID21_RESOLVELID_DESCRIPTOR");

/* can1.a66 */
unsigned char CAN1_Rx_ReadObject(unsigned char obj) __asm__("CAN1_RX_READOBJECT");
unsigned char CAN1_Tx_SendObject(unsigned char obj) __asm__("CAN1_TX_SENDOBJECT");

/* can2.a66 */
unsigned char CCP_GetCalPageStatus_0x1c(unsigned char *cmd) __asm__("CCP_GETCALPAGESTATUS_0X1C");

/* cfa.c */
void Calc_VS_STATE_CFA(void) __asm__("CALC_VS_STATE_CFA");
void Reset_state_cfa_is_92a(void) __asm__("RESET_STATE_CFA_IS_92A");

/* ch.c */
void Calc_MAF_Int_CH(void) __asm__("CALC_MAF_INT_CH");
void CatHeat_Coord(void) __asm__("CATHEAT_COORD");
void Reset_lv_ch_294(void) __asm__("RESET_LV_CH_294");

/* cle.c */
void IVVT_OCV_CleanSlv(void) __asm__("IVVT_OCV_CLEANSLV");
void Set_ctr_cyc_cle_slv_ivvt_f22(void) __asm__("SET_CTR_CYC_CLE_SLV_IVVT_F22");

/* co.c */
void Calc_TI_CO_IS(void) __asm__("CALC_TI_CO_IS");
void NVM_Save_s63e(void) __asm__("NVM_SAVE_S63E");

/* cod.c */
void Calc_Ready_DC_Ctr(void) __asm__("CALC_READY_DC_CTR");
void Diag_Coding_MAF_TPS_Plaus(void) __asm__("DIAG_CODING_MAF_TPS_PLAUS");
void Init_Fault_Table_1(void) __asm__("INIT_FAULT_TABLE_1");
void Init_Fault_Table_2(void) __asm__("INIT_FAULT_TABLE_2");

/* conv.c */
void Calc_TQ_Add_CH(void) __asm__("CALC_TQ_ADD_CH");
void Calc_TqConverter(void) __asm__("CALC_TQCONVERTER");
void Reset_tq_conv_036(void) __asm__("RESET_TQ_CONV_036");

/* cop.c */
void Calc_COP_IGA_TI(void) __asm__("CALC_COP_IGA_TI");
void Calc_ECU_Diag_SF(void) __asm__("CALC_ECU_DIAG_SF");
void Set_Conf_VS(void) __asm__("SET_CONF_VS");

/* cps.c */
void _near CanPurge_Reset(void) __asm__("CANPURGE_RESET");
void Tail_f0b28ec_99e(void) __asm__("TAIL_F0B28EC_99E");

/* crank.c */
void Calc_Seg_Timing(void) __asm__("CALC_SEG_TIMING");
void Tail_f0b7bc8_bf8(void) __asm__("TAIL_F0B7BC8_BF8");

/* crk.c */
void Dec_Ctr_Seg_Cam_Lih(void) __asm__("DEC_CTR_SEG_CAM_LIH");
void Diag_DTC_Crk(void) __asm__("DIAG_DTC_CRK");
void Reset_Cam_Diag(void) __asm__("RESET_CAM_DIAG");
void Reset_Crk_Sync_Err(void) __asm__("RESET_CRK_SYNC_ERR");
void Set_Abc_Crk_Cam_Err(void) __asm__("SET_ABC_CRK_CAM_ERR");

/* cur.c */
void Calc_LS_Cur_Down(void) __asm__("CALC_LS_CUR_DOWN");
void Calc_LS_Cur_Down_2(void) __asm__("CALC_LS_CUR_DOWN_2");
void Calc_LS_Cur_Up(void) __asm__("CALC_LS_CUR_UP");
void Calc_LS_Cur_Up_2(void) __asm__("CALC_LS_CUR_UP_2");
void Diag_LS_Down_Response(unsigned r8 __attribute__((c166_regparam("R8"))),
                           unsigned r9 __attribute__((c166_regparam("R9"))))
    __asm__("DIAG_LS_DOWN_RESPONSE");
void Diag_LS_Up_Response(unsigned r8 __attribute__((c166_regparam("R8"))),
                         unsigned r9 __attribute__((c166_regparam("R9"))))
    __asm__("DIAG_LS_UP_RESPONSE");

/* cycnr.c */
void DiagCP_SetActive(void) __asm__("DIAGCP_SETACTIVE");
void Set_lv_act_diagcps(void) __asm__("SET_LV_ACT_DIAGCPS");
void Set_lv_act_diagcps_43F8(void) __asm__("SET_LV_ACT_DIAGCPS_43F8");

/* cyl.c */
void SeqFuelCut_CylSel(void) __asm__("SEQFUELCUT_CYLSEL");

/* di.c */
void _near Calc_MAF_Cyl_Delay(void) __asm__("CALC_MAF_CYL_DELAY");
void _near CanPurge_Calc_FuelFlow(void) __asm__("CANPURGE_CALC_FUELFLOW");
void _near CanPurge_Calc_RelFlow(void) __asm__("CANPURGE_CALC_RELFLOW");
void _near CanPurge_Control_SM(void) __asm__("CANPURGE_CONTROL_SM");

/* driv.c */
void Calc_Fac_TQ_Req_TPS(void) __asm__("CALC_FAC_TQ_REQ_TPS");
void Calc_TMag_IVVT(void) __asm__("CALC_TMAG_IVVT");
void Calc_TMag_IVVT_Slv(void) __asm__("CALC_TMAG_IVVT_SLV");
void Calc_TQI_Max(void) __asm__("CALC_TQI_MAX");

/* dyw.c */
void Calc_DynWatch_DYW(void) __asm__("CALC_DYNWATCH_DYW");
void _near Calc_Lam_Dly_PI(unsigned char *b) __asm__("CALC_LAM_DLY_PI");
void Calc_Lam_MV_Dyw(void) __asm__("CALC_LAM_MV_DYW");
void _near Reset_Lam_Dly_P(unsigned char *b) __asm__("RESET_LAM_DLY_P");
void Reset_Ctr_Ad_Dyw(void) __asm__("RESET_CTR_AD_DYW");

/* evac.c */
void _near Calc_DiagCP_Evac_Slop(void) __asm__("CALC_DIAGCP_EVAC_SLOP");
void _near Calc_Slop_MMV(void) __asm__("CALC_SLOP_MMV");

/* ex.c */
void Calc_prs_ex(void) __asm__("CALC_PRS_EX");
void Calc_prs_ex_c47b(void) __asm__("CALC_PRS_EX_C47B");
void Set_state_iv(void) __asm__("SET_STATE_IV");

/* fco.c */
void Calc_TI_RFU(void) __asm__("CALC_TI_RFU");
unsigned char Lookup_Alti_Cor_MMV(void) __asm__("LOOKUP_ALTI_COR_MMV");

/* fcut.c */
void Calc_N_PRED_MAX_LIM(void) __asm__("CALC_N_PRED_MAX_LIM");
unsigned Reset_pv_av_h_9d8(void) __asm__("RESET_PV_AV_H_9D8");
void Set_TQI_N_Max(void) __asm__("SET_TQI_N_MAX");

/* fmy.c */
void Calc_Fmy_Count(void) __asm__("CALC_FMY_COUNT");
void DTC_Capture_FreezeFrame(void) __asm__("DTC_CAPTURE_FREEZEFRAME");
void Find_Fmy_Slot(unsigned code, unsigned char slot __attribute__((c166_regparam("R8"))))
    __asm__("FIND_FMY_SLOT");
void NVM_Restore_s210(void) __asm__("NVM_RESTORE_S210");
void NVM_Save_s210(void) __asm__("NVM_SAVE_S210");
void Set_Conf_MIL_FMY(void) __asm__("SET_CONF_MIL_FMY");

/* frq.c */
void Calc_RBM_VLS_Up_Frq(void) __asm__("CALC_RBM_VLS_UP_FRQ");
void ClrBits_state_rbm_vls_up_frq_5c6(void) __asm__("CLRBITS_STATE_RBM_VLS_UP_FRQ_5C6");
void Reset_state_rbm_vls_up_frq_5bc(void) __asm__("RESET_STATE_RBM_VLS_UP_FRQ_5BC");

/* fsd.c */
void Calc_Ctr_Stop_FSD(void) __asm__("CALC_CTR_STOP_FSD");
void Calc_Ctr_Stop_FSD_2(void) __asm__("CALC_CTR_STOP_FSD_2");
void Calc_FSD_OBD2_Ratio(void) __asm__("CALC_FSD_OBD2_RATIO");
void Calc_Inh_FSD_CP(void) __asm__("CALC_INH_FSD_CP");

/* gr.c */
void DriveTrain_Engaged(void) __asm__("DRIVETRAIN_ENGAGED");
void GearRatio_Detect(void) __asm__("GEARRATIO_DETECT");
void Init_GearRatio(void) __asm__("INIT_GEARRATIO");

/* comm/comm_adapt_reset.c */
unsigned char KWP_io_adaptive_values_adjustment(unsigned char lid)
    __asm__("KWP_IO_ADAPTIVE_VALUES_ADJUSTMENT");

/* isapwm.c */
void Calc_IGC_Dur_Fault(void) __asm__("CALC_IGC_DUR_FAULT");
void Calc_ISA_CatHeat(void) __asm__("CALC_ISA_CATHEAT");
void CanPurge_Set_Close(void) __asm__("CANPURGE_SET_CLOSE");
void Diag_IGC_Dur(void) __asm__("DIAG_IGC_DUR");

/* ivs.c */
void Calc_AirPath_Sp(void) __asm__("CALC_AIRPATH_SP");
void Reset_IVS_Mdl(void) __asm__("RESET_IVS_MDL");

/* knks.c */
void Diag_Knks_Cond(void) __asm__("DIAG_KNKS_COND");

/* leak.c */
void Calc_RBM_Leak_Large(void) __asm__("CALC_RBM_LEAK_LARGE");
void Calc_RBM_Leak_Small(void) __asm__("CALC_RBM_LEAK_SMALL");
void ClrBits_state_rbm_leak_large_474(void) __asm__("CLRBITS_STATE_RBM_LEAK_LARGE_474");
void ClrBits_state_rbm_leak_small_3d6(void) __asm__("CLRBITS_STATE_RBM_LEAK_SMALL_3D6");
void Set_state_rbm_leak_large_46e(void) __asm__("SET_STATE_RBM_LEAK_LARGE_46E");
void Set_state_rbm_leak_small_3d0(void) __asm__("SET_STATE_RBM_LEAK_SMALL_3D0");

/* map.c */
void _near Acq_AMP_Mes(void) __asm__("ACQ_AMP_MES");
void _near Calc_AirCharge_Model(void) __asm__("CALC_AIRCHARGE_MODEL");

/* mecha.c */
void Calc_RBM_CPS_Mecha(void) __asm__("CALC_RBM_CPS_MECHA");
void ClrBits_state_rbm_cps_mecha_352(void) __asm__("CLRBITS_STATE_RBM_CPS_MECHA_352");
void Set_state_rbm_cps_mecha_34c(void) __asm__("SET_STATE_RBM_CPS_MECHA_34C");

/* mpl.c */
void Calc_MPL_IGA_ACT(void) __asm__("CALC_MPL_IGA_ACT");
void Calc_TD_Dwell_Base(void) __asm__("CALC_TD_DWELL_BASE");
void Calc_TD_Dwell_Base_2(void) __asm__("CALC_TD_DWELL_BASE_2");
void Lookup_NR_MPL(void) __asm__("LOOKUP_NR_MPL");

/* noise.c */
void Calc_RBM_DTP_Noise(void) __asm__("CALC_RBM_DTP_NOISE");
void ClrBits_state_rbm_dtp_noise_2c8(void) __asm__("CLRBITS_STATE_RBM_DTP_NOISE_2C8");
void Set_state_rbm_dtp_noise_2c2(void) __asm__("SET_STATE_RBM_DTP_NOISE_2C2");

/* opg.c */
void Calc_ISA_Opening_Start(void) __asm__("CALC_ISA_OPENING_START");
void Set_opg_sp_st_isa_7dc(void) __asm__("SET_OPG_SP_ST_ISA_7DC");

/* osc.c */
void Calc_Drv0_Er_Osc(void) __asm__("CALC_DRV0_ER_OSC");
void Calc_ER_Adapt_State(void) __asm__("CALC_ER_ADAPT_STATE");
void ClrBits_lv_carb_err_0ba(void) __asm__("CLRBITS_LV_CARB_ERR_0BA");

/* pwl.c */
void Calc_ISA_PWL_State(void) __asm__("CALC_ISA_PWL_STATE");

/* red.c */
void Calc_Fac_CH_Red(void) __asm__("CALC_FAC_CH_RED");
void Diag_DTC_VB(void) __asm__("DIAG_DTC_VB");
void Reset_fac_ch_red_fd6(void) __asm__("RESET_FAC_CH_RED_FD6");

/* rng.c */
void Calc_RBM_TCO_Stuck_Rng(void) __asm__("CALC_RBM_TCO_STUCK_RNG");
void ClrBits_state_rbm_tco_stuck_rng_0ec(void) __asm__("CLRBITS_STATE_RBM_TCO_STUCK_RNG_0EC");
void Reset_state_rbm_tco_stuck_rng_0e2(void) __asm__("RESET_STATE_RBM_TCO_STUCK_RNG_0E2");

/* sched.c */
unsigned char Clr_Diag_fd62_RetStatus(void) __asm__("CLR_DIAG_FD62_RETSTATUS");
void FuelPump_Out_6(void) __asm__("FUELPUMP_OUT_6");
void Ign_On_Init(void) __asm__("IGN_ON_INIT");
void Calc_Diag_Vb_Window(void) __asm__("CALC_DIAG_VB_WINDOW");
void Ign_Off_Save(void) __asm__("IGN_OFF_SAVE");

/* session.a66 */
unsigned char call_to_RSW_from_prog_zone(unsigned char mode) __asm__("CALL_TO_RSW_FROM_PROG_ZONE");

/* session_math.c */
unsigned Abs_S16_Simple(int a) __asm__("ABS_S16_SIMPLE");
unsigned long Read_DPP_Reg(unsigned a __attribute__((c166_regparam("R4")))) __asm__("READ_DPP_REG");

/* sf.c */
void DTC_Process_StatusByte(unsigned char *d, const unsigned char *s)
    __asm__("DTC_PROCESS_STATUSBYTE");
unsigned char Get_Diag_Status_Bits(unsigned i) __asm__("GET_DIAG_STATUS_BITS");
_Bool Sort3_Bytes(const unsigned char *a, const unsigned char *b) __asm__("SORT3_BYTES");

/* stnd.c */
void Calc_Ratio_TQI_Bas_Stnd(void) __asm__("CALC_RATIO_TQI_BAS_STND");
void Calc_Ratio_TQI_Max_Stnd(void) __asm__("CALC_RATIO_TQI_MAX_STND");
void NVM_Save_s5d8(void) __asm__("NVM_SAVE_S5D8");
void Set_ratio_tqi_bas_max_stnd_2_750(void) __asm__("SET_RATIO_TQI_BAS_MAX_STND_2_750");
void Set_tqi_av_ems_7dc(void) __asm__("SET_TQI_AV_EMS_7DC");

/* tam.c */
void Calc_tam_min_diagcp(void) __asm__("CALC_TAM_MIN_DIAGCP");
void Calc_TEG_Cor(void) __asm__("CALC_TEG_COR");
void Calc_TI_FL(void) __asm__("CALC_TI_FL");
void NVM_Save_s643(void) __asm__("NVM_SAVE_S643");
void Restore_TAM_NVM(void) __asm__("RESTORE_TAM_NVM");

/* tco.c */
void Calc_FSD_Precond(void) __asm__("CALC_FSD_PRECOND");
void Calc_RBM_TCO_Plaus(void) __asm__("CALC_RBM_TCO_PLAUS");
void ClrBits_state_rbm_tco_plaus_874(void) __asm__("CLRBITS_STATE_RBM_TCO_PLAUS_874");
void Reset_state_rbm_tco_plaus_86a(void) __asm__("RESET_STATE_RBM_TCO_PLAUS_86A");

/* tia.c */
void _near Acq_TCO_Mes(void) __asm__("ACQ_TCO_MES");
void _near Acq_TIA_Mes(void) __asm__("ACQ_TIA_MES");

/* tpspwm.c */
void Calc_TPS_PWM(void) __asm__("CALC_TPS_PWM");
void Calc_TQ_Loss_Trans(void) __asm__("CALC_TQ_LOSS_TRANS");
void Tail_f0c5ec6_f48(void) __asm__("TAIL_F0C5EC6_F48");

/* tqfr.c */
void Calc_TQ_ADD_CP(void) __asm__("CALC_TQ_ADD_CP");
void Calc_TQ_FR_St(void) __asm__("CALC_TQ_FR_ST");
void Calc_TQ_Loss(void) __asm__("CALC_TQ_LOSS");
void Calc_TQ_Loss_Sum(void) __asm__("CALC_TQ_LOSS_SUM");
void Calc_TQFR_St(void) __asm__("CALC_TQFR_ST");
void Calc_TQFR_Add(void) __asm__("CALC_TQFR_ADD");

/* tra.c */
void Calc_TOil_Model(void) __asm__("CALC_TOIL_MODEL");
void Calc_TQ_Req_Tra(void) __asm__("CALC_TQ_REQ_TRA");
void Init_TOil_Model(void) __asm__("INIT_TOIL_MODEL");

/* vin.c */
void Reset_Cam_Edge_Diag(void) __asm__("RESET_CAM_EDGE_DIAG");
void Reset_lv_crk_tooth_err_ece(void) __asm__("RESET_LV_CRK_TOOTH_ERR_ECE");
void Set_Conf_VIN_Diag(unsigned r8 __attribute__((c166_regparam("R8"))))
    __asm__("SET_CONF_VIN_DIAG");

/* vo.c */
void Calc_iga_bas_amp_cor(void) __asm__("CALC_IGA_BAS_AMP_COR");
void Calc_VO_Sp(void) __asm__("CALC_VO_SP");
void Set_iga_bas_amp_cor_73a(void) __asm__("SET_IGA_BAS_AMP_COR_73A");

/* vol.c */
void Calc_Prs_Up_Thr(void) __asm__("CALC_PRS_UP_THR");
void Reset_eff_vol_slop_540(void) __asm__("RESET_EFF_VOL_SLOP_540");

/* wf.c */
void Calc_TI_ADD_WF(void) __asm__("CALC_TI_ADD_WF");
void Calc_WallFilm_Seg(void) __asm__("CALC_WALLFILM_SEG");
void Calc_WallFilm_Seg_2(void) __asm__("CALC_WALLFILM_SEG_2");
void Init_WF_SegCtr(void) __asm__("INIT_WF_SEGCTR");
void Reset_WallFilm_TI(void) __asm__("RESET_WALLFILM_TI");

#endif
