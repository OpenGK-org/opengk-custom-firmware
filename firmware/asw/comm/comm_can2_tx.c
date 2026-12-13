/*
 * The CAN2 driver's transmit services (comm_can2_drv.c). Can2_Drv_Transmit
 * (12H): the 8 bytes at +5 into the message object of the request's
 * descriptor (+2, its +4), framed by the control word writes 0FAFFH (the
 * CPU updating) and 0E7FFH (done, transmit requested). Can2_Drv_Transmit_Queued
 * (13H): the transmit record at +6 appended, with the CAN interrupt masked
 * (XP1IC.6), to the descriptor's queue (+8: its words link the records)
 * unless it is in it already; into an empty queue it goes as the first
 * and is sent at once: its 8 data bytes (+3) into the object and, when its
 * +2 asks (1), the identifier from its +0CH/+0EH. XP1INT_handler sends the
 * queue's next when a frame is done.
 *
 * A transmit record (12 bytes; comm_build.c's pools at 0E02AH, 0E0EAH,
 * 0E14AH and the CRM's and the DAQ overrun's): +0 the next record, +2
 * flags (bit 7 reported when sent, as a frame of 12H always is; 1 its
 * own identifier), +3 the 8
 * data bytes, +0BH the state (3 free, 4 sending, 5 queued).
 *
 * Both far; their callers read RL4 (0) or nothing (tools/callers.py).
 * Replaces comm_seed.a66, which named them CCP GET_SEED and UNLOCK: they
 * have nothing to do with the CCP's seed and key (comm_cmd01.c).
 */
#include <c166.h>
#include <reg167.h>
#include "asw/comm/comm.h"

unsigned char Can2_Drv_Transmit(unsigned char *cmd)
{
    volatile unsigned *obj = (volatile unsigned *)*(unsigned *)(*(unsigned *)(cmd + 2) + 4);  /* a CAN message object */

    *obj = 0xFAFF;
    Mem_Copy((unsigned char *)obj + 7, cmd + 5, 8);
    *obj = 0xE7FF;
    return 0;
}

unsigned char Can2_Drv_Transmit_Queued(unsigned char *cmd)
{
    unsigned desc = *(unsigned *)(cmd + 2);
    unsigned *p = *(unsigned **)(desc + 8);
    unsigned rec = *(unsigned *)(cmd + 6);           /* the transmit record */

    _putbit(0, XP1IC, 6);
    if (*p != 0) {
        while (*p != 0 && *p != rec)
            p = (unsigned *)*p;
        *p = rec;
        _putbit(1, XP1IC, 6);
    } else {
        volatile unsigned *obj;                         /* a CAN message object */
        const unsigned char *k = (const unsigned char *)rec;

        *p = rec;
        _putbit(1, XP1IC, 6);
        obj = (volatile unsigned *)*(unsigned *)(*(unsigned *)(cmd + 2) + 4);
        *obj = 0xFAFF;
        Mem_Copy((unsigned char *)obj + 7, k + 3, 8);
        if (k[2] == 1) {
            obj[1] = *(const unsigned *)(k + 0x0C);
            obj[2] = *(const unsigned *)(k + 0x0E);
        }
        *obj = 0xE7FF;
    }
    return 0;
}
