/*
 * The functions of asw/comm/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_COMM_COMM_H
#define ASW_COMM_COMM_H

/* comm_build.c */
unsigned char CCP_DAQ_BuildDTO(const unsigned char *odt, unsigned k, unsigned n)
    __asm__("CCP_DAQ_BUILDDTO");
void Can2_Init_Tx_Records(void) __asm__("CAN2_INIT_TX_RECORDS");
void CCP_Send_CRM(void) __asm__("CCP_SEND_CRM");
void Call_Can2_Init_Tx_Records(void) __asm__("CALL_CAN2_INIT_TX_RECORDS");

/* comm_can1.c */
void Calc_TI_AS(void) __asm__("CALC_TI_AS");
void CAN1_Init(void) __asm__("CAN1_INIT");

/* comm_can2_il.c */
void Can2_Status_Dispatch(unsigned char *m) __asm__("CAN2_STATUS_DISPATCH");
unsigned char Can2_IL_Service(unsigned char *m) __asm__("CAN2_IL_SERVICE");

/* comm_can2_drv.c */
void Can2_Drv_Init(void) __asm__("CAN2_DRV_INIT");
void Can2_IL_Init(void) __asm__("CAN2_IL_INIT");
/* its result is RL6, which it sets on some paths only: r6 otherwise */
unsigned char Can2_Drv_Service(unsigned char *cmd,
                                    unsigned r6 __attribute__((c166_regparam("R6"))))
    __asm__("CAN2_DRV_SERVICE");

/* comm_can2_nm.c */
void Can2_NM_Event(unsigned char *m) __asm__("CAN2_NM_EVENT");
void Can2_Mode_Check(unsigned char *m) __asm__("CAN2_MODE_CHECK");
void Can2_NM_Init(void) __asm__("CAN2_NM_INIT");
void Can2_App_Event(unsigned char *m) __asm__("CAN2_APP_EVENT");
void Can2_Set_Comm_Mode(unsigned char cmd) __asm__("CAN2_SET_COMM_MODE");
void Mem_Copy(unsigned char *dst,
                                             const unsigned char *src,
                                             unsigned n)
    __asm__("MEM_COPY");

/* comm_can2_nm_2.c */
void Can2_NM_BusOff(void) __asm__("CAN2_NM_BUSOFF");
void Can2_NM_Stop(void) __asm__("CAN2_NM_STOP");
void Can2_NM_BusOff_End(void) __asm__("CAN2_NM_BUSOFF_END");
void Can2_NM_Count(unsigned char *p) __asm__("CAN2_NM_COUNT");
void Can2_NM_Reset_Nodes(void) __asm__("CAN2_NM_RESET_NODES");

/* comm_ccp_5.a66 */
void CCP_Copy_Ref_Page(void) __asm__("CCP_COPY_REF_PAGE");
void CCP_Resume_On_Start(void) __asm__("CCP_RESUME_ON_START");

/* comm_cmd01.c */
void CCP_Start(void) __asm__("CCP_START");

/* comm_daq.c */
void Advance_Buffer_Ptr(unsigned char *p, unsigned n, unsigned odt) __asm__("ADVANCE_BUFFER_PTR");
unsigned Flash_Compare_Block(unsigned char *dst, const unsigned *blk)
    __asm__("FLASH_COMPARE_BLOCK");

/* comm_lsh.c */
void Calc_LSH_Down_OBD2_Temp(void) __asm__("CALC_LSH_DOWN_OBD2_TEMP");
void Calc_RBM_LSH_Down_OBD2(void) __asm__("CALC_RBM_LSH_DOWN_OBD2");
void ClrBits_state_rbm_lsh_down_obd2(void) __asm__("CLRBITS_STATE_RBM_LSH_DOWN_OBD2");
unsigned char _near Diag_Cat_Eff_Ena(void) __asm__("DIAG_CAT_EFF_ENA");
void Reset_state_rbm_lsh_down_obd2(void) __asm__("RESET_STATE_RBM_LSH_DOWN_OBD2");
void Reset_temp_dif_lsh_down_obd2(void) __asm__("RESET_TEMP_DIF_LSH_DOWN_OBD2");

