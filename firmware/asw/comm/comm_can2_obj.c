/*
 * The CAN2 driver's set-up (the controller at 0EE00H, comm_can2_drv.c):
 * Can2_Drv_Start (service 1AH: the objects set up, sched_flags2 bit 2,
 * the bus seen up, cleared, the CAN interrupt XP1IC at level 2, group 1,
 * enabled), Can2_Drv_Setup_Objects (also service 19H after a bus-off: the
 * controller held in its initialisation, the bit timing 3601H and the
 * masks all ones, then the 15 objects at 0EE10H, 16 bytes each: one in
 * can2_obj_mask from its descriptor (0E18AH: the arbitration words at
 * +0/+2; the configuration from its message's entry, +1 the direction and
 * +3 the length, and the descriptor's bit 8, extended; control 55A5H to
 * transmit, 5599H to receive) and its transmit queue emptied, the others
 * unused (5555H, FFFFH, configuration 0); each object's data the 8 bytes
 * at 0A2428H; the initialisation then ended), and Can2_Drv_Stop (service
 * 1BH: the controller back in its initialisation, the request's events
 * (+2) cleared).
 *
 * The objects and registers are written through volatile pointers: they
 * are the CAN controller's, in its order. All far; callers read only the
 * registers they save (tools/callers.py). Replaces comm_objects.a66.
 */
#include "tables.h"
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"
#include "asw/comm/comm.h"

#define C2W(a) (*(volatile unsigned *)(a))
#define TXQ ((unsigned *)can2_txq_0___addr)                   /* the transmit queues' heads */
#define OBJ_DESC ((unsigned **)can2_obj_desc_0___addr)             /* each object's descriptor */
#define DATA ((const unsigned char *)can2_obj_data__near)               /* 0A2428H, page 28H (DPP1) */

void Can2_Drv_Start(void)
{
    Can2_Drv_Setup_Objects();
    _putbit(0, sched_flags2, 2);
    XP1IC = 0x09;
    _putbit(1, XP1IC, 6);
}

void Can2_Drv_Setup_Objects(void)
{
    volatile unsigned char *o = (volatile unsigned char *)0xEE10U;
    unsigned char i;

    C2W(0xEE00) = 0x074B;                   /* C2CSR */
    C2W(0xEE04) = 0x3601;                   /* C2BTR: 500 kbit/s */
    C2W(0xEE06) = 0xFFFF;                   /* C2GMS */
    C2W(0xEE08) = 0xFFFF;                   /* C2UGML */
    C2W(0xEE0A) = 0xFFFF;                   /* C2LGML */
    C2W(0xEE0C) = 0xFFFF;                   /* C2UMLM */
    C2W(0xEE0E) = 0xFFFF;                   /* C2LMLM */
    C2W(0xEE02) = 0x0100;                   /* C2PCIR, IPC 001b: RXD P4.7, TXD P4.6, as CAN1 (bus sharing) */
    for (i = 0; i < 0x0F; i++, o += 0x10) {
        volatile unsigned *w = (volatile unsigned *)o;

        if (ZS_U16(can2_obj_mask) & (1U << i)) {
            const unsigned *d = OBJ_DESC[i];
            const unsigned char *l = (const unsigned char *)d[3];
            unsigned char b1 = l[1] >> 1;

            w[0] = b1 != 0 ? 0x55A5 : 0x5599;
            w[1] = d[0];
            w[2] = d[1] & 0xF8FF;
            o[6] = (unsigned char)((((unsigned)l[3] << 2) | (b1 << 1) | ((d[1] & 0x0100) >> 6)) << 2);
            Mem_Copy((unsigned char *)o + 7, DATA, 8);
            TXQ[i] = 0;
        } else {
            w[0] = 0x5555;
            w[1] = 0xFFFF;
            w[2] = 0xFFFF;
            o[6] = 0;
            Mem_Copy((unsigned char *)o + 7, DATA, 8);
        }
    }
    C2W(0xEE00) &= 0xFFFE;
}

void Can2_Drv_Stop(unsigned char *rec)
{
    C2W(0xEE00) |= 1;
    rec[2] = 0;
}
