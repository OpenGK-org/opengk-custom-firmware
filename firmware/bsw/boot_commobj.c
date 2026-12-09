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
unsigned char CommObj_Tp_BeginSend(unsigned h, unsigned len) __asm__("COMMOBJ_TP_BEGINSEND");
void CommObj_Tp_BuildConsecFrame(unsigned h) __asm__("COMMOBJ_TP_BUILDCONSECFRAME");
void CommObj_Tp_SendFrame(unsigned h, unsigned status) __asm__("COMMOBJ_TP_SENDFRAME");
void CommObj_Tp_TxStateMachine(unsigned i) __asm__("COMMOBJ_TP_TXSTATEMACHINE");
void CommObj_Tp_Dispatch(void) __asm__("COMMOBJ_TP_DISPATCH");
void CommObj_Service_All(void) __asm__("COMMOBJ_SERVICE_ALL");

void CommObj_InitMailboxByHandle(unsigned h) __asm__("COMMOBJ_INITMAILBOXBYHANDLE");
void CommObj_Tp_OnRxFrame(unsigned i) __asm__("COMMOBJ_TP_ONRXFRAME");

/* elsewhere in the bootloader */
void BL_CAN2_Rx_Dispatch(unsigned co, unsigned buf, unsigned *id, unsigned char *dlc) __asm__("BL_CAN2_RX_DISPATCH");
void BL_CAN2_Tx_Dispatch(unsigned co, unsigned len, unsigned data) __asm__("BL_CAN2_TX_DISPATCH");
void BL_CAN2_Poll_Dispatch(unsigned co, unsigned char *out) __asm__("BL_CAN2_POLL_DISPATCH");

typedef void (*fn1)(unsigned);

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

/* the transport's frames, built on the stack and handed to the CAN2
   channel (the mailbox's tag, its index at +0AH into the descriptor's tag
   list, is the channel/object word): a message's first frame (single, or
   the first of several: 10H | length), its consecutive frames (20H | the
   sequence 0-0FH) and a flow control (30H | the status). A record with +8
   = 1 fills a frame to 8 bytes with the descriptor's byte +2. The
   mailbox's +4 is its state (1 single, 2 first sent, 3 consecutive, 6/7
   flow control), +9 the frames sent, +0BH the sequence, +0EH flags. */

static unsigned tag(unsigned char i)
{
    return pw(pw(MGR_PAGE, MGR_OFF + 0x0A), pw(MGR_PAGE, MGR_OFF + 8) + ((unsigned)i << 3));
}

#define FILL pb(MGR_PAGE, MGR_OFF + 2)

/* the message's first frame, from the control block's data (len bytes);
   2 the mailbox busy or the block another handle's, 0 sent */
unsigned char CommObj_Tp_BeginSend(unsigned h, unsigned len)
{
    unsigned char *mbx = (unsigned char *)mailbox(h), f[8], n;
    unsigned roff = rec_off(h), rpage = REC_PAGE;
    unsigned char *cb = ctrlblk(pb(rpage, roff + 9));
    const unsigned char *src;
    int k;

    if (mbx[4] != 0)
        return 2;
    if (!(cb[0x0B] == 0 || ((cb[0x0B] & 2) && cb[6] == (unsigned char)h)))
        return 2;
    cb[0x0B] |= 1;
    cb[6] = (unsigned char)h;
    src = (const unsigned char *)*(unsigned *)cb;
    if (len > 7) {
        f[0] = 0x10 | ((len >> 8) & 0x0F);
        f[1] = (unsigned char)len;
        k = 2;
        n = 8;
        mbx[0x0B] = 0;
        mbx[9] = 0;
        mbx[4] = 2;
        cb[0x0A] = 0;
    } else {
        f[0] = (unsigned char)len;
        k = 1;
        n = (unsigned char)(len + 1);
        mbx[4] = 1;
    }
    *(unsigned *)(cb + 4) = 0;
    *(unsigned *)(cb + 4) += n - k;
    for (; k < n; k++)
        f[k] = *src++;
    if (pb(rpage, roff + 8) == 1 && n < 8)
        for (n = 8; k < n; k++)
            f[k] = FILL;
    *(unsigned *)mbx = pw(rpage, roff + 4);
    ((unsigned *)mbx)[7] &= 0xFFFE;
    ((unsigned *)mbx)[7] |= 0x0002;
    ((unsigned *)mbx)[7] |= 0x0010;
    BL_CAN2_Tx_Dispatch(tag(mbx[0x0A]), n, (unsigned)f);
    return 0;
}