/* comm_lsh_2.c */
void Calc_LSH_Up_OBD2_Temp(unsigned r9 __attribute__((c166_regparam("R9"))))
    __asm__("CALC_LSH_UP_OBD2_TEMP");
void Calc_RBM_LSH_Up_OBD2(void) __asm__("CALC_RBM_LSH_UP_OBD2");
void ClrBits_state_rbm_lsh_up_obd2(void) __asm__("CLRBITS_STATE_RBM_LSH_UP_OBD2");
void Reset_state_rbm_lsh_up_obd2(void) __asm__("RESET_STATE_RBM_LSH_UP_OBD2");
void Reset_temp_dif_lsh_up_obd2(void) __asm__("RESET_TEMP_DIF_LSH_UP_OBD2");

/* comm_m01.c */
unsigned char KWP_OBD_Svc01_ReadPID(unsigned char *req) __asm__("KWP_OBD_SVC01_READPID");

/* comm_m01_2.c */
unsigned char KWP_App_Read_DataBlock_By_RecordId(unsigned char *req)
    __asm__("KWP_APP_READ_DATABLOCK_BY_RECORDID");

/* comm_nvm.a66 */
void NVM_Open(unsigned pof, unsigned pag) __asm__("NVM_OPEN");

/* comm_obd.c */
void Calc_TAst_OBD(void) __asm__("CALC_TAST_OBD");
void Inc_Ctr_Wup_DTC_Clr(void) __asm__("INC_CTR_WUP_DTC_CLR");
void NVM_Save_s1c2(void) __asm__("NVM_SAVE_S1C2");
void OBD_Build_DTC_List(void) __asm__("OBD_BUILD_DTC_LIST");
void Reset_OBD_Stat(void) __asm__("RESET_OBD_STAT");
void Restore_OBD_Stat(void) __asm__("RESTORE_OBD_STAT");
void Reset_T_Ast_OBD(void) __asm__("RESET_T_AST_OBD");
void Set_Conf_KWP_IO_VIN(void) __asm__("SET_CONF_KWP_IO_VIN");
void Calc_Dist_DTC_Clr(void) __asm__("CALC_DIST_DTC_CLR");
void Set_lv_pl(void) __asm__("SET_LV_PL");

/* comm_obd2.c */
void Calc_LS_Up_OBD2_CycNr(void) __asm__("CALC_LS_UP_OBD2_CYCNR");
void LS_Up_OBD2_Freq_Gated(void) __asm__("LS_UP_OBD2_FREQ_GATED");

/* comm_can2_obj.c */
void Can2_Drv_Stop(unsigned char *rec)
    __asm__("CAN2_DRV_STOP");
void Can2_Drv_Start(void) __asm__("CAN2_DRV_START");
void Can2_Drv_Setup_Objects(void) __asm__("CAN2_DRV_SETUP_OBJECTS");

/* comm_readiness.c */
void Clear_Fault_Slot(unsigned id) __asm__("CLEAR_FAULT_SLOT");
unsigned char Get_DTC_StatusBits(unsigned id) __asm__("GET_DTC_STATUSBITS");
void Clear_Rdy_Entry(unsigned char *e) __asm__("CLEAR_RDY_ENTRY");
void OBD_Readiness_Grp2(unsigned id) __asm__("OBD_READINESS_GRP2");
void OBD_Readiness_Grp3(void) __asm__("OBD_READINESS_GRP3");
void Reset_OBD_Readiness_Group(void) __asm__("RESET_OBD_READINESS_GROUP");

/* comm_record.c */
void Delay_Loop(unsigned char *buf, unsigned n, unsigned from) __asm__("DELAY_LOOP");
unsigned Get_DTC_Record_1(unsigned i, unsigned r13) __asm__("GET_DTC_RECORD_1");
unsigned Get_DTC_Record_2(unsigned i, unsigned r13) __asm__("GET_DTC_RECORD_2");
unsigned Read_FreezeFrame_2(unsigned i) __asm__("READ_FREEZEFRAME_2");

