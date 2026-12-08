/*
 * The bootloader's small entries: single settings, and the dispatch and
 * wrapper stubs (most reached through page 0's tables) that call one
 * function with fixed arguments or pass theirs on.
 *
 * The callees read registers beyond the ones set here on entry (R13-R15,
 * R6/R7: their own callers' leftovers, which tools/callers.py traces to
 * indirect calls further on), and the assembly stubs left those untouched.
 * So do these: each only loads what it passes, and the difftest checks that
 * R13-R15 arrive at the callee unchanged (watch) where the stub doesn't set
 * them. The wrappers return the callee's R4:R5.
 *
 * All far (BL_CAN_Init_Mailboxes too: CALLS, RETS; it calls the near loaders).
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"

void BL_Set_fd00_bit10(void) __asm__("BL_SET_FD00_BIT10");
void BL_Set_e661_17(void) __asm__("BL_SET_E661_17");
void KWP_Set_TimingCounter_22(void) __asm__("KWP_SET_TIMINGCOUNTER_22");
void BL_Flash_ClearDriverReady(void) __asm__("BL_FLASH_CLEARDRIVERREADY");
void KWP_BL_SID_3E_TesterPresent_progB(void) __asm__("KWP_BL_SID_3E_TESTERPRESENT_PROGB");
void KWP_Disp_EnterStd_Ch1(void) __asm__("KWP_DISP_ENTERSTD_CH1");
void KWP_Disp_ResetRx_Ch0(void) __asm__("KWP_DISP_RESETRX_CH0");
void KWP_Disp_ResetRx_Ch1(void) __asm__("KWP_DISP_RESETRX_CH1");
void KWP_Disp_ResetRx_Ch2(void) __asm__("KWP_DISP_RESETRX_CH2");
void KWP_Disp_RespFlush_Ch0(void) __asm__("KWP_DISP_RESPFLUSH_CH0");
void KWP_Disp_EnterProg_Ch1(void) __asm__("KWP_DISP_ENTERPROG_CH1");
void BL_CAN_Init_Mailboxes(void) __asm__("BL_CAN_INIT_MAILBOXES");
void KWP_CheckSessionTimeout(void) __asm__("KWP_CHECKSESSIONTIMEOUT");
unsigned long q_BL_Kline_GetChannelStatus(unsigned a) __asm__("Q_BL_KLINE_GETCHANNELSTATUS");
unsigned long q_BL_Kline_BaudSelect_w(unsigned a, unsigned b) __asm__("Q_BL_KLINE_BAUDSELECT_W");
unsigned long BL_Kline_SetBaudrate_Wrapper(unsigned a, unsigned b, unsigned c)
    __asm__("BL_KLINE_SETBAUDRATE_WRAPPER");
unsigned long BL_Sub_8C778(unsigned a, unsigned b, unsigned c) __asm__("BL_SUB_8C778");

/* in bootloader.a66 */
void KWP_Enter_StandardSession(unsigned ch) __asm__("KWP_ENTER_STANDARDSESSION");
void KWP_Comm_ResetRxChannels(unsigned ch) __asm__("KWP_COMM_RESETRXCHANNELS");
void KWP_Response_Flush(unsigned ch, unsigned b) __asm__("KWP_RESPONSE_FLUSH");
void KWP_Enter_ProgrammingSession(unsigned ch) __asm__("KWP_ENTER_PROGRAMMINGSESSION");
void KWP_Init_ProgrammingSession(void) __asm__("KWP_INIT_PROGRAMMINGSESSION");
unsigned long BL_Kline_GetChannelStatus(unsigned a) __asm__("BL_KLINE_GETCHANNELSTATUS");
unsigned long q_BL_Kline_BaudSelect(unsigned a, unsigned b) __asm__("Q_BL_KLINE_BAUDSELECT");
unsigned long BL_Kline_SetBaudrate(unsigned a, unsigned b, unsigned c) __asm__("BL_KLINE_SETBAUDRATE");
unsigned long BL_Kline_GetAchievableBaudrate(unsigned a, unsigned b, unsigned c)
    __asm__("BL_KLINE_GETACHIEVABLEBAUDRATE");
/* in boot_can.c */
void _near BL_CAN2_LoadMailboxCfg_EF00(void) __asm__("BL_CAN2_LOADMAILBOXCFG_EF00");
void _near BL_CAN2_LoadMailboxCfg_EE00(void) __asm__("BL_CAN2_LOADMAILBOXCFG_EE00");

#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))

void BL_Set_fd00_bit10(void)
{
    _putbit(1, kwp_comms_flags, 10);
}

/* 11H: service not supported */
void BL_Set_e661_17(void)
{
    B(kwp_nrc__addr) = 0x11;
}

void KWP_Set_TimingCounter_22(void)
{
    W(kwp_timing_counter__addr) = 0x16;
}

void BL_Flash_ClearDriverReady(void)
{
    B(0xE784U) = 0;                     /* bl_flash_driver_ready */
}

void KWP_BL_SID_3E_TesterPresent_progB(void)
{
    B(kwp_nrc__addr) = 0;
}

void KWP_Disp_EnterStd_Ch1(void)
{
    KWP_Enter_StandardSession(1);
}

void KWP_Disp_ResetRx_Ch0(void)
{
    KWP_Comm_ResetRxChannels(0);
}

void KWP_Disp_ResetRx_Ch1(void)
{
    KWP_Comm_ResetRxChannels(1);
}

void KWP_Disp_ResetRx_Ch2(void)
{
    KWP_Comm_ResetRxChannels(2);
}

void KWP_Disp_RespFlush_Ch0(void)
{
    KWP_Response_Flush(0, 0);
}

void KWP_Disp_EnterProg_Ch1(void)
{
    B(0xE78FU) = 0;                     /* kwp_commobj_handle_tx */
    _putbit(0, kwp_prog_flags, 7);
    KWP_Enter_ProgrammingSession(1);
}

void BL_CAN_Init_Mailboxes(void)
{
    BL_CAN2_LoadMailboxCfg_EF00();
    BL_CAN2_LoadMailboxCfg_EE00();
    DP4 |= 0x40;
}

/* the session's P3 time out (kwp_comms_flags bit 8: it counts) */
void KWP_CheckSessionTimeout(void)
{
    if (_getbit(kwp_comms_flags, 8) && W(kwp_timing_counter__addr) >= W(0xE54CU))
        KWP_Init_ProgrammingSession();
}

unsigned long q_BL_Kline_GetChannelStatus(unsigned a)
{
    return BL_Kline_GetChannelStatus(a);
}

unsigned long q_BL_Kline_BaudSelect_w(unsigned a, unsigned b)
{
    return q_BL_Kline_BaudSelect(a, b);
}

unsigned long BL_Kline_SetBaudrate_Wrapper(unsigned a, unsigned b, unsigned c)
{
    return BL_Kline_SetBaudrate(a, b, c);
}

unsigned long BL_Sub_8C778(unsigned a, unsigned b, unsigned c)
{
    return BL_Kline_GetAchievableBaudrate(a, b, c);
}