/* the next consecutive frame: up to 7 bytes from the control block's
   position (+4) to the mailbox's length */
void CommObj_Tp_BuildConsecFrame(unsigned h)
{
    unsigned char *mbx = (unsigned char *)mailbox(h), f[8], n = 1;
    unsigned roff = rec_off(h), rpage = REC_PAGE, co = tag(mbx[0x0A]), pos;
    unsigned char i = pb(rpage, roff + 9);
    int k;

    f[0] = 0x20;
    if (++mbx[0x0B] > 0x0F)
        mbx[0x0B] = 0;
    f[0] |= mbx[0x0B];
    pos = *(unsigned *)(ctrlblk(i) + 4);
    for (k = 1; k < 8; k++)
        if (pos < ((unsigned *)mbx)[1]) {
            f[k] = ((const unsigned char *)*(unsigned *)ctrlblk(i))[pos];
            pos++;
            n++;
        } else if (pb(rpage, roff + 8) == 1) {
            f[k] = FILL;
            n = 8;
        }
    *(unsigned *)(ctrlblk(i) + 4) = pos;
    mbx[9]++;
    mbx[4] = 3;
    *(unsigned *)mbx = pw(rpage, roff + 4);
    ((unsigned *)mbx)[7] |= 0x0010;
    BL_CAN2_Tx_Dispatch(co, n, (unsigned)f);
}

/* a flow control (30H | status, then the mailbox's block size and
   separation time) on the partner record's mailbox */
void CommObj_Tp_SendFrame(unsigned h, unsigned status)
{
    unsigned char *mbx = (unsigned char *)mailbox(h), f[8], n = 3, st;
    unsigned roff = rec_off(h), rpage = REC_PAGE;
    unsigned char *pm = (unsigned char *)mailbox(pb(rpage, roff + 1));
    unsigned co = tag(pm[0x0A]);
    int k;

    f[0] = 0x30 | (unsigned char)status;
    f[1] = mbx[5];
    f[2] = mbx[6];
    if (pb(rpage, roff + 8) == 1)
        for (k = 4; k <= 8; k++) {
            f[k - 1] = FILL;
            n = 8;
        }
    st = (unsigned char)status == 0 ? 6 : 7;
    mbx[4] = st;
    pm[4] = st;
    *(unsigned *)mbx = pw(rpage, roff + 4);
    ((unsigned *)pm)[7] |= 0x0010;
    BL_CAN2_Tx_Dispatch(co, n, (unsigned)f);
}

/* the tag list (the descriptor's +8: 8 bytes each, +0 the CAN2 channel
   word, +2 the mailbox) */
static unsigned char tag_mailbox(unsigned i)
{
    return pb(pw(MGR_PAGE, MGR_OFF + 0x0A), pw(MGR_PAGE, MGR_OFF + 8) + 2 + ((unsigned)(unsigned char)i << 3));
}

/* a record's far callback (+10H when sent, +18H on a timeout) */
static void record_callback(unsigned roff, unsigned rpage, unsigned at, unsigned arg)
{
    ((fn1)((unsigned long)pw(rpage, roff + at + 2) << 16 | pw(rpage, roff + at)))(arg);
}

/* a frame of tag i's mailbox went out: by the mailbox's state (page 0's
   jump table at 034AH did it: now 0, the C has its switch) the message
   done (its record's +10H callback, the tag index in R12 as the asm left
   it), the flow control awaited, the next consecutive frame or its
   separation time, or a flow control's end */
