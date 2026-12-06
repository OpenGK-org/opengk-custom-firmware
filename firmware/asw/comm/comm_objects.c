/*
 * The CCP's CAN message objects (the CAN controller at 0EE00H):
 * CCP_Connect_ArmCanObjects (on CONNECT: the objects rebuilt,
 * sched_flags2 bit 2 cleared, the CAN interrupt's XP1IC set to level 2,
 * group 1 and enabled), CCP_Rebuild_CanDaqObjects (the controller set up
 * and held in its initialisation, then the 15 objects at 0EE10H, 16 bytes
 * each: an active DAQ list's (ccp_daq_active_mask) from its descriptor
 * (0E18AH: the identifier words at +0/+2, the configuration byte from
 * the list's bytes 1 and 3 and the descriptor's bit 8; 55A5H, or 5599H
 * with byte 1 below 2) and its 0E16CH word cleared, the others idle
 * (5555H, FFFFH, configuration 0); each object's data the 8 bytes at
 * 6428H, page 28H; the initialisation then ended), and
 * CAN_wipe_recurring_msg_obj_from_buffer_ (the controller back in its
 * initialisation, the record's byte 2 cleared).
 *
 * The objects and registers are written through volatile pointers: they
 * are the CAN controller's, in its order. All far; callers read only the
 * registers they save (tools/callers.py). Replaces comm_objects.a66.
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"

void CCP_Connect_ArmCanObjects(void) __asm__("CCP_CONNECT_ARMCANOBJECTS");
void CCP_Rebuild_CanDaqObjects(void) __asm__("CCP_REBUILD_CANDAQOBJECTS");
void CAN_wipe_recurring_msg_obj_from_buffer_(unsigned char *rec) __asm__("CAN_WIPE_RECURRING_MSG_OBJ_FROM_BUFFER_");
void Move_xFF_items__from_PTR_R12_to_PTR_R13(volatile unsigned char *dst, const unsigned char *src, unsigned n)
    __asm__("MOVE_XFF_ITEMS__FROM_PTR_R12_TO_PTR_R13");

#define C2W(a) (*(volatile unsigned *)(a))
#define DAQ_OBJ ((unsigned *)0xE16CU)
#define DAQ_PTR ((unsigned **)0xE18AU)
#define DATA ((const unsigned char *)0x6428U)               /* 0A2428H, page 28H (DPP1) */

void CCP_Connect_ArmCanObjects(void)
{
    CCP_Rebuild_CanDaqObjects();
    _putbit(0, sched_flags2, 2);
    XP1IC = 0x09;
    _putbit(1, XP1IC, 6);
}

void CCP_Rebuild_CanDaqObjects(void)
{
    volatile unsigned char *o = (volatile unsigned char *)0xEE10U;
    unsigned char i;

    C2W(0xEE00) = 0x074B;
    C2W(0xEE04) = 0x3601;
    C2W(0xEE06) = 0xFFFF;
    C2W(0xEE08) = 0xFFFF;
    C2W(0xEE0A) = 0xFFFF;
    C2W(0xEE0C) = 0xFFFF;
    C2W(0xEE0E) = 0xFFFF;
    C2W(0xEE02) = 0x0100;
    for (i = 0; i < 0x0F; i++, o += 0x10) {
        volatile unsigned *w = (volatile unsigned *)o;

        if (ZS_U16(ccp_daq_active_mask) & (1U << i)) {
            const unsigned *d = DAQ_PTR[i];
            const unsigned char *l = (const unsigned char *)d[3];
            unsigned char b1 = l[1] >> 1;

            w[0] = b1 != 0 ? 0x55A5 : 0x5599;
            w[1] = d[0];
            w[2] = d[1] & 0xF8FF;
            o[6] = (unsigned char)((((unsigned)l[3] << 2) | (b1 << 1) | ((d[1] & 0x0100) >> 6)) << 2);
            Move_xFF_items__from_PTR_R12_to_PTR_R13(o + 7, DATA, 8);
            DAQ_OBJ[i] = 0;
        } else {
            w[0] = 0x5555;
            w[1] = 0xFFFF;
            w[2] = 0xFFFF;
            o[6] = 0;
            Move_xFF_items__from_PTR_R12_to_PTR_R13(o + 7, DATA, 8);
        }
    }
    C2W(0xEE00) &= 0xFFFE;
}

void CAN_wipe_recurring_msg_obj_from_buffer_(unsigned char *rec)
{
    C2W(0xEE00) |= 1;
    rec[2] = 0;
}
