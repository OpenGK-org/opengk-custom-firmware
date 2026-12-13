/*
 * The bootloader's KWP memory and identification services: 1AH
 * ReadEcuIdentification (with the record copy it calls), 23H
 * ReadMemoryByAddress, 3DH WriteMemoryByAddress (with its exec-arm path:
 * data format 80H in session 0 or 5 hands the request to the RAM routine
 * through the application's pointers at 0A046AH/0A0476H and page 0's at
 * 286H). Reached through page 0's service tables (and kwp_compression.a66's
 * 23H).
 *
 * The request (kwp_req_ptr) and response (kwp_buf_base) are near pointers.
 * The memory request at 0E7C8H: the request pointer, the length (0E7CAH,
 * 32 bits), the address (0E7CEH, linear), the address's width (0E7D2H), the
 * NRC's address (0E7D6H); BL_Check_Address_Range_Access parses the address
 * and checks the range against a region table, whose page:offset and count
 * the services copy onto their stack (passed as page 3 and the stack's
 * offset in DPP3's page) from page 0 (4C2H for 23H, 4DEH for 3DH) or, while
 * the application runs, from where its pointers say (0A0444H, 0A0448H). 1AH's tables: page 0's at 272H/276H or the
 * application's at 0A044CH/0A0450H, linear addresses; a record table's
 * entries are a length byte, the record's id, its digit bytes.
 *
 * Paged reads wrap their offset in the page as the assembly's EXTP reads do;
 * 3DH's writes go to the linear address (EXTS, carrying into the segment).
 *
 * All far. Callers read nothing they leave in registers.
 */
#include <c166.h>
#include "tables.h"
#include <reg167.h>
#include "zone_syms.h"
#include "kwp_ids.h"
#include "bsw/boot_page.h"

void BL_Append_EcuId_Record(void) __asm__("BL_APPEND_ECUID_RECORD");
void KWP_BL_SID_1A_ReadEcuIdentification(void) __asm__("KWP_BL_SID_1A_READECUIDENTIFICATION");
void KWP_BL_SID_23_ReadMemoryByAddress(void) __asm__("KWP_BL_SID_23_READMEMORYBYADDRESS");
void KWP_BL_SID_3D_WriteMemoryByAddress(void) __asm__("KWP_BL_SID_3D_WRITEMEMORYBYADDRESS");

void BL_Check_Address_Range_Access(unsigned moff, unsigned mpage, unsigned loff, unsigned lpage)
    __asm__("BL_CHECK_ADDRESS_RANGE_ACCESS");

typedef void (*fn0)(void);

#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define FN(lin) (*(const unsigned long _huge *)(lin))
#define HW(lin) (*(const unsigned _huge *)(lin))
#define IN_BOOT _getbit(bl_mode_status_flags, 5)

#define REQ       (*(unsigned char **)kwp_req_ptr__addr)
#define MSG_LEN   W(kwp_msg_len__addr)
#define BUF_BASE  W(kwp_buf_base__addr)
#define BUF_LIMIT W(kwp_buf_limit__addr)
#define NRC       B(kwp_nrc__addr)
#define DST_LO    W(0xE542U)            /* kwp_ecuid_dst: the record's table */
#define DST_HI    W(0xE544U)
#define SRC_LO    W(0xE554U)            /* kwp_ecuid_src: the record */
#define SRC_HI    W(0xE556U)
#define REC_IDX   B(0xE664U)
#define MEM_REQ   W(kwp_range_chk_ptr__addr)
#define LEN_LO    W(bl_mem_len__addr)
#define LEN_HI    W(bl_mem_len_hi__addr)
#define ADDR_LO   W(bl_mem_addr__addr)
#define ADDR_HI   W(bl_mem_addr_hi__addr)
#define ASIZE     B(bl_addr_size__addr)

struct limit {                          /* a region table: page:offset, count */
    unsigned off, page;
    unsigned char n;
};