void CommObj_Tp_TxStateMachine(unsigned i)
{
    unsigned char m = tag_mailbox(i), *mbx = (unsigned char *)mailbox(m), p;
    unsigned roff = rec_off(m), rpage = REC_PAGE;
    unsigned char *cb;

    switch (mbx[4]) {
    case 1:                             /* a single frame */
        cb = ctrlblk(pb(rpage, roff + 9));
        *(unsigned *)mbx = 0;
        mbx[4] = 0;
        ((unsigned *)mbx)[7] |= 0x0001;
        cb[0x0B] &= 0xFE;
        ((unsigned *)mbx)[7] &= 0xFFFD;
        record_callback(roff, rpage, 0x10, i);
        break;
    case 2:                             /* the first frame: a flow control awaited */
        mbx[4] = 5;
        *(unsigned *)mbx = pw(rpage, roff + 6);
        ((unsigned *)mbx)[7] |= 0x0008;
        break;
    case 3:                             /* a consecutive frame */
        cb = ctrlblk(pb(rpage, roff + 9));
        *(unsigned *)mbx = 0;
        if (*(unsigned *)(cb + 4) < ((unsigned *)mbx)[1]) {
            if (mbx[9] < mbx[5] || mbx[5] == 0) {
                if (mbx[6] != 0) {
                    mbx[4] = 4;
                    *(unsigned *)mbx = mbx[6];
                } else {
                    mbx[4] = 3;
                    CommObj_Tp_BuildConsecFrame(m);
                }
            } else {                    /* the block's end: the next flow control */
                mbx[9] = 0;
                mbx[4] = 5;
                *(unsigned *)mbx = pw(rpage, roff + 6);
            }
        } else {
            mbx[4] = 0;
            ((unsigned *)mbx)[7] |= 0x0001;
            ((unsigned *)mbx)[7] &= 0xFFFD;
            cb[0x0B] &= 0xFE;
            record_callback(roff, rpage, 0x10, i);
        }
        break;
    case 6:                             /* our flow control (go on): the partner waits */
        p = pb(rpage, roff + 1);
        mbx[4] = 0;
        ((unsigned char *)mailbox(p))[4] = 0x0A;
        *mailbox(p) = pw(rpage, rec_off(p) + 6);
        break;
    case 7:                             /* our flow control (overflow): both reset */
        p = pb(rpage, roff + 1);
        CommObj_InitMailboxByHandle(m);
        CommObj_InitMailboxByHandle(p);
        break;
    }
}

/* the mailboxes' timers (+0, a word, counted down to 0 once): on the
   expiry, by the state (page 0's jump table at 0358H did it), the next
   consecutive frame or the message's end with a result (+0CH: 1 no
   answer, 2 no flow control, 3 the partner's, 4 a timeout), the mailbox
   reset and its record's +18H callback called with the handle */
void CommObj_Tp_Dispatch(void)
{
    unsigned char *mb = (unsigned char *)MAILBOXES, r, st = 0xFF, fire = 0;
    unsigned roff = pw(MGR_PAGE, MGR_OFF + 4), rpage = pw(MGR_PAGE, MGR_OFF + 6);
    int h;

    for (h = 0; h < (int)pb(MGR_PAGE, MGR_OFF); h++, mb += 16, roff += 0x1C) {
        unsigned t = *(unsigned *)mb;

        if (t != 0) {
            *(unsigned *)mb = --t;
            if (t == 0) {
                fire = 1;
                st = mb[4];
            }
        }
        if (fire) {
            r = 0;
            switch (st) {
            case 1: case 2: case 3: r = 1; break;
            case 4: CommObj_Tp_BuildConsecFrame((unsigned char)h); break;
            case 5: r = 3; break;
            case 6: case 7: r = 2; break;
            case 10: r = 4; break;
            }
            if (r != 0) {
                CommObj_InitMailboxByHandle((unsigned char)h);
                if (r == 2) {
                    unsigned char *pm = (unsigned char *)mailbox(pb(rpage, roff + 1));

                    pm[4] = 0;
                    ((unsigned *)pm)[7] &= 0xFFEF;
                }
                mb[0x0C] = r;
                record_callback(roff, rpage, 0x18, (unsigned char)h);
            }
        }
        fire = 0;
    }
}

/* each tag's mailbox with a frame under way (+0EH bit 4): the CAN2 channel
   polled, a frame received or sent handled */
void CommObj_Service_All(void)
{
    int i;
    unsigned char st;

    for (i = 0; i < (int)pb(MGR_PAGE, MGR_OFF + 1); i++) {
        unsigned char m = tag_mailbox(i);

        if (!(mailbox(m)[7] & 0x0010))
            continue;
        BL_CAN2_Poll_Dispatch(pw(pw(MGR_PAGE, MGR_OFF + 0x0A), pw(MGR_PAGE, MGR_OFF + 8) + ((unsigned)i << 3)), &st);
        if (st == 0)
            continue;
        if (pb(REC_PAGE, rec_off(m)) == 0)
            CommObj_Tp_OnRxFrame((unsigned char)i);
        else {
            mailbox(m)[7] &= 0xFFEF;
            CommObj_Tp_TxStateMachine((unsigned char)i);
        }
    }
}

/* a mailbox reset: zeroed, then by its record's type a receive one's
   (0) frame state 9, block size and separation time from the record's
   +3/+2, +0EH bit 4 (polled); a send one's (1) tag (+0AH) the first tag
   with this mailbox; its control block's claim (+0BH bit 0, +6 the
   mailbox) dropped if it was this mailbox's */
