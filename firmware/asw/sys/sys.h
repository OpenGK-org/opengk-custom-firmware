/*
 * The functions of asw/sys/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_SYS_SYS_H
#define ASW_SYS_SYS_H

/* sys_adcic.c */
void Reset_ADCIC(void) __asm__("RESET_ADCIC");
void Init_ADC(void) __asm__("INIT_ADC");

/* sys_capture.c */
void EngCrank_ArmTimingCapture(void) __asm__("ENGCRANK_ARMTIMINGCAPTURE");
void EngCrank_StopTimingCapture(void) __asm__("ENGCRANK_STOPTIMINGCAPTURE");

/* sys_combustion.c */
void Diag_IV_Combustion(void) __asm__("DIAG_IV_COMBUSTION");
void Output_CC12_P2_12_Disable(void) __asm__("OUTPUT_CC12_P2_12_DISABLE");
void Calc_Eng_Pwr_State(void) __asm__("CALC_ENG_PWR_STATE");
void Reset_CC28IC_e22(void) __asm__("RESET_CC28IC_E22");

/* sys_conf.c */
void Calc_Conf_CP(void) __asm__("CALC_CONF_CP");
void Calc_Conf_Lam(void) __asm__("CALC_CONF_LAM");

/* sys_er.c */
void Calc_Conf_Mis(void) __asm__("CALC_CONF_MIS");
_Bool Calc_ER_Adapt_Precond(void) __asm__("CALC_ER_ADAPT_PRECOND");
_Bool Check_ER_Adapt_State(void) __asm__("CHECK_ER_ADAPT_STATE");

/* sys_ign.c */
void Ctl_Ign_Output_CC6(unsigned r12, unsigned t) __asm__("CTL_IGN_OUTPUT_CC6");
void EngIgn_ArmOutputs(void) __asm__("ENGIGN_ARMOUTPUTS");
void EngIgn_DisableOutputs(void) __asm__("ENGIGN_DISABLEOUTPUTS");
void Set_Ign_Output_CC6(unsigned r12) __asm__("SET_IGN_OUTPUT_CC6");

/* sys_index.c */
unsigned CCP_Find_DAQ_List(unsigned id) __asm__("CCP_FIND_DAQ_LIST");
void Write_Far_U32(unsigned sof, unsigned seg, unsigned lo, unsigned hi) __asm__("WRITE_FAR_U32");
unsigned Resolve_Paged_Addr(unsigned sof, unsigned seg) __asm__("RESOLVE_PAGED_ADDR");

/* sys_inhibit.c */
void Calc_Cat_Diag_Inhibit(void) __asm__("CALC_CAT_DIAG_INHIBIT");
void Calc_Cat_Diag_Inhibit_2(void) __asm__("CALC_CAT_DIAG_INHIBIT_2");
void NVM_Restore_s5dc(void) __asm__("NVM_RESTORE_S5DC");
void Set_Cat_Diag_Inh(void) __asm__("SET_CAT_DIAG_INH");

/* sys_isa.c */
void Calc_ISA_Opening_Sp(void) __asm__("CALC_ISA_OPENING_SP");
void Reset_ISA(void) __asm__("RESET_ISA");
void UpdBits_lv_iga_tra_knk(void) __asm__("UPDBITS_LV_IGA_TRA_KNK");

/* sys_mtv.c */
void Calc_MTV_Ctr(void) __asm__("CALC_MTV_CTR");
void Set_Conf_MTV(void) __asm__("SET_CONF_MTV");
void Set_lv_inh_fsd_cp(void) __asm__("SET_LV_INH_FSD_CP");

/* sys_output.c */
void Diag_Output_Stage(void) __asm__("DIAG_OUTPUT_STAGE");
void Init_CC5_Output(void) __asm__("INIT_CC5_OUTPUT");
void Output_CC5_P2_5_Enable(void) __asm__("OUTPUT_CC5_P2_5_ENABLE");
void Reset_CC13IC(void) __asm__("RESET_CC13IC");
void Reset_CC29IC(void) __asm__("RESET_CC29IC");
void Reset_CC30IC(void) __asm__("RESET_CC30IC");
void Reset_ODP2(unsigned char r) __asm__("RESET_ODP2");
void Reset_ODP7(unsigned char r) __asm__("RESET_ODP7");
void Set_Output_CC29(unsigned char r) __asm__("SET_OUTPUT_CC29");

/* sys_outputs.c */
void EngInj_ArmOutputs(void) __asm__("ENGINJ_ARMOUTPUTS");
void EngInj_DisableOutputs(void) __asm__("ENGINJ_DISABLEOUTPUTS");

/* sys_programmed.a66 */
void Write_VIN_Block(void) __asm__("WRITE_VIN_BLOCK");

/* sys_session_chk.c */
unsigned char Is_Eng_Busy(void) __asm__("IS_ENG_BUSY");

/* sys_smartra.c */
void SMARTRA_clear_comms_timeout_flags(void) __asm__("SMARTRA_CLEAR_COMMS_TIMEOUT_FLAGS");
void SMARTRA_flush_RX_buffers(void) __asm__("SMARTRA_FLUSH_RX_BUFFERS");
void SMARTRA_tx_begin(void) __asm__("SMARTRA_TX_BEGIN");

/* sys_spin_2.c */
void Init_ECU_Ports(void) __asm__("INIT_ECU_PORTS");
void Init_Msk_Cyl_Tipr(void) __asm__("INIT_MSK_CYL_TIPR");
void Debounce_Port_Inputs(void) __asm__("DEBOUNCE_PORT_INPUTS");
void Stop_SSC_Outputs(void) __asm__("STOP_SSC_OUTPUTS");

/* sys_stack.a66 */
/* a far jump to target (R4:R5), whose arguments are a, b, c and d (R12-R15) */
void Push_To_System_Stack(unsigned a, unsigned b, unsigned c, unsigned d,
                          unsigned long target __attribute__((c166_regparam("R4"))))
    __asm__("PUSH_TO_SYSTEM_STACK");

/* sys_sub32.a66 */
unsigned char Interp_Scale_Buffer(unsigned long addr, const unsigned char *src, unsigned n)
    __asm__("INTERP_SCALE_BUFFER");

/* sys_vin.c */
void Check_VIN_Programmed(void) __asm__("CHECK_VIN_PROGRAMMED");
_Bool KWP_SID3B_WriteBlock90(const unsigned char *src) __asm__("KWP_SID3B_WRITEBLOCK90");

/* sys_main.a66 */
void Read_T1_Extended(void *t) __asm__("READ_T1_EXTENDED");
void CC26_Start(void) __asm__("CC26_START");
void CC26_Stop(void) __asm__("CC26_STOP");

#endif
