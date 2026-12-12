/*
 * The functions of bsw/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef BSW_BOOT_H
#define BSW_BOOT_H

/* boot_appcheck.c */
unsigned char _near BL_check_app_signature_09fff0(void) __asm__("BL_CHECK_APP_SIGNATURE_09FFF0");
unsigned char _near BL_load_verify_redundant_blocks(unsigned mask1, unsigned mask2)
    __asm__("BL_LOAD_VERIFY_REDUNDANT_BLOCKS");
unsigned char _near Compare_start_of_PRG_zone_to_hardcoded_values_rets_bool_rl4(void)
    __asm__("COMPARE_START_OF_PRG_ZONE_TO_HARDCODED_VALUES_RETS_BOOL_RL4");

/* boot_can.c */
void _near BL_CAN2_Init_CommObjects_0xEE00(void) __asm__("BL_CAN2_INIT_COMMOBJECTS_0XEE00");
void _near BL_CAN2_LoadMailboxCfg_EE00(void) __asm__("BL_CAN2_LOADMAILBOXCFG_EE00");
void _near BL_CAN2_LoadMailboxCfg_EF00(void) __asm__("BL_CAN2_LOADMAILBOXCFG_EF00");
void _near BL_CAN2_ReloadMailboxCfg_EF00(void) __asm__("BL_CAN2_RELOADMAILBOXCFG_EF00");
void CommObj_ClearPendingFlagByHandle(unsigned h) __asm__("COMMOBJ_CLEARPENDINGFLAGBYHANDLE");
void CommObj_ReadMailboxStatus(unsigned h, unsigned char *out) __asm__("COMMOBJ_READMAILBOXSTATUS");

/* boot_can2_obj.c */
void BL_CAN2_Poll_Status(void) __asm__("BL_CAN2_POLL_STATUS");
void BL_CAN2_Rx_ReadMsgObj(void) __asm__("BL_CAN2_RX_READMSGOBJ");
void BL_CAN2_Tx_SetupMsgObj(void) __asm__("BL_CAN2_TX_SETUPMSGOBJ");

/* boot_can_dispatch.c */
void BL_CAN2_Poll_Dispatch(unsigned co, unsigned char *out) __asm__("BL_CAN2_POLL_DISPATCH");
void BL_CAN2_Rx_Dispatch(unsigned co, unsigned id, unsigned *data, unsigned char *dlc)
    __asm__("BL_CAN2_RX_DISPATCH");
void BL_CAN2_Tx_Dispatch(unsigned co, unsigned len, unsigned id) __asm__("BL_CAN2_TX_DISPATCH");
void BL_Kline_Comm_Rearm(void) __asm__("BL_KLINE_COMM_REARM");
void BL_Kline_SetRxErrIrqEnables(unsigned ch, unsigned on) __asm__("BL_KLINE_SETRXERRIRQENABLES");

/* boot_commobj.c */
unsigned char CommObj_SetPendingByHandle(unsigned h) __asm__("COMMOBJ_SETPENDINGBYHANDLE");
unsigned char CommObj_Tp_Send(unsigned h, unsigned len, unsigned data) __asm__("COMMOBJ_TP_SEND");
unsigned char CommObj_Tp_SetTxData(unsigned h, unsigned ptr, unsigned len)
    __asm__("COMMOBJ_TP_SETTXDATA");
unsigned char CommObj_Tp_SubmitSegment(unsigned h, unsigned buf, unsigned lenp, unsigned limit)
    __asm__("COMMOBJ_TP_SUBMITSEGMENT");

/* boot_crc.c */
void calculate_crc16_checksum(const unsigned char _huge *p, unsigned *crc)
    __asm__("CALCULATE_CRC16_CHECKSUM");

/* boot_flash.c */
unsigned char _near BL_Download_Setup(void) __asm__("BL_DOWNLOAD_SETUP");
unsigned char _near BL_Flash_ClassifyOpAddrRange(void) __asm__("BL_FLASH_CLASSIFYOPADDRRANGE");
unsigned char BL_Flash_Guard_Bank10_Post_RetOk(void) __asm__("BL_FLASH_GUARD_BANK10_POST_RETOK");
unsigned char BL_Flash_Guard_Bank10_Pre_RetOk(void) __asm__("BL_FLASH_GUARD_BANK10_PRE_RETOK");
unsigned char BL_Flash_Guard_Bank9_Post_RetOk(void) __asm__("BL_FLASH_GUARD_BANK9_POST_RETOK");
unsigned char BL_Flash_Guard_Bank9_Pre_RetOk(void) __asm__("BL_FLASH_GUARD_BANK9_PRE_RETOK");
unsigned char _near BL_Flash_Erase_Table(unsigned off, unsigned page, unsigned n)
    __asm__("BL_FLASH_ERASE_TABLE");
void BL_Flash_Write_At(unsigned src, unsigned lo, unsigned hi, unsigned len)
    __asm__("BL_FLASH_WRITE_AT");

/* boot_icall.a66 */
/* page 0's 32/32 unsigned division (2014H), through this far label: C's own
   would be the runtime's ___udivsi3, which isn't linked */
unsigned long q_rt_udiv32(unsigned long n __attribute__((c166_regparam("R4"))),
                          unsigned long d __attribute__((c166_regparam("R10"))))
    __asm__("BL_UDIV32");

/* boot_kline_drv.c */
unsigned BL_Kline_CalcBaudrateReload(unsigned long baud) __asm__("BL_KLINE_CALCBAUDRATERELOAD");
unsigned long BL_Kline_GetAchievableBaudrate(unsigned ch, unsigned lo, unsigned hi)
    __asm__("BL_KLINE_GETACHIEVABLEBAUDRATE");