void CommObj_InitMailboxByHandle(unsigned h)
{
    unsigned char *mbx = (unsigned char *)mailbox(h), *cb, t;
    unsigned roff = rec_off(h), rpage = REC_PAGE;
    int k;

    cb = ctrlblk(pb(rpage, roff + 9));
    for (k = 0; k < 16; k++)
        mbx[k] = 0;
    t = pb(rpage, roff);
    if (t == 0) {
        mbx[4] = 9;
        mbx[5] = pb(rpage, roff + 3);
        mbx[6] = pb(rpage, roff + 2);
        ((unsigned *)mbx)[7] |= 0x0010;
    } else if (t == 1) {
        for (k = 0; k < (int)pb(MGR_PAGE, MGR_OFF + 1); k++)
            if (tag_mailbox(k) == (unsigned char)h) {
                mbx[0x0A] = k;
                break;
            }
    }
    if ((cb[0x0B] & 1) && cb[6] == (unsigned char)h)
        cb[0x0B] &= 0xFE;
}

/* a frame for tag i: read from its CAN2 channel and taken by its protocol
   control information (data byte 0's high nibble): a single frame (0)
   copied whole into the mailbox's control block, a first frame (1)
   claiming the block (a flow control sent back: go on, or 2 overflow), a
   consecutive frame (2) by its sequence number into the block, a flow
   control (3) for the partner's send. The records' callbacks: +10H a
   message received, +14H a first frame, +18H an abort (+0CH the reason:
   5 a sequence, 6/8 a flow control's, 7 a new message); the asm left in
   R12 the handle after a mailbox reset, else whatever the CAN2 read did:
   the C passes the tag index there */
