/*
 * The flash path's small parts in the bootloader: the guard stubs the erase
 * and program routines call around a bank (all "allowed"), running the RAM
 * flash driver on an address or a page-0 table of them, the elevated write's
 * parameters, the download's set-up, and 37H RequestTransferExit.
 *
 * The flash driver's parameters: the target (0E7A0H/0E7A2H, linear), the
 * source (0E7A4H, near) and the length (0E7A6H); the driver reports in
 * bl_mode_status_flags bit 8 (done) and bit 7. The download: the programming
 * state (0E7C1H: 2 downloading), its substate (0E7C4H: 1 a program or
 * calibration area, 2 an MTOS image into RAM), the MTOS driver's state
 * (0C18DH), the size left (0E7B2H/0E7B4H).
 *
 * RunDriverOverAddrTable, Download_Setup and ClassifyOpAddrRange (the
 * download's range classified for the MTOS driver) are near (RET), the rest
 * far.
 * The driver routines keep to their own stack frames, so the wrappers don't
 * stack their arguments as the assembly did. Callers read RL4 after the
 * table loop, the set-up and the stubs, nothing else (the R14/R15 that
 * tools/callers.py lists come from the driver's calls through page 0 into
 * the application's hooks, bare RETS).
 */
#include <c166.h>
#include "zone_syms.h"

unsigned char BL_Flash_Guard_Bank9_Pre_RetOk(void) __asm__("BL_FLASH_GUARD_BANK9_PRE_RETOK");
unsigned char BL_Flash_Guard_Bank9_Post_RetOk(void) __asm__("BL_FLASH_GUARD_BANK9_POST_RETOK");
unsigned char BL_Flash_Guard_Bank10_Pre_RetOk(void) __asm__("BL_FLASH_GUARD_BANK10_PRE_RETOK");
unsigned char BL_Flash_Guard_Bank10_Post_RetOk(void) __asm__("BL_FLASH_GUARD_BANK10_POST_RETOK");
unsigned char BL_Flash_GuardStub_RetOk_5(void) __asm__("BL_FLASH_GUARDSTUB_RETOK_5");
unsigned char BL_Flash_GuardStub_RetOk_6(void) __asm__("BL_FLASH_GUARDSTUB_RETOK_6");
unsigned char BL_Flash_GuardStub_RetOk_7(void) __asm__("BL_FLASH_GUARDSTUB_RETOK_7");
unsigned char BL_Flash_GuardStub_RetOk_8(void) __asm__("BL_FLASH_GUARDSTUB_RETOK_8");
void BL_Flash_RunDriverAtAddr(unsigned lo, unsigned hi) __asm__("BL_FLASH_RUNDRIVERATADDR");
void Elevated_Write_Routine_Wrapper(unsigned src, unsigned lo, unsigned hi, unsigned len)
    __asm__("ELEVATED_WRITE_ROUTINE_WRAPPER");
unsigned char _near BL_Flash_RunDriverOverAddrTable(unsigned off, unsigned page, unsigned n)
    __asm__("BL_FLASH_RUNDRIVEROVERADDRTABLE");
unsigned char _near BL_Download_Setup(void) __asm__("BL_DOWNLOAD_SETUP");
void KWP_BL_SID_37_RequestTransferExit(void) __asm__("KWP_BL_SID_37_REQUESTTRANSFEREXIT");
unsigned char _near BL_Flash_ClassifyOpAddrRange(void) __asm__("BL_FLASH_CLASSIFYOPADDRRANGE");

/* elsewhere in the bootloader */
void BL_Flash_RamDriver_CopyExecWipe(void) __asm__("BL_FLASH_RAMDRIVER_COPYEXECWIPE");
void Elevated_Write_Routine(void) __asm__("ELEVATED_WRITE_ROUTINE");
unsigned char _near BL_Transfer_Finalize(void) __asm__("BL_TRANSFER_FINALIZE");

