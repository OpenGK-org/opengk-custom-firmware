/*
 * The bootloader's CAN2 channel entries and two K-line helpers. Each takes
 * its own routine in the bootloader (bl_mode_status_flags bit 5) and, while
 * the application runs, the application's through its pointer table (0A047EH
 * on) or page 0's: an indirect far call (___c166_icall, the bootloader's own,
 * bsw/boot_icall.a66), as the assembly's rt_callfar_via_r5r4.
 *
 * The callees take everything through RAM, none reads R12-R15 (the
 * bootloader's are void, the application's read nothing on entry:
 * tools/callers.py --entry App_CAN2_Rx_ReadMsgObj / App_CAN2_Tx_SetupMsgObj / App_CAN2_Poll_Status). R12's high byte is
 * the channel (0C197H), its low byte the message object (0C198H, a word); the
 * transfer's length (0C196H), the message id or the data's pointer (0C192H);
 * the receive's data words (0C19AH, 0C19CH) and length (0C195H), the poll's
 * result (0C194H).
 *
 * All far. Callers read nothing they leave in registers.
 */
#include <c166.h>
#include "tables.h"
#include "zone_syms.h"
#include "bsw/boot.h"

typedef void (*fn0)(void);
typedef void (*fn2)(unsigned, unsigned);

#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define FN(lin) (*(const unsigned long _huge *)(lin))
#define IN_BOOT _getbit(bl_mode_status_flags, 5)

static void channel(unsigned co)
{
    B(bl_can2_channel__addr) = co >> 8;
    W(bl_can2_msgobj_idx__addr) = co & 0xFF;
}

void BL_CAN2_Poll_Dispatch(unsigned co, unsigned char *out)
{
    channel(co);
    if (IN_BOOT)
        BL_CAN2_Poll_Status();
    else
        ((fn0)FN(app_if_can2_poll__addr))();
    *out = B(0xC194U);
}

void BL_CAN2_Tx_Dispatch(unsigned co, unsigned len, unsigned id)
{
    channel(co);
    W(bl_can2_rx_msgid__addr) = id;
    B(bl_can2_tx_dlc__addr) = (unsigned char)len;
    if (IN_BOOT)
        BL_CAN2_Tx_SetupMsgObj();
    else
        ((fn0)FN(app_if_can2_tx_setup__addr))();
}

void BL_CAN2_Rx_Dispatch(unsigned co, unsigned id, unsigned *data, unsigned char *dlc)
{
    channel(co);
    W(bl_can2_rx_msgid__addr) = id;
    if (IN_BOOT)
        BL_CAN2_Rx_ReadMsgObj();
    else
        ((fn0)FN(app_if_can2_rx_read__addr))();
    data[1] = W(bl_can2_rx_dataword1__addr);
    data[0] = W(bl_can2_rx_dataword0__addr);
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
