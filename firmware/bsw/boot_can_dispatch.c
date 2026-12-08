/*
 * The bootloader's CAN2 channel entries and two K-line helpers. Each takes
 * its own routine in the bootloader (bl_mode_status_flags bit 5) and, while
 * the application runs, the application's through its pointer table (0A047EH
 * on) or page 0's: an indirect far call (___c166_icall, the bootloader's own,
 * bsw/boot_icall.a66), as the assembly's rt_callfar_via_r5r4.
 *
 * The callees get R12-R15 as the entries got them (the assembly left them
 * untouched): the entries take all four and pass them on. R12's high byte is
 * the channel (0C197H), its low byte the message object (0C198H, a word); the
 * transfer's length (0C196H), the message id or the data's pointer (0C192H);
 * the receive's data words (0C19AH, 0C19CH) and length (0C195H), the poll's
 * result (0C194H).
 *
 * All far. Callers read nothing they leave in registers.
 */
#include <c166.h>
#include "zone_syms.h"

void BL_CAN2_Poll_Dispatch(unsigned co, unsigned char *out, unsigned r14, unsigned r15)
    __asm__("BL_CAN2_POLL_DISPATCH");
void BL_CAN2_Tx_Dispatch(unsigned co, unsigned len, unsigned id, unsigned r15) __asm__("BL_CAN2_TX_DISPATCH");
void BL_CAN2_Rx_Dispatch(unsigned co, unsigned id, unsigned *data, unsigned char *dlc)
    __asm__("BL_CAN2_RX_DISPATCH");
void BL_Kline_SetRxErrIrqEnables(unsigned ch, unsigned on) __asm__("BL_KLINE_SETRXERRIRQENABLES");
void BL_Kline_Comm_Rearm(void) __asm__("BL_KLINE_COMM_REARM");

typedef void (*fn4)(unsigned, unsigned, unsigned, unsigned);
typedef void (*fn2)(unsigned, unsigned);

/* elsewhere in the bootloader */
void BL_CAN2_Poll_Status(unsigned, unsigned, unsigned, unsigned) __asm__("BL_CAN2_POLL_STATUS");
void BL_CAN2_Tx_SetupMsgObj(unsigned, unsigned, unsigned, unsigned) __asm__("BL_CAN2_TX_SETUPMSGOBJ");
void BL_CAN2_Rx_ReadMsgObj(unsigned, unsigned, unsigned, unsigned) __asm__("BL_CAN2_RX_READMSGOBJ");
void BL_Kline_SetRxIrqEnable(unsigned ch, unsigned on) __asm__("BL_KLINE_SETRXIRQENABLE");
void BL_Kline_SetErrIrqEnable(unsigned ch, unsigned on) __asm__("BL_KLINE_SETERRIRQENABLE");

#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define FN(lin) (*(const unsigned long _huge *)(lin))
#define IN_BOOT _getbit(bl_mode_status_flags, 5)

static void channel(unsigned co)
{
    B(0xC197U) = co >> 8;
    W(0xC198U) = co & 0xFF;
}

void BL_CAN2_Poll_Dispatch(unsigned co, unsigned char *out, unsigned r14, unsigned r15)
{
    channel(co);
    if (IN_BOOT)
        BL_CAN2_Poll_Status(co, (unsigned)out, r14, r15);
    else
        ((fn4)FN(0xA0486UL))(co, (unsigned)out, r14, r15);
    *out = B(0xC194U);
}

void BL_CAN2_Tx_Dispatch(unsigned co, unsigned len, unsigned id, unsigned r15)
{
    channel(co);
    W(0xC192U) = id;
    B(0xC196U) = (unsigned char)len;
    if (IN_BOOT)
        BL_CAN2_Tx_SetupMsgObj(co, len, id, r15);
    else
        ((fn4)FN(0xA0482UL))(co, len, id, r15);
}

void BL_CAN2_Rx_Dispatch(unsigned co, unsigned id, unsigned *data, unsigned char *dlc)
{
    channel(co);
    W(0xC192U) = id;
    if (IN_BOOT)
        BL_CAN2_Rx_ReadMsgObj(co, id, (unsigned)data, (unsigned)dlc);
    else
        ((fn4)FN(0xA047EUL))(co, id, (unsigned)data, (unsigned)dlc);
    data[1] = W(0xC19CU);
    data[0] = W(0xC19AU);
    *dlc = B(0xC195U);
}

/* receive and error interrupts both on or both off (on's low byte) */
void BL_Kline_SetRxErrIrqEnables(unsigned ch, unsigned on)
{
    unsigned v = (unsigned char)on != 0;

    BL_Kline_SetRxIrqEnable(ch, v);
    BL_Kline_SetErrIrqEnable(ch, v);
}

/* the K-line channel 0's interrupts off, then the protocol's flags for a new
   request (bl_prog_comm_flags bits 5, 11, 15; the P2 timer restarted) */
void BL_Kline_Comm_Rearm(void)
{
    if (IN_BOOT)
        BL_Kline_SetRxErrIrqEnables(0, 0);
    else
        ((fn2)FN(0x00252UL))(0, 0);
    _putbit(1, bl_prog_comm_flags, 5);
    _putbit(1, bl_prog_comm_flags, 11);
    _putbit(1, kwp_comms_flags, 9);
    W(kwp_timing_counter__addr) = 0;
    _putbit(1, bl_prog_comm_flags, 15);
    _putbit(0, kwp_comms_flags, 7);
}
