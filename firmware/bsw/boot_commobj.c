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
 * All far; callers read RL4 after the pending flag's set (0 set, 1/2 busy
 * by the record's type), nothing else.
 */
#include <c166.h>
#include "zone_syms.h"

void CommObj_Manager_Init(unsigned off, unsigned page) __asm__("COMMOBJ_MANAGER_INIT");
unsigned char CommObj_SetPendingByHandle(unsigned h) __asm__("COMMOBJ_SETPENDINGBYHANDLE");
void CommObj_Helper1(void) __asm__("?COMMOBJ_HELPER1");
void CommObj_Helper2(void) __asm__("?COMMOBJ_HELPER2");

/* elsewhere in the bootloader */
void CommObj_InitMailboxByHandle(unsigned h) __asm__("COMMOBJ_INITMAILBOXBYHANDLE");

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