/* a linear address's page */
static unsigned page_of(unsigned lo, unsigned hi)
{
    return hi << 2 | lo >> 14;
}

/* the record at SRC: its digits' count (the low nibbles of its bytes from
   the third, length - 2 of them, a byte), then as many bytes from where
   the table at DST says for record REC_IDX, after the request */
void BL_Append_EcuId_Record(void)
{
    unsigned char i = 2, n, sum = 0;
    unsigned off, e0, e1, page;

    n = page_byte(SRC_HI, SRC_LO) - 2;
    do {
        sum += page_byte(SRC_HI, SRC_LO + i) & 0x0F;
        i++;
    } while (--n);
    MSG_LEN += sum;
    off = DST_LO + ((unsigned)REC_IDX << 2);
    e0 = page_word(DST_HI, off);
    e1 = page_word(DST_HI, off + 2);
    page = page_of(e0, e1);
    off = e0 & 0x3FFF;
    for (; sum != 0; sum--) {
        REQ++;
        *REQ = page_byte(page, off);
        off++;
    }
}

/* 81H: the identification block up to its FFH; 80H: every record; else
   the record with that id */
void KWP_BL_SID_1A_ReadEcuIdentification(void)
{
    unsigned a0, a1, d0, d1, off, page, dlo, dpage;
    unsigned char opt, idx;

    if (MSG_LEN != 2) {
        NRC = KWP_NRC_0x79_WRONG_LENGTH;
        return;
    }
    opt = *REQ;
    if (IN_BOOT) {
        a0 = HW(0x00272UL);
        a1 = HW(0x00274UL);
        d0 = HW(0x00276UL);
        d1 = HW(0x00278UL);
    } else {
        a0 = HW(app_if_ecuid_tab_0__addr);
        a1 = HW(app_if_ecuid_tab_0__addr + 2);
        d0 = HW(app_if_ecuid_tab_1__addr);
        d1 = HW(app_if_ecuid_tab_1__addr + 2);
    }
    page = page_of(a0, a1);
    off = a0 & 0x3FFF;
    dpage = page_of(d0, d1);
    dlo = d0 & 0x3FFF;
    if (opt == KWP_ECUID_0x81_RAW_TABLE) {
        do {
            REQ++;
            *REQ = page_byte(page, off);
            MSG_LEN++;
            off++;
        } while (*REQ != 0xFF);
    } else {
        for (idx = 0; page_byte(page, off) != 0xFF; idx++) {
            if (opt == KWP_ECUID_0x80_ALL || page_byte(page, off + 1) == opt) {
                SRC_LO = off;
                SRC_HI = page;
                DST_LO = dlo;
                DST_HI = dpage;
                REC_IDX = idx;
                BL_Append_EcuId_Record();
            }
            off += page_byte(page, off);
        }
    }
    NRC = MSG_LEN > 2 ? 0 : KWP_NRC_0x12_SUBFUNCTION_NOT_SUPPORTED;
    REQ = (unsigned char *)BUF_BASE;
}

/* the region table's pointer and count from page 0 (in the bootloader) or
   where the application's pointer (page:offset) says */
static void limit(struct limit *l, unsigned long own, unsigned long app)
{
    if (IN_BOOT) {
        l->off = HW(own);
        l->page = HW(own + 2);
        l->n = *(const unsigned char _huge *)(own + 4);
    } else {
        unsigned off = HW(app), page = HW(app + 2);

        l->off = page_word(page, off);
        l->page = page_word(page, off + 2);
        l->n = page_byte(page, off + 4);
    }
}

static void check(struct limit *l)
{
    BL_Check_Address_Range_Access(0xE7C8U & 0x3FFF, 3, (unsigned)l & 0x3FFF, 3);
}

/* the address (ASIZE bytes) and a length byte: that many bytes into the
   response */