/* comm_records.c */
unsigned char KWP_ClearLearnedValues(void) __asm__("KWP_CLEARLEARNEDVALUES");
unsigned char KWP_ReadRecord_Fmt2(unsigned char *req, unsigned r13) __asm__("KWP_READRECORD_FMT2");
unsigned char KWP_ReadRecord_Single(unsigned char *p, unsigned mode)
    __asm__("KWP_READRECORD_SINGLE");

/* comm_ret.c */
unsigned long CCP_Seed(void) __asm__("CCP_SEED");
void Diag_CAN_BusOff(void) __asm__("DIAG_CAN_BUSOFF");
void Diag_Lam_Lim_d1cc(void) __asm__("DIAG_LAM_LIM_D1CC");
unsigned CCP_Key_Ok_Cal(void) __asm__("CCP_KEY_OK_CAL");
void Reset_Rly_Main_Diag(void) __asm__("RESET_RLY_MAIN_DIAG");
unsigned CCP_Key_Ok_Daq(void) __asm__("CCP_KEY_OK_DAQ");
unsigned CCP_Key_Ok_Pgm(void) __asm__("CCP_KEY_OK_PGM");
unsigned CCP_Cal_Page_Ok(void) __asm__("CCP_CAL_PAGE_OK");
void Set_ADDRSEL2(void) __asm__("SET_ADDRSEL2");

/* comm_s63a.c */
void NVM_Restore_s63a(void) __asm__("NVM_RESTORE_S63A");
void NVM_Save_s63a(void) __asm__("NVM_SAVE_S63A");
unsigned long RetC_90000_160(void) __asm__("RETC_90000_160");

/* comm_scale.c */
unsigned char KWP_OBD_Svc09_VehicleInfo(unsigned char *req) __asm__("KWP_OBD_SVC09_VEHICLEINFO");
unsigned char OBD_Scale_FuelSys(unsigned carrier, unsigned state) __asm__("OBD_SCALE_FUELSYS");
unsigned OBD_Scale_FuelTrim(unsigned trim) __asm__("OBD_SCALE_FUELTRIM");
void OBD_Scale_RPM(unsigned char *p, unsigned n) __asm__("OBD_SCALE_RPM");
unsigned OBD_Scale_Temp(unsigned t) __asm__("OBD_SCALE_TEMP");
unsigned MAF_Load_U8(unsigned a) __asm__("MAF_LOAD_U8");

/* comm_can2_tx.c */
unsigned char Can2_Drv_Transmit(unsigned char *cmd) __asm__("CAN2_DRV_TRANSMIT");
unsigned char Can2_Drv_Transmit_Queued(unsigned char *cmd) __asm__("CAN2_DRV_TRANSMIT_QUEUED");

/* comm_sid18.c */
unsigned char KWP_GetDTCRecordByStatus(unsigned char *out,
                                       unsigned filter,
                                       unsigned idx,
                                       unsigned r6 __attribute__((c166_regparam("R6"))),
                                       unsigned r7 __attribute__((c166_regparam("R7"))))
    __asm__("KWP_GETDTCRECORDBYSTATUS");

/* comm_status.c */
unsigned char DTC_Status_Proc_4(const unsigned char *rec) __asm__("DTC_STATUS_PROC_4");

/* comm_io_ctl.c */
unsigned char KWP_IO_Inj_Inhibit(unsigned id, const unsigned char *d)
    __asm__("KWP_IO_INJ_INHIBIT");
unsigned char KWP_IO_Output_Test(unsigned id, const unsigned char *d)
    __asm__("KWP_IO_OUTPUT_TEST");
unsigned char KWP_IO_Reset_Config(unsigned id, const unsigned char *d)
    __asm__("KWP_IO_RESET_CONFIG");

/* comm_ccp_region.c */
unsigned Calc_CRC16_Flash(unsigned long addr, unsigned len) __asm__("CALC_CRC16_FLASH");
unsigned CCP_Find_Region(unsigned long addr, unsigned len, unsigned sel) __asm__("CCP_FIND_REGION");

#endif
