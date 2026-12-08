/*
 * The bootloader's CAN2 channel on the controllers' message objects: a
 * frame sent (object 1), one read (objects 2, 3), and the poll (bus-off
 * recovery on the first controller, the send's completion, a frame
 * received). The channel (0C197H) picks the controller: 1 the one at
 * 0EF00H, else 0EE00H (clamped to 1-2 first); the object (0C198H) is the
 * index; the data's pointer (0C192H), length (0C196H), the read's data
 * words (0C19AH, 0C19CH: the id's 11 bits) and length (0C195H), the poll's
 * result (0C194H). 0C1A0H: bus off (from 0EF00H's bit 15), 0C1A1H: the
 * recovery started; 0C19EH: a send under way.
 *
 * The message control registers take bit pairs (01 clear, 10 set, 11
 * unchanged): 5A95H MSGVAL set, CPUUPD set, NEWDAT clear..., as the
 * assembly writes them. All far; callers read nothing they leave in
 * registers (the dispatch in boot_can_dispatch.c reads the RAM results).
 */
#include <c166.h>
#include "zone_syms.h"

void BL_CAN2_Tx_SetupMsgObj(void) __asm__("BL_CAN2_TX_SETUPMSGOBJ");
void BL_CAN2_Rx_ReadMsgObj(void) __asm__("BL_CAN2_RX_READMSGOBJ");
void BL_CAN2_Poll_Status(void) __asm__("BL_CAN2_POLL_STATUS");

/* elsewhere in the bootloader */
void _near BL_RamMirror_Copy8(unsigned char *dst, const unsigned char *src) __asm__("BL_RAMMIRROR_COPY8");
void _near BL_CAN2_ReloadMailboxCfg_EF00(void) __asm__("BL_CAN2_RELOADMAILBOXCFG_EF00");
void _near BL_CAN2_Init_CommObjects_0xEE00(void) __asm__("BL_CAN2_INIT_COMMOBJECTS_0XEE00");

#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))

#define MSG_PTR   (*(unsigned char **)0xC192U)
#define RESULT    B(0xC194U)
#define RX_DLC    B(0xC195U)
#define TX_LEN    B(0xC196U)
#define CHANNEL   B(0xC197U)
#define OBJ_IDX   W(0xC198U)
#define RX_W0     W(0xC19AU)
#define RX_W1     W(0xC19CU)
#define TX_BUSY   B(0xC19EU)
#define BUS_OFF   B(0xC1A0U)
#define RECOVERY  B(0xC1A1U)

#define CAN1 ((volatile unsigned *)0xEF00U)

/* the message object: the channel clamped to 1-2, 1 the controller at 0EF00H */
static volatile unsigned *object(void)
{
    unsigned base;

    if (CHANNEL > 2)
        CHANNEL = 2;
    else if (CHANNEL < 1)
        CHANNEL = 1;
    base = CHANNEL == 1 ? 0xEF00U : 0xEE00U;
    return (volatile unsigned *)(base + (OBJ_IDX << 4));
}

void BL_CAN2_Tx_SetupMsgObj(void)
{
    volatile unsigned *o;

    if (BUS_OFF != 0 || OBJ_IDX != 1)
        return;
    o = object();
    o[0] = 0x5A95;
    BL_RamMirror_Copy8((unsigned char *)o + 7, MSG_PTR);
    if (TX_LEN > 8)
        TX_LEN = 8;
    ((volatile unsigned char *)o)[6] |= (unsigned char)(TX_LEN << 4);
    o[0] = 0x6795;
    TX_BUSY = 1;
}

void BL_CAN2_Rx_ReadMsgObj(void)
{
    volatile unsigned *o;
    unsigned a;
    int i;

    if (BUS_OFF == 0 && (OBJ_IDX == 2 || OBJ_IDX == 3)) {
        o = object();
        o[0] = 0x5595;
        a = o[1];                       /* the arbitration's id bits, read twice */
        RX_W0 = ((unsigned)(a << 8) >> 5) + (o[1] >> 13);
        RX_W1 = 0;
        RX_DLC = ((volatile unsigned char *)o)[6] >> 4;
        BL_RamMirror_Copy8(MSG_PTR, (const unsigned char *)o + 7);
        return;
    }
    for (i = 0; i < 8; i++) {
        MSG_PTR[i] = 0;
        RX_W0 = 0;
        RX_W1 = 0;
        RX_DLC = 0;
    }
}

void BL_CAN2_Poll_Status(void)
{
    volatile unsigned *o;

    RESULT = 0;
    if (CAN1[0] & 0x8000)
        BUS_OFF = 1;
    else {
        BUS_OFF = 0;
        RECOVERY = 0;
    }
    if (BUS_OFF != 0) {
        if (RECOVERY == 0) {
            CAN1[0] = 0x41;
            RECOVERY = 1;
            BL_CAN2_ReloadMailboxCfg_EF00();
            BL_CAN2_Init_CommObjects_0xEE00();
        }
    } else if (OBJ_IDX == 1) {
        o = object();
        if (TX_BUSY != 0 && (o[0] & 0x1000)) {
            TX_BUSY = 0;
            RESULT = 1;
        }
    } else if (OBJ_IDX == 2 || OBJ_IDX == 3) {
        o = object();
        if (o[0] & 0x0200) {
            o[0] = 0x5595;
            RESULT = 1;
        }
    }
}