void KWP_BL_SID_23_ReadMemoryByAddress(void)
{
    struct limit l;
    unsigned char *out;
    unsigned off, page;

    if (ASIZE + 2 != MSG_LEN) {
        NRC = KWP_NRC_0x79_WRONG_LENGTH;
        return;
    }
    out = (unsigned char *)BUF_BASE;
    LEN_LO = REQ[ASIZE];
    LEN_HI = 0;
    if ((LEN_LO | LEN_HI) == 0
        || ((unsigned long)(unsigned char)(BUF_LIMIT - 1) < ((unsigned long)LEN_HI << 16 | LEN_LO))) {
        NRC = 0x53;
        return;
    }
    limit(&l, 0x004C2UL, app_if_rd_mem_regions__addr);
    MEM_REQ = (unsigned)REQ;
    check(&l);
    if (NRC != 0) {
        if (NRC == 0x22)
            NRC = 0x52;
        return;
    }
    page = page_of(ADDR_LO, ADDR_HI);
    off = ADDR_LO & 0x3FFF;
    MSG_LEN = LEN_LO + 1;
    while ((LEN_LO | LEN_HI) != 0) {
        *out++ = page_byte(page, off++);
        if (LEN_LO-- == 0)
            LEN_HI--;
    }
}

/* the data format, the address (ASIZE bytes), a length byte, the data:
   written at the address, or (format 80H) handed to the RAM routine */
void KWP_BL_SID_3D_WriteMemoryByAddress(void)
{
    struct limit l;
    unsigned char fmt;
    unsigned long a;

    if (REQ[ASIZE] + 5 != MSG_LEN) {
        NRC = KWP_NRC_0x79_WRONG_LENGTH;
        return;
    }
    MEM_REQ = (unsigned)REQ;
    fmt = REQ[0] & 0xE0;
    LEN_LO = REQ[ASIZE];
    LEN_HI = 0;
    limit(&l, 0x004DEUL, app_if_wr_mem_regions__addr);
    check(&l);
    if (NRC != 0) {
        if (NRC == 0x22)
            NRC = KWP_NRC_0x42_CANT_DOWNLOAD_TO_ADDRESS;
        return;
    }
    REQ += ASIZE + 1;
    B(flash_key_0__addr) = 0x53;
    B(flash_key_1__addr) = 0xAC;
    if (fmt == 0x80) {
        unsigned char s = B(st_eng_pwr__addr);

        if (s == 0 || s == 5) {
            B(flash_key_2__addr) = 0xCA;
            B(flash_key_3__addr) = 0x35;
            W(flash_dst_lo__addr) = ADDR_LO;
            W(flash_dst_hi__addr) = ADDR_HI;
            W(flash_src__addr) = (unsigned)REQ;
            W(flash_len__addr) = LEN_LO;
            IEN = 0;
            ((fn0)FN(app_if_flash_write_pre__addr))();
            ((fn0)FN(0x00286UL))();
            IEN = 1;
            ((fn0)FN(app_if_flash_write_post__addr))();
            if (_getbit(bl_mode_status_flags, 7))
                MSG_LEN = 1;
            else
                NRC = KWP_NRC_0x40_DOWNLOAD_NOT_ACCEPTED;
        } else
            NRC = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
    } else {
        a = (unsigned long)ADDR_HI << 16 | ADDR_LO;
        while ((LEN_LO | LEN_HI) != 0) {
            *(unsigned char _huge *)a++ = *REQ++;
            if (LEN_LO-- == 0)
                LEN_HI--;
        }
        MSG_LEN = 1;
    }
    B(flash_key_3__addr) = 0;
    B(flash_key_2__addr) = 0;
    B(flash_key_1__addr) = 0;
    B(flash_key_0__addr) = 0;
    REQ = (unsigned char *)BUF_BASE;
}

