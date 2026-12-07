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
 * arms, near functions here (L_A35DA ... L_A3636); the dispatcher is a
 * switch. All far; callers read nothing they leave (tools/callers.py).
 * Replaces sys_smartra.a66, whose section was fixed at 0A3554H in the
 * page-28H block although only far calls by name and the table's offsets
 * (same segment) reach it: it moves to region A.
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"

void SMARTRA_flush_RX_buffers(void) __asm__("SMARTRA_FLUSH_RX_BUFFERS");
void SMARTRA_tx_begin(void) __asm__("SMARTRA_TX_BEGIN");
void SMARTRA_comms_timeout_monitor(void) __asm__("SMARTRA_COMMS_TIMEOUT_MONITOR");
void SMARTRA_clear_comms_timeout_flags(void) __asm__("SMARTRA_CLEAR_COMMS_TIMEOUT_FLAGS");
void _near L_A35DA(void) __asm__("L_A35DA");
void _near L_A35F6(void) __asm__("L_A35F6");
void _near L_A35FA(void) __asm__("L_A35FA");
void _near L_A3614(void) __asm__("L_A3614");
void _near L_A3624(void) __asm__("L_A3624");
void _near L_A3636(void) __asm__("L_A3636");
/* PUSH R5, PUSH R4, RETS: a far jump to R4:R5, the arguments passed on */
void Push_To_System_Stack(unsigned a, unsigned b, unsigned long target __attribute__((c166_regparam("R4"))))
    __asm__("PUSH_TO_SYSTEM_STACK");

#define U8 ZS_U8
#define U16 ZS_U16
#define TST(w, n) (((w) & (1U << (n))) != 0)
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
    _putbit(0, imob_fda0, 6);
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
    _putbit(1, imob_fda0, 6);
    _putbit(0, P8, 6);
    Push_To_System_Stack(0x0344, 0, BL_TX);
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

void _near L_A35DA(void)
{
    if (TIMER > 0x14)
        end();
}

void _near L_A35F6(void)
{
    SMARTRA_tx_begin();
    L_A35FA();
}

void _near L_A35FA(void)
{
    if (TIMER > 1)
        end();
}

void _near L_A3614(void)
{
    if (TIMER > 4) {
        SMARTRA_tx_begin();
        _putbit(1, ST, 15);
    }
}

void _near L_A3624(void)
{
    if (TIMER > 0x025B) {
        SMARTRA_tx_begin();
        _putbit(1, ST, 14);
    }
}

void _near L_A3636(void)
{
    if (TIMER > 4) {
        SMARTRA_tx_begin();
        _putbit(1, ST, 13);
    }
}

void SMARTRA_comms_timeout_monitor(void)
{
    if (!TST(can_fd58, 9)) {
        if (TST(ERR, 1))
            SMARTRA_tx_begin();
        return;
    }
    switch ((unsigned char)(U8(smartra_comms_phase) - 1)) {
    case 0: L_A35DA(); break;
    case 1: L_A35F6(); break;
    case 2: L_A35FA(); break;
    case 3: L_A3614(); break;
    case 4: L_A3624(); break;
    case 5: L_A3636(); break;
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
