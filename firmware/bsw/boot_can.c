/*
 * The bootloader's CAN set-up and two of its communication-object helpers.
 *
 * The CAN controllers' registers are at 0EE00H and 0EF00H: 16 control bytes
 * (from page 0 at 061CH, the same for both), then the message objects, 0F0H
 * bytes (from 071CH for 0EE00H, from 062CH for 0EF00H), byte by byte in
 * order; then the first word 0, which starts the controller. The assembly has
 * each loader twice under two names (the reset path and the initialisation).
 *
 * The communication objects: the manager's descriptor (page:offset at
 * 0C1A8H:0C1A6H) holds at +4 the page:offset of 28-byte records, whose +9 is
 * the control block's index; control blocks of 12 bytes from the near
 * pointer at 0C1ACH (+6 the handle that owns it, +0BH bit 1 pending);
 * mailboxes of 16 bytes from the near pointer at 0C1AAH.
 *
 * The loaders are near (RET), the helpers far. Callers read nothing they
 * leave in registers (the reads tools/callers.py lists after them come from
 * shared returns and from the indirect calls further on).
 */
#include <c166.h>

void _near BL_CAN2_ReloadMailboxCfg_EF00(void) __asm__("BL_CAN2_RELOADMAILBOXCFG_EF00");
void _near BL_CAN2_Init_CommObjects_0xEE00(void) __asm__("BL_CAN2_INIT_COMMOBJECTS_0XEE00");
void _near BL_CAN2_LoadMailboxCfg_EF00(void) __asm__("BL_CAN2_LOADMAILBOXCFG_EF00");
void _near BL_CAN2_LoadMailboxCfg_EE00(void) __asm__("BL_CAN2_LOADMAILBOXCFG_EE00");
void CommObj_ReadMailboxStatus(unsigned h, unsigned char *out) __asm__("COMMOBJ_READMAILBOXSTATUS");
void CommObj_ClearPendingFlagByHandle(unsigned h) __asm__("COMMOBJ_CLEARPENDINGFLAGBYHANDLE");

#define W(a) (*(unsigned *)(a))
/* a byte of page 0 by its 16-bit offset: zero-extended, so the compiler reads
   it with EXTS #0 and the offset, without carrying into the segment each time
   (a _huge or _far pointer that is incremented does: twice the instructions);
   with openc166-llvm 0.2.48 the copy is 6 instructions a byte, as the
   assembly's (compiler issue 50) */
#define PAGE0_BYTE(off) (*(const unsigned char _huge *)(unsigned long)(unsigned)(off))
#define FAR(pag, off) ((unsigned char _huge *)((unsigned long)(pag) << 14 | ((off) & 0x3FFFU)))

static void copy(volatile unsigned char *d, unsigned src, unsigned n)
{
    do {
        *d++ = PAGE0_BYTE(src);
        src++;
    } while (--n);
}

static void load(volatile unsigned char *can, unsigned objects)
{
    copy(can, 0x061C, 0x10);
    copy(can + 0x10, objects, 0xF0);
    *(volatile unsigned *)can = 0;
}

void _near BL_CAN2_ReloadMailboxCfg_EF00(void)
{
    load((volatile unsigned char *)0xEF00U, 0x062C);
}

void _near BL_CAN2_LoadMailboxCfg_EF00(void)
{
    load((volatile unsigned char *)0xEF00U, 0x062C);
}

void _near BL_CAN2_Init_CommObjects_0xEE00(void)
{
    load((volatile unsigned char *)0xEE00U, 0x071C);
}

void _near BL_CAN2_LoadMailboxCfg_EE00(void)
{
    load((volatile unsigned char *)0xEE00U, 0x071C);
}

/* out: pending bit 0 and bit 1 of the mailbox's flags, its count (cleared),
   its byte 7 */
void CommObj_ReadMailboxStatus(unsigned h, unsigned char *out)
{
    unsigned char *mb = (unsigned char *)W(0xC1AAU) + ((unsigned)(unsigned char)h << 4);

    out[2] = mb[0x0C];
    out[0] = *(unsigned *)(mb + 0x0E) & 1;
    out[1] = *(unsigned *)(mb + 0x0E) >> 1 & 1;
    out[3] = mb[0x07];
    mb[0x0C] = 0;
}

/* the handle's control block: its pending bit cleared when the handle owns it */
void CommObj_ClearPendingFlagByHandle(unsigned h)
{
    unsigned char k = (unsigned char)h;
    unsigned mpag = W(0xC1A8U), moff = W(0xC1A6U);          /* EXTP: offsets wrap in the page */
    unsigned roff = *(const unsigned _huge *)FAR(mpag, moff + 4) + (unsigned)k * 28;
    unsigned rpag = *(const unsigned _huge *)FAR(mpag, moff + 6);
    unsigned char sub = *FAR(rpag, roff + 9);
    unsigned char *blk = (unsigned char *)W(0xC1ACU) + (unsigned)sub * 12;

    if ((blk[0x0B] & 2) && blk[6] == k)
        blk[0x0B] &= 0xFD;
}