/*
 * The memory request's range check (23H, 3DH): the address (the request's
 * width in bytes, big-endian, kept to 21 bits) against a region table
 * (10-byte records: start, end, security flags at +8). In the region the
 * address falls in, the range must end there, or run on into the regions
 * that follow it without a gap, each allowing the unlocked levels (the
 * byte the request's +0CH points at). NRC (at the request's +0EH): 22H not
 * found or a gap, 33H a level missing, 0 allowed.
 *
 * The request (page:offset, its fields: +0 the request's pointer, +2 the
 * length, +6 the address, 32 bits each, +0AH the width, +0CH/+0EH near
 * pointers) and the limit (page:offset: the table's offset and page, +4
 * the record count, counted down here) are paged. The asm wrote them
 * through DPP0 set to the page, the offsets being below 4000H, and set
 * DPP0 back to 24H.
 */
#define PAGED(page, off) ((unsigned long)(page) << 14 | ((off) & 0x3FFFU))
#define PW(page, off) (*(unsigned _huge *)PAGED(page, off))
#define PB(page, off) (*(unsigned char _huge *)PAGED(page, off))

static unsigned long pl(unsigned page, unsigned off)
{
    return (unsigned long)PW(page, off + 2) << 16 | PW(page, off);
}

static void put_l(unsigned page, unsigned off, unsigned long v)
{
    PW(page, off) = (unsigned)v;
    PW(page, off + 2) = (unsigned)(v >> 16);
}

void BL_Check_Address_Range_Access(unsigned moff, unsigned mpage, unsigned loff, unsigned lpage)
{
    unsigned toff = PW(lpage, loff), tpage = PW(lpage, loff + 2);
    unsigned char n, done = 0;
    unsigned char *nrc = (unsigned char *)PW(mpage, moff + 0x0E);
    unsigned long a, len, end;

#define ADDR    pl(mpage, moff + 6)
#define LEN     pl(mpage, moff + 2)
#define COUNT   PB(lpage, loff + 4)
#define T_START pl(tpage, toff)
#define T_END   pl(tpage, toff + 4)
#define T_FLAGS PB(tpage, toff + 8)
#define N_START pl(tpage, toff + 0x0A)
#define N_END   pl(tpage, toff + 0x0E)
#define N_FLAGS PB(tpage, toff + 0x12)
#define LEVELS  (*(unsigned char *)PW(mpage, moff + 0x0C))

    *nrc = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
    put_l(mpage, moff + 6, 0);
    for (n = PB(mpage, moff + 0x0A); n > 0; n--) {
        unsigned req = PW(mpage, moff);

        put_l(mpage, moff + 6, (ADDR << 8) + *(unsigned char *)req);
        PW(mpage, moff) = req + 1;
    }
    if (LEN == 0)
        return;
    while (COUNT != 0 && !done) {
        put_l(mpage, moff + 6, ADDR & 0x1FFFFFUL);
        a = ADDR;
        if (a < T_START || a > T_END) {
            COUNT--;
            toff += 10;
            continue;
        }
        if (a + LEN - 1 > T_END) {
            /* on into the next regions while they follow without a gap */
            for (;;) {
                if (T_END + 1 != N_START || COUNT == 0)
                    break;
                if ((LEVELS & T_FLAGS & N_FLAGS) == 0) {
                    *nrc = KWP_NRC_0x33_SECURITY_ACCESS_DENIED;
                    COUNT = 0;
                    continue;
                }
                end = ADDR + LEN - 1;
                if (end > N_END) {
                    COUNT--;
                    toff += 10;
                    continue;
                }
                len = N_END - ADDR + 1;
                if (!(LEN > len))
                    *nrc = 0;
                COUNT = 0;
            }
            done = 1;
            continue;
        }
        if (LEN > T_END - a + 1) {
            done = 1;
            continue;
        }
        *nrc = (LEVELS & T_FLAGS) ? 0 : KWP_NRC_0x33_SECURITY_ACCESS_DENIED;
        done = 1;
    }
}
