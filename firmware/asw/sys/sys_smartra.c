/*
 * The SMARTRA immobilizer's serial link (ASC0): SMARTRA_flush_RX_buffers
 * (unless a transmission is due (lv_err_com_resp_imob bit 3, then bit 2
 * set instead), the receive interrupt off, the phase and the timeout flags
 * reset, P3.10 a high push-pull output (TxD), P8.6 high with its image
 * bit, the baud rate 9BH and S0CON 8019H, receiving (bit 1), the receive
 * interrupt 0D6H), SMARTRA_tx_begin (the receive interrupt off, phase 3,
 * transmitting (bit 3), P8.6 low, then the bootloader's transmit routine,
 * its far address at 23EH in page 0, entered through Push_To_System_Stack
 * with 344H and 0 as its arguments), SMARTRA_comms_timeout_monitor (with
 * the ignition on, per phase 1-6 a byte timeout 14H, 1, 4, 25BH, 4: ends
 * the exchange or retransmits, flagging which in smartra_comms_status bits
 * 13-15; with it off, a transmission while receiving) and
 * SMARTRA_clear_comms_timeout_flags.
 *
 * The monitor's `JMPI` table at 0A2158H (data_0xa0500.a66) still lists its
 * arms, near functions here (SMARTRA_Ph1_Rx_Timeout ... SMARTRA_Ph6_Frame_Timeout); the dispatcher is a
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
void _near SMARTRA_Ph4_Sync_Timeout(void) __asm__("SMARTRA_PH4_SYNC_TIMEOUT");
void _near SMARTRA_Ph5_Echo_Timeout(void) __asm__("SMARTRA_PH5_ECHO_TIMEOUT");
void _near SMARTRA_Ph6_Frame_Timeout(void) __asm__("SMARTRA_PH6_FRAME_TIMEOUT");

#define U8 ZS_U8
#define U16 ZS_U16
#define ERR lv_err_com_resp_imob
#define ST smartra_comms_status
#define TIMER U16(smartra_byte_timer)
/* the bootloader's transmit routine, its far address at 23EH in page 0 */
#define BL_TX (*(const unsigned long _far *)_mkfp(0x023EU, 0))

void SMARTRA_flush_RX_buffers(void)
{
    _putbit(0, ST, 12);
    if (TST(ERR, 3)) {
        _putbit(1, ERR, 2);
        return;
    }
    _bfld(S0RIC, 0xFF, 0);
    U8(smartra_comms_phase) = 0;
    U8(smartra_io_subphase) = 0;
    _putbit(0, ERR, 2);
    _putbit(0, ST, 13);
    _putbit(0, ST, 14);
    _putbit(0, ST, 15);
    _putbit(0, ERR, 0);
    _putbit(0, ODP3, 10);
    _putbit(1, DP3, 10);
    _putbit(1, P3, 10);
    _putbit(0, lv_im_p8_p7, 6);
    _putbit(1, P8, 6);
    S0BG = 0x009B;
    S0CON = 0x8019;
    _putbit(1, ERR, 1);
    _bfld(S0RIC, 0xFF, 0xD6);
}

void SMARTRA_tx_begin(void)
{
    _bfld(S0RIC, 0xFF, 0);
    _putbit(0, ERR, 1);
    U8(smartra_comms_phase) = 3;
    _putbit(0, ERR, 2);
    _putbit(1, ERR, 3);
    _putbit(1, lv_im_p8_p7, 6);
    _putbit(0, P8, 6);
    Push_To_System_Stack(0x0344, 0, 0, 0, BL_TX);
    _putbit(1, ST, 12);
}

/* the exchange ended: flushed if a transmission is due, else idle */
static void end(void)
{
    _putbit(0, ERR, 3);
    if (TST(ERR, 2))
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

void _near SMARTRA_Ph4_Sync_Timeout(void)
{
    if (TIMER > 4) {
        SMARTRA_tx_begin();
        _putbit(1, ST, 15);
    }
}

void _near SMARTRA_Ph5_Echo_Timeout(void)
{
    if (TIMER > 0x025B) {
        SMARTRA_tx_begin();
        _putbit(1, ST, 14);
    }
}

void _near SMARTRA_Ph6_Frame_Timeout(void)
{
    if (TIMER > 4) {
        SMARTRA_tx_begin();
        _putbit(1, ST, 13);
    }
}

void SMARTRA_comms_timeout_monitor(void)
{
    if (!TST(lv_ecu_stat, 9)) {
        if (TST(ERR, 1))
            SMARTRA_tx_begin();
        return;
    }
    switch ((unsigned char)(U8(smartra_comms_phase) - 1)) {
    case 0: SMARTRA_Ph1_Rx_Timeout(); break;
    case 1: SMARTRA_Ph2_Tx_Start(); break;
    case 2: SMARTRA_Ph3_Tx_Timeout(); break;
    case 3: SMARTRA_Ph4_Sync_Timeout(); break;
    case 4: SMARTRA_Ph5_Echo_Timeout(); break;
    case 5: SMARTRA_Ph6_Frame_Timeout(); break;
    default: break;
    }
}

void SMARTRA_clear_comms_timeout_flags(void)
{
    _putbit(0, ST, 13);
    _putbit(0, ST, 14);
    _putbit(0, ST, 15);
    _putbit(0, ERR, 0);
}
