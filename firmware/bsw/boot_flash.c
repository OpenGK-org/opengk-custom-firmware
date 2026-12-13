/*
 * The flash path's small parts in the bootloader: the guard stubs the erase
 * and program routines call around a bank (all "allowed"), the erase of an
 * address or of a page-0 table of them (BL_Flash_Erase_At,
 * BL_Flash_Erase_Table), the write's parameters set (BL_Flash_Write_At), the
 * erase and write routines themselves (BL_Flash_Erase, BL_Flash_Write: page
 * 0's 282H and 286H), the download's set-up, and 37H RequestTransferExit.
 *
 * The flash driver's parameters: the target (flash_dst_lo/hi, linear), the
 * source (flash_src, near) and the length (flash_len); the erase reports in
 * bl_mode_status_flags bit 8 (done), the write in bit 7. The download: the programming
 * state (0E7C1H: 2 downloading), its substate (0E7C4H: 1 into the
 * calibration, 2 into the application), the download range's class
 * (bl_dl_area, 0C18DH; it was named an MTOS driver state), the size left
 * (0E7B2H/0E7B4H).
 *
 * BL_Flash_Erase_Table, Download_Setup and ClassifyOpAddrRange (the
 * download's range classified) are near (RET), the rest
 * far.
 * The driver routines keep to their own stack frames, so the wrappers don't
 * stack their arguments as the assembly did. Callers read RL4 after the
 * table loop, the set-up and the stubs, nothing else (the R14/R15 that
 * tools/callers.py lists come from the driver's calls through page 0 into
 * the application's hooks, bare RETS).
 */
#include <c166.h>
#include "tables.h"
#include <reg167.h>
#include "zone_syms.h"
#include "kwp_ids.h"
#include "bsw/boot.h"
#include "bsw/boot_page.h"

unsigned char BL_Flash_GuardStub_RetOk_5(void) __asm__("BL_FLASH_GUARDSTUB_RETOK_5");
unsigned char BL_Flash_GuardStub_RetOk_6(void) __asm__("BL_FLASH_GUARDSTUB_RETOK_6");
unsigned char BL_Flash_GuardStub_RetOk_7(void) __asm__("BL_FLASH_GUARDSTUB_RETOK_7");
unsigned char BL_Flash_GuardStub_RetOk_8(void) __asm__("BL_FLASH_GUARDSTUB_RETOK_8");
void BL_Flash_Erase_At(unsigned lo, unsigned hi) __asm__("BL_FLASH_ERASE_AT");
void KWP_BL_SID_37_RequestTransferExit(void) __asm__("KWP_BL_SID_37_REQUESTTRANSFEREXIT");

void BL_Flash_Erase(void) __asm__("BL_FLASH_ERASE");
void BL_Flash_Write(void) __asm__("BL_FLASH_WRITE");

#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define DST_LO      W(flash_dst_lo__addr)
#define DST_HI      W(flash_dst_hi__addr)
#define SRC         W(flash_src__addr)
#define LEN         W(flash_len__addr)
#define PROG_STATE   B(0xE7C1U)
#define DL_SUBSTATE  B(0xE7C4U)
#define DL_AREA      B(0xC18DU)         /* bl_dl_area */
#define SIZE_LO      W(0xE7B2U)
#define SIZE_HI      W(0xE7B4U)
#define ENG_STATE    B(st_eng_pwr__addr)         /* 0 or 5: the engine stopped or idle */

unsigned char BL_Flash_Guard_Bank9_Pre_RetOk(void) { return 1; }
unsigned char BL_Flash_Guard_Bank9_Post_RetOk(void) { return 1; }
unsigned char BL_Flash_Guard_Bank10_Pre_RetOk(void) { return 1; }
unsigned char BL_Flash_Guard_Bank10_Post_RetOk(void) { return 1; }
unsigned char BL_Flash_GuardStub_RetOk_5(void) { return 1; }
unsigned char BL_Flash_GuardStub_RetOk_6(void) { return 1; }
unsigned char BL_Flash_GuardStub_RetOk_7(void) { return 1; }
unsigned char BL_Flash_GuardStub_RetOk_8(void) { return 1; }

void BL_Flash_Erase_At(unsigned lo, unsigned hi)
{
    DST_LO = lo;
    DST_HI = hi;
    BL_Flash_Erase();
}

void BL_Flash_Write_At(unsigned src, unsigned lo, unsigned hi, unsigned len)
{
    DST_LO = lo;
    DST_HI = hi;
    SRC = src;
    LEN = len;
    BL_Flash_Write();
}