void CommObj_Tp_OnRxFrame(unsigned i)
{
    unsigned char d[8], dlc, m, mid, pci, len, ok = 0, idx = 0, st;
    unsigned long id;
    unsigned mindlc = 2, roff, rpage, k;
    unsigned char *mbx, *cb, *buf;

    m = tag_mailbox(i);
    mbx = (unsigned char *)mailbox(m);
    roff = rec_off(m);
    rpage = REC_PAGE;
    cb = ctrlblk(pb(rpage, roff + 9));
    BL_CAN2_Rx_Dispatch(tag((unsigned char)i), (unsigned)d, (unsigned *)&id, &dlc);
    mid = (unsigned char)((unsigned)id & pw(pw(MGR_PAGE, MGR_OFF + 0x0A), pw(MGR_PAGE, MGR_OFF + 8) + 4 + ((unsigned)(unsigned char)i << 3)));
    pci = d[0] >> 4;
    if (dlc < 2)
        pci = 0xFF;
    else {
        mindlc = 3;
        if (pci != 3 && pb(rpage, roff + 8) == 1 && dlc != 8)
            pci = 0xFF;
    }

    switch (pci) {
    case 0:                             /* a single frame */
        len = d[0] & 0x0F;
        idx = 1;
        if (len > 7 || len == 0)
            return;
        if (mbx[4] != 9) {              /* a message under way: dropped */
            mbx[4] = 9;
            cb[0x0B] &= 0xFE;
            ((unsigned *)mbx)[7] &= 0xFFFD;
            ((unsigned *)mbx)[7] &= 0xFFFE;
            mbx[0x0C] = 7;
            record_callback(roff, rpage, 0x18, i);
        }
        mbx[0x0A] = i;
        *(unsigned *)(cb + 4) = 0;
        mbx[7] = mid;
        if (cb[0x0B] != 0)
            return;
        buf = (unsigned char *)*(unsigned *)cb;
        for (k = 0; (int)k < (int)len; k++)
            *buf++ = d[idx++];
        ((unsigned *)mbx)[1] = len;
        ((unsigned *)mbx)[7] |= 0x0001;
        record_callback(roff, rpage, 0x10, i);
        return;

    case 1:                             /* a first frame */
        if (pb(rpage, roff + 1) != 0xFF && pb(rpage, roff + 1) < pb(MGR_PAGE, MGR_OFF) && dlc == 8) {
            len = d[1];                 /* the asm kept the length's low byte alone */
            idx = 2;
            if (len > 7) {
                if (cb[0x0B] == 0 && mbx[4] == 9) {
                    cb[0x0B] |= 1;
                    cb[6] = m;
                    ok = 1;
                } else if ((cb[0x0B] & 1) && cb[6] == m) {
                    mbx[4] = 9;
                    ok = 1;
                    mbx[0x0C] = 7;
                    ((unsigned *)mbx)[7] &= 0xFFFD;
                    ((unsigned *)mbx)[7] &= 0xFFFE;
                    record_callback(roff, rpage, 0x18, i);
                }
            }
        }
        if (!ok)
            return;
        ((unsigned *)mbx)[7] |= 0x0002;
        ((unsigned *)mbx)[7] &= 0xFFFE;
        mbx[0x0A] = i;
        mbx[7] = mid;
        cb[0x0A] = 0;
        *(unsigned *)(cb + 4) = 0;
        cb[7] = mid;
        mbx[8] = 0;
        cb[8] = i;
        mbx[0x0B] = 1;
        mbx[9] = 0;
        if (len > *(unsigned *)(cb + 2)) {
            CommObj_Tp_SendFrame(m, 2);
            return;
        }
        ((unsigned *)mbx)[1] = len;
        for (k = idx; (int)k < 8; k++)
            ((unsigned char *)*(unsigned *)cb)[(*(unsigned *)(cb + 4))++] = d[k];
        record_callback(roff, rpage, 0x14, i);
        CommObj_Tp_SendFrame(m, 0);
        return;

    case 2:                             /* a consecutive frame */
        if (cb[0x0B] != 0 && (!(cb[0x0B] & 1) || cb[6] != m))
            return;
        if (cb[7] != mid || cb[8] != (unsigned char)i || mbx[8] != 0 || mbx[4] != 0x0A)
            return;
        *(unsigned *)mbx = 0;
        ok = 1;
        if (pb(rpage, roff + 8) != 1) {
            unsigned rem = ((unsigned *)mbx)[1] - *(unsigned *)(cb + 4);

            if (rem <= 7) {
                if (rem > (unsigned)dlc - 1)
                    ok = 0;
            } else if (dlc != 8)
                ok = 0;
        }
        if (!ok)
            return;
        if ((d[0] & 0x0F) != mbx[0x0B]) {   /* out of sequence */
            CommObj_InitMailboxByHandle(m);
            mbx[0x0C] = 5;
            record_callback(roff, rpage, 0x18, m);
            return;
        }
        for (idx = 1; *(unsigned *)(cb + 4) < ((unsigned *)mbx)[1] && idx < 8; idx++)
            if (*(unsigned *)(cb + 4) < *(unsigned *)(cb + 2))
                ((unsigned char *)*(unsigned *)cb)[(*(unsigned *)(cb + 4))++] = d[idx];
            else
                cb[0x0A] = 1;
        if (*(unsigned *)(cb + 4) < ((unsigned *)mbx)[1] && cb[0x0A] == 0) {
            if (++mbx[0x0B] > 0x0F)
                mbx[0x0B] = 0;
            mbx[9]++;
            if (mbx[5] != 0 && mbx[9] == mbx[5]) {
                mbx[9] = 0;
                CommObj_Tp_SendFrame(m, 0);
            } else
                *(unsigned *)mbx = pw(rpage, roff + 6);
            return;
        }
        ((unsigned *)mbx)[7] &= 0xFFFD;
        ((unsigned *)mbx)[7] |= 0x0001;
        cb[0x0B] &= 0xFE;
        mbx[4] = 9;
        record_callback(roff, rpage, 0x10, i);
        return;

    case 3: {                           /* a flow control for the partner's send */
        unsigned char p = pb(rpage, roff + 1), fs, *pm = (unsigned char *)mailbox(p);
        unsigned poff = rec_off(p);

        if (pb(rpage, poff + 8) == 1 && dlc != 8)
            return;
        if (dlc < mindlc || pm[4] != 5)
            return;
        if (!(((unsigned *)pm)[7] & 0x0008) && (mbx[7] != mid || mbx[0x0A] != (unsigned char)i || mbx[8] != 0))
            return;
        fs = d[0] & 0x0F;
        if (((unsigned *)pm)[7] & 0x0008) {     /* the first one: block size, separation time */
            mbx[7] = mid;
            mbx[0x0A] = i;
            mbx[8] = 0;
            pm[5] = d[1];
            st = d[2];
            if (st > 0x7F)
                st = st >= 0xF1 && st <= 0xF9 ? 1 : 0x7F;
            pm[6] = st != 0 ? (unsigned char)((st + 4) / 5 + 1) : 0;
            ((unsigned *)pm)[7] &= 0xFFF7;
        }
        *(unsigned *)pm = 0;
        if (fs == 0) {
            pm[4] = 3;
            CommObj_Tp_BuildConsecFrame(p);
        } else if (fs == 1)
            *(unsigned *)pm = pw(rpage, roff + 6);
        else {
            CommObj_InitMailboxByHandle(p);
            pm[0x0C] = fs == 2 ? 8 : 6;
            record_callback(poff, rpage, 0x18, p);
        }
        return;
    }
    }
}
