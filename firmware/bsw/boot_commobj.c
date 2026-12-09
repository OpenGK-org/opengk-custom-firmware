/*
 * The bootloader's communication-object manager (the transport layer's
 * tables): its set-up from a manager descriptor (page:offset, page 0's
 * 3E4H in the bootloader: +0 the mailbox count, +1 the record count, +3 the
 * control block count, +4 the records' page:offset (28 bytes each: +0 the
 * type, +9 the control block), +8 a tag list's, +0CH the control blocks'
 * initial words' (6 bytes each), +10H the mailboxes' base (16 bytes each),
 * +12H the control blocks' (12 bytes each)), and a handle's pending flag.
 * The descriptor's page:offset is kept at 0C1A6H/0C1A8H, the bases at
 * 0C1AAH/0C1ACH.
 *
 * CommObj_InitMailboxByHandle stays in assembly for now: its callers in the
 * transport's receive path call a descriptor's callback right after it with
 * the handle still in R12, which the asm doesn't touch.
 *
 * ?CommObj_Helper1/2 have no caller; their loops' effect is kept.
 *
 * And the transport's segment routines (below).
 *
 * All far; callers read RL4 after the pending flag's set (0 set, 1/2 busy
 * by the record's type) and the segment routines, nothing else.
 */
#include <c166.h>
#include "zone_syms.h"

void CommObj_Manager_Init(unsigned off, unsigned page) __asm__("COMMOBJ_MANAGER_INIT");
unsigned char CommObj_SetPendingByHandle(unsigned h) __asm__("COMMOBJ_SETPENDINGBYHANDLE");
void CommObj_Helper1(void) __asm__("?COMMOBJ_HELPER1");
void CommObj_Helper2(void) __asm__("?COMMOBJ_HELPER2");
unsigned char CommObj_Tp_SetTxData(unsigned h, unsigned ptr, unsigned len) __asm__("COMMOBJ_TP_SETTXDATA");
unsigned char CommObj_Tp_WriteSegment(unsigned h, unsigned off, unsigned len, unsigned ptr, unsigned limit)
    __asm__("COMMOBJ_TP_WRITESEGMENT");
unsigned char CommObj_Tp_Send(unsigned h, unsigned len, unsigned data) __asm__("COMMOBJ_TP_SEND");
unsigned char CommObj_Tp_SubmitSegment(unsigned h, unsigned buf, unsigned lenp, unsigned limit)
    __asm__("COMMOBJ_TP_SUBMITSEGMENT");

/* elsewhere in the bootloader */
void CommObj_InitMailboxByHandle(unsigned h) __asm__("COMMOBJ_INITMAILBOXBYHANDLE");
unsigned char CommObj_Tp_BeginSend(unsigned h, unsigned len) __asm__("COMMOBJ_TP_BEGINSEND");

#define W(a) (*(unsigned *)(a))
#define B(a) (*(unsigned char *)(a))
#define MGR_OFF   W(0xC1A6U)
#define MGR_PAGE  W(0xC1A8U)
#define MAILBOXES W(0xC1AAU)
#define CTRLBLKS  W(0xC1ACU)

static unsigned pw(unsigned page, unsigned off)
{
    return *(const unsigned _huge *)((unsigned long)page << 14 | (off & 0x3FFFU));
}

static unsigned char pb(unsigned page, unsigned off)
{
    return *(const unsigned char _huge *)((unsigned long)page << 14 | (off & 0x3FFFU));
}

void CommObj_Manager_Init(unsigned off, unsigned page)
{
    int i;

    MGR_OFF = off;
    MGR_PAGE = page;
    MAILBOXES = pw(page, off + 0x10);
    CTRLBLKS = pw(page, off + 0x12);
    for (i = 0; i < (int)pb(page, off); i++)
        CommObj_InitMailboxByHandle((unsigned char)i);
    for (i = 0; i < (int)pb(page, off + 3); i++) {
        unsigned char *blk = (unsigned char *)(CTRLBLKS + (unsigned)i * 12);
        unsigned soff = pw(page, off + 0x0C), spage = pw(page, off + 0x0E);

        *(unsigned *)blk = pw(spage, soff + (unsigned)i * 6);
        soff = pw(page, off + 0x0C);
        spage = pw(page, off + 0x0E);
        *(unsigned *)(blk + 2) = pw(spage, soff + 2 + (unsigned)i * 6);
        *(unsigned *)(blk + 4) = 0;
        blk[0x0A] = 0;
        blk[0x0B] = 0;
    }
}

/* the handle's control block free (or set by this handle, its state 1):
   pending (bit 1), the handle stored; else busy */
unsigned char CommObj_SetPendingByHandle(unsigned h)
{
    unsigned roff = pw(MGR_PAGE, MGR_OFF + 4) + (unsigned)(unsigned char)h * 28;
    unsigned rpage = pw(MGR_PAGE, MGR_OFF + 6);
    unsigned char *blk = (unsigned char *)(CTRLBLKS + (unsigned)pb(rpage, roff + 9) * 12);
    unsigned char r = pb(rpage, roff) == 0 ? 1 : 2;

    if (blk[0x0B] == 0 || ((blk[0x0B] & 3) == 1 && blk[6] == (unsigned char)h)) {
        blk[0x0B] |= 2;
        blk[6] = (unsigned char)h;
        r = 0;
    }
    return r;
}

/* the mailboxes initialised again (after an empty walk over the records) */
void CommObj_Helper1(void)
{
    int i;

    for (i = 0; i < (int)pb(MGR_PAGE, MGR_OFF); i++)
        CommObj_InitMailboxByHandle((unsigned char)i);
}