/* n (a byte) addresses of 4 bytes at page:off (offsets wrapping in the page);
   stops at the first the driver didn't finish (bit 8); 1 when all did */
unsigned char _near BL_Flash_Erase_Table(unsigned off, unsigned page, unsigned n)
{
    unsigned char i = 0, ok = 1;

    while (i < (unsigned char)n && ok) {
        unsigned a = off + ((unsigned)i++ << 2);
        unsigned lo = page_word(page, a);
        unsigned hi = page_word(page, a + 2);

        BL_Flash_Erase_At(lo, hi);
        if (!_getbit(bl_mode_status_flags, 8))
            ok = 0;
    }
    return ok;
}

/* 1 when a download starts: into the calibration (substate 1) or the
   application (substate 2); 0 for any other range */
unsigned char _near BL_Download_Setup(void)
{
    if (PROG_STATE != 2 || !_getbit(bl_mode_status_flags, 5) || DL_SUBSTATE != 0)
        return 0;
    if (BL_Flash_ClassifyOpAddrRange() == 2) {
        DL_SUBSTATE = 1;
        return 1;
    }
    if (DL_AREA != 1)
        return 0;
    DL_SUBSTATE = 2;
    return 1;
}

/* answered when the download is complete (nothing left of its size) */
void KWP_BL_SID_37_RequestTransferExit(void)
{
    if (ENG_STATE != 0 && ENG_STATE != 5) {
        B(kwp_nrc__addr) = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
        return;
    }
    if (W(kwp_msg_len__addr) != 1) {
        B(kwp_nrc__addr) = KWP_NRC_0x79_WRONG_LENGTH;
        return;
    }
    if (BL_Transfer_Finalize() != 5 || (SIZE_LO | SIZE_HI) != 0)
        B(kwp_nrc__addr) = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
    else
        B(kwp_nrc__addr) = 0;
}

/* the download's range (start 0E7B0H:0E7AEH, the bank word with the block
   counter's byte above it; size 0E7B4H:0E7B2H) classified (bl_dl_area, also
   returned): 2 the calibration below its signature
   (09FFF0H), 1 from 0A0010H to 0FFFFFH unless it ends in a protected spot,
   3 page 0's 3E00H-3FFFH, 0 the signatures (09FFF0H-09FFFFH,
   0A0000H-0A000FH) or anything else */
unsigned char _near BL_Flash_ClassifyOpAddrRange(void)
{
    unsigned long s = (unsigned long)W(0xE7B0U) << 16 | W(0xE7AEU);
    unsigned long e = s + ((unsigned long)W(0xE7B4U) << 16 | W(0xE7B2U)) - 1;
    unsigned char st;

    if (s >= 0xA0000UL && s <= 0xA000FUL)
        st = 0;
    else if (s >= 0x9FFF0UL && s <= 0x9FFFFUL)
        st = 0;
    else if (s >= 0x90000UL && s <= 0x9FFEFUL)
        st = e <= 0x9FFEFUL ? 2 : 0;
    else if (s >= 0xA0010UL && s <= 0xFFFFFUL) {
        if ((e >= 0xA0000UL && e <= 0xA000FUL) || (e >= 0x9FFF0UL && e <= 0x9FFFFUL)
            || (e >= 0x90000UL && e <= 0x9FFEFUL))
            st = 0;
        else if (s >= 0xA0000UL || e <= 0xA000FUL)
            st = 1;
        else
            st = 0;
    } else if (s >= 0x3E00UL && s <= 0x3FFFUL)
        st = e <= 0x3FFFUL ? 3 : 0;
    else
        st = 0;
    DL_AREA = st;
    return DL_AREA;
}

/* the RAM flash driver: its images in the bootloader (seg 8), the program
   routine's and the erase routine's run at 0C000H, their common tail at
   0C160H; around the call the application's hooks (page 0's pointers at
   0A0462H and 0A0466H, when the application calls: bl_mode_status_flags
   bit 5 clear) */
extern const unsigned char _huge IMG_PROGRAM[] __asm__("BL_FLASHDRIVER_RAMIMAGE_PROGRAM");
extern const unsigned char _huge IMG_ERASE[] __asm__("BL_FLASHDRIVER_RAMIMAGE_ERASE");
extern const unsigned char _huge IMG_RETS[] __asm__("BL_FLASHDRIVER_RAMIMAGE_RETS");
extern const unsigned char _huge IMG_END[] __asm__("BL_FLASHDRIVER_RAMIMAGE_END");