#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define EXEC_LO      W(0xE7A0U)
#define EXEC_HI      W(0xE7A2U)
#define EXEC_SRC     W(0xE7A4U)
#define EXEC_LEN     W(0xE7A6U)
#define PROG_STATE   B(0xE7C1U)
#define DL_SUBSTATE  B(0xE7C4U)
#define MTOS_DRIVER  B(0xC18DU)
#define SIZE_LO      W(0xE7B2U)
#define SIZE_HI      W(0xE7B4U)
#define PROG_SESSION B(0xE7C5U)

unsigned char BL_Flash_Guard_Bank9_Pre_RetOk(void) { return 1; }
unsigned char BL_Flash_Guard_Bank9_Post_RetOk(void) { return 1; }
unsigned char BL_Flash_Guard_Bank10_Pre_RetOk(void) { return 1; }
unsigned char BL_Flash_Guard_Bank10_Post_RetOk(void) { return 1; }
unsigned char BL_Flash_GuardStub_RetOk_5(void) { return 1; }
unsigned char BL_Flash_GuardStub_RetOk_6(void) { return 1; }
unsigned char BL_Flash_GuardStub_RetOk_7(void) { return 1; }
unsigned char BL_Flash_GuardStub_RetOk_8(void) { return 1; }

void BL_Flash_RunDriverAtAddr(unsigned lo, unsigned hi)
{
    EXEC_LO = lo;
    EXEC_HI = hi;
    BL_Flash_RamDriver_CopyExecWipe();
}

void Elevated_Write_Routine_Wrapper(unsigned src, unsigned lo, unsigned hi, unsigned len)
{
    EXEC_LO = lo;
    EXEC_HI = hi;
    EXEC_SRC = src;
    EXEC_LEN = len;
    Elevated_Write_Routine();
}

/* n (a byte) addresses of 4 bytes at page:off (offsets wrapping in the page);
   stops at the first the driver didn't finish (bit 8); 1 when all did */
unsigned char _near BL_Flash_RunDriverOverAddrTable(unsigned off, unsigned page, unsigned n)
{
    unsigned char i = 0, ok = 1;

    while (i < (unsigned char)n && ok) {
        unsigned a = off + ((unsigned)i++ << 2);
        unsigned lo = *(const unsigned _huge *)((unsigned long)page << 14 | (a & 0x3FFFU));
        unsigned hi = *(const unsigned _huge *)((unsigned long)page << 14 | ((a + 2) & 0x3FFFU));

        BL_Flash_RunDriverAtAddr(lo, hi);
        if (!_getbit(bl_mode_status_flags, 8))
            ok = 0;
    }
    return ok;
}

/* 1 when a download starts: into a program or calibration area (substate 1)
   or, with the MTOS driver loaded, into RAM (2) */
unsigned char _near BL_Download_Setup(void)
{
    if (PROG_STATE != 2 || !_getbit(bl_mode_status_flags, 5) || DL_SUBSTATE != 0)
        return 0;
    if (BL_Flash_ClassifyOpAddrRange() == 2) {
        DL_SUBSTATE = 1;
        return 1;
    }
    if (MTOS_DRIVER != 1)
        return 0;
    DL_SUBSTATE = 2;
    return 1;
}

/* answered when the download is complete (nothing left of its size) */
void KWP_BL_SID_37_RequestTransferExit(void)
{
    if (PROG_SESSION != 0 && PROG_SESSION != 5) {
        B(kwp_nrc__addr) = 0x22;
        return;
    }
    if (W(kwp_msg_len__addr) != 1) {
        B(kwp_nrc__addr) = 0x79;
        return;
    }
    if (BL_Transfer_Finalize() != 5 || (SIZE_LO | SIZE_HI) != 0)
        B(kwp_nrc__addr) = 0x22;
    else
        B(kwp_nrc__addr) = 0;
}

/* the download's range (start 0E7B0H:0E7AEH, the bank word with the block
   counter's byte above it; size 0E7B4H:0E7B2H) classified for the MTOS
   driver (mtos_driver_state, also returned): 2 bank 9 below its signature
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
    MTOS_DRIVER = st;
    return MTOS_DRIVER;
}