unsigned long BL_Kline_GetChannelStatus(unsigned ch) __asm__("BL_KLINE_GETCHANNELSTATUS");
void BL_Kline_InitBaud_Default(void) __asm__("BL_KLINE_INITBAUD_DEFAULT");
void BL_Kline_SendByte_Blocking(unsigned b) __asm__("BL_KLINE_SENDBYTE_BLOCKING");
void BL_Stub_Empty_08c7f4(void) __asm__("BL_STUB_EMPTY_08C7F4");
unsigned long q_BL_Kline_BaudSelect(unsigned off, unsigned page) __asm__("Q_BL_KLINE_BAUDSELECT");
void q_BL_Kline_RxByte_ToBuf(unsigned ch, unsigned *buf) __asm__("Q_BL_KLINE_RXBYTE_TOBUF");

/* boot_kline_io.c */
void BL_Kline_RxByte_ToBuf(unsigned ch, unsigned *buf) __asm__("BL_KLINE_RXBYTE_TOBUF");
void BL_Kline_SetErrIrqEnable(unsigned ch, unsigned on) __asm__("BL_KLINE_SETERRIRQENABLE");
void BL_Kline_SetRxIrqEnable(unsigned ch, unsigned on) __asm__("BL_KLINE_SETRXIRQENABLE");
void BL_Kline_TxByte_FromBuf(unsigned ch, const unsigned *buf) __asm__("BL_KLINE_TXBYTE_FROMBUF");

/* boot_kline_sm.c */
void BL_Kline_KwpProtocol_SM(void) __asm__("BL_KLINE_KWPPROTOCOL_SM");

/* boot_kwp_dl.c */
void BL_Routine_ProgramLevelFlag(unsigned lo, unsigned seg) __asm__("BL_ROUTINE_PROGRAMLEVELFLAG");

/* boot_kwp_entry.c */
void KWP_Comm_ResetRxChannels(unsigned ch) __asm__("KWP_COMM_RESETRXCHANNELS");
void KWP_Enter_ProgrammingSession(unsigned h) __asm__("KWP_ENTER_PROGRAMMINGSESSION");
void KWP_Enter_StandardSession(unsigned ch) __asm__("KWP_ENTER_STANDARDSESSION");
void KWP_Response_Flush(unsigned close, unsigned r13) __asm__("KWP_RESPONSE_FLUSH");

/* boot_kwp_glue.c */
void KWP_Init_ProgrammingSession(void) __asm__("KWP_INIT_PROGRAMMINGSESSION");
void KWP_ServiceTable_Dispatch(unsigned off, unsigned page, unsigned a0, unsigned a1)
    __asm__("KWP_SERVICETABLE_DISPATCH");

/* boot_kwp_progb.c */
unsigned char BL_Routine_VerifyAndRunMTOS(void) __asm__("BL_ROUTINE_VERIFYANDRUNMTOS");

/* boot_kwp_resp.c */
void BL_KWP_Build_NegResponse(void) __asm__("BL_KWP_BUILD_NEGRESPONSE");
void KWP_Build_PosResponse(void) __asm__("KWP_BUILD_POSRESPONSE");
void KWP_RxBuf_Reset_ClrFd02(void) __asm__("KWP_RXBUF_RESET_CLRFD02");
void KWP_RxBuf_Reset_ClrFd04(void) __asm__("KWP_RXBUF_RESET_CLRFD04");

/* boot_kwp_session.c */
void BL_Kline_SetBaudrate(unsigned ch, unsigned lo, unsigned hi) __asm__("BL_KLINE_SETBAUDRATE");
void KWP_Rx_Buffers_Reset(void) __asm__("KWP_RX_BUFFERS_RESET");

/* boot_secacc.c */
void KWP_SecAccess_GrantFromFlashFlags(void) __asm__("KWP_SECACCESS_GRANTFROMFLASHFLAGS");
void KWP_SecAccess_SetPenaltyDelay(unsigned why) __asm__("KWP_SECACCESS_SETPENALTYDELAY");

/* boot_session.c */
unsigned char BL_CheckRoutinePreconditions(unsigned idx, unsigned p2, unsigned p3)
    __asm__("BL_CHECKROUTINEPRECONDITIONS");
void BL_EnterProgrammingSession(void) __asm__("BL_ENTERPROGRAMMINGSESSION");
void _near BL_RamMirror_Copy8(unsigned char *dst, const unsigned char *src)
    __asm__("BL_RAMMIRROR_COPY8");
unsigned char _near BL_Transfer_Finalize(void) __asm__("BL_TRANSFER_FINALIZE");

/* boot_stubs.c */
void BL_Flash_ClearDriverReady(void) __asm__("BL_FLASH_CLEARDRIVERREADY");
void BL_Kline_SetBaudrate_Wrapper(unsigned a, unsigned b, unsigned c)
    __asm__("BL_KLINE_SETBAUDRATE_WRAPPER");
unsigned long BL_Kline_GetAchievableBaudrate_Wrapper(unsigned a, unsigned b, unsigned c) __asm__("BL_KLINE_GETACHIEVABLEBAUDRATE_WRAPPER");
void KWP_Set_TimingCounter_22(void) __asm__("KWP_SET_TIMINGCOUNTER_22");
unsigned long q_BL_Kline_GetChannelStatus(unsigned a) __asm__("Q_BL_KLINE_GETCHANNELSTATUS");

/* bootloader.a66 */
void BL_Kline_ProtoState6(unsigned t, unsigned b) __asm__("BL_KLINE_PROTOSTATE6");

#endif