void CommObj_Helper2(void)
{
}

/* the transport's segment routines (CommObj_Tp_*): a record (28 bytes)
   has a type (+0: 0 receive, 1 send) and a control block (+9, 12 bytes:
   +0 the data's pointer, +2 its length, +6 the owning handle, +0BH its
   state); the control block's mode is the descriptor's initial words'
   byte +4 (6 bytes each); a mailbox (16 bytes) holds the length at +2 and
   flags at +0EH. The fifth argument of the segment write is on the user
   stack, as the asm passed it (the C convention's too). */

/* the record and control block of a handle */
static unsigned rec_off(unsigned h)
{
    return pw(MGR_PAGE, MGR_OFF + 4) + (unsigned)(unsigned char)h * 28;
}

#define REC_PAGE pw(MGR_PAGE, MGR_OFF + 6)

static unsigned char *ctrlblk(unsigned char i)
{
    return (unsigned char *)(CTRLBLKS + (unsigned)i * 12);
}

static unsigned char cb_mode(unsigned char i)
{
    return pb(pw(MGR_PAGE, MGR_OFF + 0x0E), pw(MGR_PAGE, MGR_OFF + 0x0C) + 4 + (unsigned)i * 6);
}

static unsigned *mailbox(unsigned h)
{
    return (unsigned *)(MAILBOXES + ((unsigned)(unsigned char)h << 4));
}

/* the data's pointer and length for a send record's control block */
unsigned char CommObj_Tp_SetTxData(unsigned h, unsigned ptr, unsigned len)
{
    unsigned roff = rec_off(h);
    unsigned char i = pb(REC_PAGE, roff + 9), *cb = ctrlblk(i);

    if (cb_mode(i) == 1 && len <= 0x0FFF
        && (cb[0x0B] == 0 || ((cb[0x0B] & 2) && cb[6] == (unsigned char)h))) {
        *(unsigned *)cb = ptr;
        *(unsigned *)(cb + 2) = len;
        return 0;
    }
    return 0xFF;
}

/* a segment between the control block's data and ptr: a receive record's
   data (up to the mailbox's length, at most limit) copied to ptr, or ptr's
   len bytes to a send record's data (off + len within its length; the
   mailbox's length set); 1/2 the block owned by another handle, 0FFH no
   room or no pointer */
unsigned char CommObj_Tp_WriteSegment(unsigned h, unsigned off, unsigned len, unsigned ptr, unsigned limit)
{
    unsigned *mbx = mailbox(h);
    unsigned roff = rec_off(h), rpage = REC_PAGE;
    unsigned char i = pb(rpage, roff + 9), *cb = ctrlblk(i), r = 0, kind;
    const unsigned char *src;
    unsigned char *dst;
    int n = 0;

    if (pb(rpage, roff) == 0) {
        src = (const unsigned char *)*(unsigned *)cb;
        dst = (unsigned char *)ptr;
        kind = 1;
        n = mbx[1] > limit ? limit : mbx[1];
    } else {
        dst = (unsigned char *)*(unsigned *)cb;
        src = (const unsigned char *)ptr;
        kind = 2;
        if (*(unsigned *)(cb + 2) < off + len)
            r = 0xFF;
        else {
            n = len;
            mbx[1] = len;
        }
    }
    if (r != 0)
        return r;
    if (!(cb[0x0B] == 0 || (cb[0x0B] == 2 && cb[6] == (unsigned char)h)))
        return kind;
    if (cb_mode(i) != 0)
        return 0;
    if (src == 0 || dst == 0)
        return 0xFF;
    for (; n > 0; n--)
        *dst++ = *src++;
    return 0;
}

/* a send record's data (len bytes, within its control block's length)
   written and the sending started: in mode 1 with no data pointer, in mode
   0 with one */
unsigned char CommObj_Tp_Send(unsigned h, unsigned len, unsigned data)
{
    unsigned roff = rec_off(h);
    unsigned char i = pb(REC_PAGE, roff + 9), r;

    if ((unsigned char)h >= pb(MGR_PAGE, MGR_OFF) || pb(REC_PAGE, roff) != 1
        || len > *(unsigned *)(ctrlblk(i) + 2))
        return 0xFF;
    if (!((cb_mode(i) == 1 && data == 0) || (cb_mode(i) == 0 && data != 0)))
        return 0xFF;
    mailbox(h)[7] &= 0xFFFE;
    r = CommObj_Tp_WriteSegment((unsigned char)h, 0, len, data, 0);
    if (r != 0)
        return r;
    return CommObj_Tp_BeginSend((unsigned char)h, len);
}

/* a receive record's segment into buf (at most limit bytes), its length
   to *lenp: in mode 1 with no buffer, in mode 0 with one */
unsigned char CommObj_Tp_SubmitSegment(unsigned h, unsigned buf, unsigned lenp, unsigned limit)
{
    unsigned roff = rec_off(h);
    unsigned char i = pb(REC_PAGE, roff + 9), r;
    unsigned *mbx = mailbox(h);

    if ((unsigned char)h >= pb(MGR_PAGE, MGR_OFF) || pb(REC_PAGE, roff) != 0)
        return 0xFF;
    if (!((cb_mode(i) == 1 && buf == 0) || (cb_mode(i) == 0 && buf != 0)))
        return 0xFF;
    r = CommObj_Tp_WriteSegment((unsigned char)h, 0, 0, buf, limit);
    mbx[7] &= 0xFFFE;
    if (r == 0)
        *(unsigned *)lenp = mbx[1];
    return r;
}
