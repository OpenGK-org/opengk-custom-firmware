/*
 * The SMARTRA immobilizer's serial link (ASC0): SMARTRA_flush_RX_buffers
 * (unless a transmission is due (flags_fd5e bit 3, then bit 2
 * set instead), the receive interrupt off, the phase and the timeout flags
 * reset, P3.10 a high push-pull output (TxD), P8.6 high with its image
 * bit, the baud rate 9BH and S0CON 8019H, receiving (bit 1), the receive
 * interrupt 0D6H), SMARTRA_tx_begin (the receive interrupt off, phase 3,
 * transmitting (bit 3), P8.6 low, then the bootloader's transmit routine,
 * its far address at 23EH in page 0, entered through App_CallFar_R5R4
 * with 344H and 0 as its arguments), SMARTRA_comms_timeout_monitor (with
 * the ignition on, per phase 1-6 a byte timeout 14H, 1, 4, 25BH, 4: ends
 * the exchange or retransmits, flagging which in flags_fd5c bits
 * 13-15; with it off, a transmission while receiving) and
 * SMARTRA_clear_comms_timeout_flags.
 *
 * The monitor's `JMPI` table at 0A2158H (data_0xa0500.a66) still lists its
 * arms, near functions here (SMARTRA_Ph1_Rx_Timeout ... SMARTRA_Ph6_Rx_Byte_Timeout); the dispatcher is a
 * switch. All far; callers read nothing they leave (tools/callers.py).
 * Replaces sys_smartra.a66, whose section was fixed at 0A3554H in the
 * page-28H block although only far calls by name and the table's offsets
 * (same segment) reach it: it moves to region A.
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"
#include "asw/sys/sys.h"
#include "bits.h"

void SMARTRA_comms_timeout_monitor(void) __asm__("SMARTRA_COMMS_TIMEOUT_MONITOR");
void _near SMARTRA_Ph1_Rx_Timeout(void) __asm__("SMARTRA_PH1_RX_TIMEOUT");
void _near SMARTRA_Ph2_Tx_Start(void) __asm__("SMARTRA_PH2_TX_START");
void _near SMARTRA_Ph3_Tx_Timeout(void) __asm__("SMARTRA_PH3_TX_TIMEOUT");
void _near SMARTRA_Ph4_Tx_Byte_Timeout(void) __asm__("SMARTRA_PH4_TX_BYTE_TIMEOUT");
void _near SMARTRA_Ph5_Answer_Timeout(void) __asm__("SMARTRA_PH5_ANSWER_TIMEOUT");
void _near SMARTRA_Ph6_Rx_Byte_Timeout(void) __asm__("SMARTRA_PH6_RX_BYTE_TIMEOUT");

#define U8 ZS_U8
#define U16 ZS_U16
#define TIMER U16(smartra_byte_timer)
/* the bootloader's transmit routine, its far address at 23EH in page 0 */
#define BL_TX (*(const unsigned long _far *)_mkfp(0x023EU, 0))

void SMARTRA_flush_RX_buffers(void)
{
    PUTFLAG(0, smartra_rx_frame);
    if (FLAG(smartra_tx)) {
        PUTFLAG(1, smartra_flush_due);
        return;
    }
    _bfld(S0RIC, 0xFF, 0);
    U8(smartra_comms_phase) = 0;
    U8(smartra_io_subphase) = 0;
    PUTFLAG(0, smartra_flush_due);
    PUTFLAG(0, lv_err_com_p1max_imob);
    PUTFLAG(0, lv_err_com_p2max_imob);
    PUTFLAG(0, lv_err_com_p4max_imob);
    PUTFLAG(0, lv_err_com_resp_imob);
    _putbit(0, ODP3, 10);
    _putbit(1, DP3, 10);
    _putbit(1, P3, 10);
    _putbit(0, lv_im_p8_p7, 6);
    _putbit(1, P8, 6);
    S0BG = 0x009B;                          /* 24 MHz / (32 x 156): 4808 baud */
    S0CON = 0x8019;                         /* 8-bit async, 2 stop bits, receiver on, running */
    PUTFLAG(1, smartra_rx);
    _bfld(S0RIC, 0xFF, 0xD6);
}

void SMARTRA_tx_begin(void)
{
    _bfld(S0RIC, 0xFF, 0);
    PUTFLAG(0, smartra_rx);
    U8(smartra_comms_phase) = 3;
    PUTFLAG(0, smartra_flush_due);
    PUTFLAG(1, smartra_tx);
    _putbit(1, lv_im_p8_p7, 6);
    _putbit(0, P8, 6);
    App_CallFar_R5R4(0x0344, 0, 0, 0, BL_TX);
    PUTFLAG(1, smartra_rx_frame);
}

/* the exchange ended: flushed if a transmission is due, else idle */
static void end(void)
{
    PUTFLAG(0, smartra_tx);
    if (FLAG(smartra_flush_due))
        SMARTRA_flush_RX_buffers();
    else
        U8(smartra_comms_phase) = 0;
}

void _near SMARTRA_Ph1_Rx_Timeout(void)
{
    if (TIMER > 0x14)
        end();
}

void _near SMARTRA_Ph2_Tx_Start(void)
{
    SMARTRA_tx_begin();
    SMARTRA_Ph3_Tx_Timeout();
}

void _near SMARTRA_Ph3_Tx_Timeout(void)
{
    if (TIMER > 1)
        end();
}

void _near SMARTRA_Ph4_Tx_Byte_Timeout(void)
{
    if (TIMER > 4) {
        SMARTRA_tx_begin();
        PUTFLAG(1, lv_err_com_p4max_imob);
    }
}

void _near SMARTRA_Ph5_Answer_Timeout(void)
{
    if (TIMER > 0x025B) {
        SMARTRA_tx_begin();
        PUTFLAG(1, lv_err_com_p2max_imob);
    }
}

void _near SMARTRA_Ph6_Rx_Byte_Timeout(void)
{
    if (TIMER > 4) {
        SMARTRA_tx_begin();
        PUTFLAG(1, lv_err_com_p1max_imob);
    }
}

void SMARTRA_comms_timeout_monitor(void)
{
    if (!FLAG(lv_igk)) {
        if (FLAG(smartra_rx))
            SMARTRA_tx_begin();
        return;
    }
    switch ((unsigned char)(U8(smartra_comms_phase) - 1)) {
    case 0: SMARTRA_Ph1_Rx_Timeout(); break;
    case 1: SMARTRA_Ph2_Tx_Start(); break;
    case 2: SMARTRA_Ph3_Tx_Timeout(); break;
    case 3: SMARTRA_Ph4_Tx_Byte_Timeout(); break;
    case 4: SMARTRA_Ph5_Answer_Timeout(); break;
    case 5: SMARTRA_Ph6_Rx_Byte_Timeout(); break;
    default: break;
    }
}

void SMARTRA_clear_comms_timeout_flags(void)
{
    PUTFLAG(0, lv_err_com_p1max_imob);
    PUTFLAG(0, lv_err_com_p2max_imob);
    PUTFLAG(0, lv_err_com_p4max_imob);
    PUTFLAG(0, lv_err_com_resp_imob);
}