typedef void (*fn0)(void);
#define FN(lin) (*(const unsigned long _huge *)(lin))
#define ARM_MAGIC   B(flash_key_0__addr)
#define MAGIC_B1    B(flash_key_1__addr)
#define MAGIC_B2    B(flash_key_2__addr)
#define MAGIC_B3    B(flash_key_3__addr)
#define DRV_RAM     ((unsigned char *)0xC000U)
#define TAIL_RAM    ((unsigned char *)0xC160U)

/* armed by the caller: 53H ('S', a write) or 65H ('e', an erase), then
   0ACH or 96H (an erase that starts the ADC), 0CAH, 35H */
static int armed(void)
{
    return (ARM_MAGIC == 0x53 || ARM_MAGIC == 0x65) && (MAGIC_B1 == 0xAC || MAGIC_B1 == 0x96)
        && MAGIC_B2 == 0xCA && MAGIC_B3 == 0x35;
}

/* an image copied to RAM, the tail after it, the driver run, both wiped */
static void run_driver(const unsigned char _huge *img, unsigned n)
{
    unsigned k, t = (unsigned)(IMG_END - IMG_RETS);

    WDTCON = 0xCD01;
    _srvwdt();
    for (k = 0; k < n; k++)
        DRV_RAM[k] = img[k];
    W(0xE7ACU) = 0xFFFF;                /* bl_tail_period: the tail (a RETS) all but never */
    for (k = 0; k < t; k++)
        TAIL_RAM[k] = IMG_RETS[k];
    if (!_getbit(bl_mode_status_flags, 5))
        ((fn0)FN(app_if_flash_hook_pre__addr))();
    WDTCON = 0xCD01;
    _srvwdt();
    /* the erase routine doesn't save R9 (the asm callers saved R6-R9) */
    __asm__ volatile("CALLS 0, 0C000H" ::: "r1", "r2", "r3", "r4", "r5", "r9", "r10", "r11", "r12", "r13",
                     "r14", "r15", "memory");
    if (!_getbit(bl_mode_status_flags, 5))
        ((fn0)FN(app_if_flash_hook_post__addr))();
    for (k = 0; k < t; k++)
        TAIL_RAM[k] = 0;
    for (k = 0; k < n; k++)
        DRV_RAM[k] = 0;
}

/* the erase routine run on the target (moved up by 100000H first: the
   flash's mirror); bit 8 cleared for the driver to set. An erase armed with
   96H starts the ADC (0C178H, 0C18CH as the ADC's set-up does) */
void BL_Flash_Erase(void)
{
    _putbit(0, bl_mode_status_flags, 8);
    DST_HI += 0x10;                    /* the target's mirror: +100000H */
    if (!armed() || (unsigned)(IMG_RETS - IMG_ERASE) > 0x160)
        return;
    if (MAGIC_B1 == 0x96) {
        W(0xC178U) = 0;
        B(0xC18CU) = 8;
        ADCON = 0x81;
        ADCON |= 0x80;
    }
    run_driver(IMG_ERASE, (unsigned)(IMG_RETS - IMG_ERASE));
}

/* the program routine run on the target: only on blank flash (a write armed
   with 53H checks the target's bytes up to the first not 0FFH), the length
   0 otherwise; bit 7 set when there is nothing to write, bit 10 an odd end,
   bit 9 an odd start (the write starts a byte early, one byte longer, and
   the length is one shorter after) */
void BL_Flash_Write(void)
{
    unsigned char b;

    _putbit(0, bl_mode_status_flags, 7);
    if (!armed()) {
        LEN = 0;
        return;
    }
    if (LEN == 0) {
        _putbit(1, bl_mode_status_flags, 7);
        return;
    }
    if ((unsigned)(IMG_ERASE - IMG_PROGRAM) > 0x160) {
        LEN = 0;
        return;
    }
    b = 0xFF;
    if (ARM_MAGIC == 0x53) {
        unsigned long a = (unsigned long)DST_HI << 16 | DST_LO;
        unsigned k = 0;

        do {
            b = *(const unsigned char _huge *)a++;
            k++;
        } while (k < LEN && b == 0xFF);
    }
    DST_HI += 0x10;                    /* the target's mirror: +100000H */
    if (b != 0xFF) {
        LEN = 0;
        return;
    }
    _putbit((DST_LO + LEN) & 1, bl_mode_status_flags, 10);
    if (DST_LO & 1) {                  /* odd: no borrow into the high word */
        _putbit(1, bl_mode_status_flags, 9);
        LEN++;
        SRC--;
        DST_LO--;
        b = 1;
    } else
        _putbit(0, bl_mode_status_flags, 9);
    run_driver(IMG_PROGRAM, (unsigned)(IMG_ERASE - IMG_PROGRAM));
    if (b == 1 && LEN != 0)
        LEN--;
}
