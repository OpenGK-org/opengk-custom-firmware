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
 * them. The wrappers return the callee's R4:R5 (BL_Kline_SetBaudrate_Wrapper
 * none: its callee is void and no caller reads R4:R5 after it).
 *
 * All far (BL_CAN_Init_Mailboxes too: CALLS, RETS; it calls the near loaders).
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"
#include "kwp_ids.h"
#include "bsw/boot.h"

void BL_Set_fd00_bit10(void) __asm__("BL_SET_FD00_BIT10");
void BL_Set_e661_17(void) __asm__("BL_SET_E661_17");
void KWP_BL_SID_3E_TesterPresent_progB(void) __asm__("KWP_BL_SID_3E_TESTERPRESENT_PROGB");
void KWP_Disp_Rx_FirstFrame_Ch1(void) __asm__("KWP_DISP_RX_FIRSTFRAME_CH1");
void KWP_Disp_ResetRx_Ch0(void) __asm__("KWP_DISP_RESETRX_CH0");
void KWP_Disp_ResetRx_Ch1(void) __asm__("KWP_DISP_RESETRX_CH1");
void KWP_Disp_ResetRx_Ch2(void) __asm__("KWP_DISP_RESETRX_CH2");
void KWP_Disp_RespFlush_Ch0(void) __asm__("KWP_DISP_RESPFLUSH_CH0");
void KWP_Disp_Rx_Phys_Done_Ch1(void) __asm__("KWP_DISP_RX_PHYS_DONE_CH1");
void BL_CAN_Init_Mailboxes(void) __asm__("BL_CAN_INIT_MAILBOXES");
void KWP_CheckSessionTimeout(void) __asm__("KWP_CHECKSESSIONTIMEOUT");
unsigned long q_BL_Kline_BaudSelect_w(unsigned a, unsigned b) __asm__("Q_BL_KLINE_BAUDSELECT_W");

#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))

void BL_Set_fd00_bit10(void)
{
    _putbit(1, kwp_comms_flags, 10);
}

/* 11H: service not supported */
void BL_Set_e661_17(void)
{
    B(kwp_nrc__addr) = KWP_NRC_0x11_SERVICE_NOT_SUPPORTED;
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

void KWP_Disp_Rx_FirstFrame_Ch1(void)
{
    KWP_OnRxFirstFrame(1);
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

void KWP_Disp_Rx_Phys_Done_Ch1(void)
{
    B(kwp_commobj_handle_tx__addr) = 0;
    _putbit(0, kwp_prog_flags, 7);
    KWP_OnRequestReceived(1);
}

void BL_CAN_Init_Mailboxes(void)
{
    BL_CAN1_Load();
    BL_CAN2_Load();
    DP4 |= 0x40;
}

/* the session's P3 time out (kwp_comms_flags bit 8: it counts) */
void KWP_CheckSessionTimeout(void)
{
    if (_getbit(kwp_comms_flags, 8) && W(kwp_timing_counter__addr) >= W(kwp_session_p3_timeout__addr))
        KWP_Session_ResetToDefault();
}

unsigned long q_BL_Kline_GetChannelStatus(unsigned a)
{
    return BL_Kline_GetChannelStatus(a);
}

unsigned long q_BL_Kline_BaudSelect_w(unsigned a, unsigned b)
{
    return q_BL_Kline_BaudSelect(a, b);
}

void BL_Kline_SetBaudrate_Wrapper(unsigned a, unsigned b, unsigned c)
{
    BL_Kline_SetBaudrate(a, b, c);
}

unsigned long BL_Kline_GetAchievableBaudrate_Wrapper(unsigned a, unsigned b, unsigned c)
{
    return BL_Kline_GetAchievableBaudrate(a, b, c);
}
