/*
 * The bootloader's KWP download services: 34H RequestDownload (the target
 * and size, the download's set-up), 36H TransferData (a block written
 * through the flash write, the target and remaining size advanced), 3BH
 * WriteDataByLocalId (six fixed records in flash), and SID 31H's routines
 * 04H/05H, which clear a security level's auto-grant byte in page 0.
 *
 * The flash writes go through BL_Flash_Write_At only when the
 * exec words are armed (0E7BCH-0E7BFH: 53H or 65H, 0ACH, 0CAH, 35H), set
 * step by step as the checks pass and cleared after; bl_mode_status_flags
 * bit 7 is the write's result. The download's target (0E7AEH, 32 bits:
 * offset, then bank and the block counter's byte) and remaining size
 * (0E7B2H, 32 bits) are words over the byte variables the request sets.
 *
 * The engine's state (st_eng_pwr) 0 or 5: idle. All far but the transfer's block
 * write (near, CALLA, RL4); callers read nothing else.
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"
#include "kwp_ids.h"
#include "bsw/boot.h"

void KWP_BL_SID_34_RequestDownload(void) __asm__("KWP_BL_SID_34_REQUESTDOWNLOAD");
void KWP_BL_SID_36_TransferData(void) __asm__("KWP_BL_SID_36_TRANSFERDATA");
void KWP_BL_SID_3B_WriteDataByLocalId(void) __asm__("KWP_BL_SID_3B_WRITEDATABYLOCALID");
unsigned char _near BL_Program_TransferBlock(unsigned char *src, unsigned len) __asm__("BL_PROGRAM_TRANSFERBLOCK");

#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define IN_BOOT _getbit(bl_mode_status_flags, 5)
#define WRITTEN _getbit(bl_mode_status_flags, 7)

#define REQ       (*(unsigned char **)kwp_req_ptr__addr)
#define MSG_LEN   W(kwp_msg_len__addr)
#define BUF_LIMIT W(kwp_buf_limit__addr)
#define NRC       B(kwp_nrc__addr)
#define ENG_STATE   B(st_eng_pwr__addr)
#define SESSION_IDX B(kwp_session_type_idx__addr)
#define ASIZE     B(bl_addr_size__addr)
#define PROG_STATE  B(0xE7C1U)
#define DL_SUBSTATE B(0xE7C4U)
#define DL_AREA     B(0xC18DU)          /* bl_dl_area: 1 application, 2 calibration */
#define ADDR_LO   B(0xE7AEU)            /* the target: lo, mid, bank */
#define ADDR_MID  B(0xE7AFU)
#define ADDR_BANK B(0xE7B0U)
#define BLOCK_SEQ B(0xE7B1U)
#define SIZE_LO   B(0xE7B2U)            /* the size: lo, mid, hi */
#define SIZE_MID  B(0xE7B3U)
#define SIZE_HI   B(0xE7B4U)
#define TARGET_W0 W(0xE7AEU)            /* as words */
#define TARGET_W1 W(0xE7B0U)
#define SIZE_W0   W(0xE7B2U)
#define SIZE_W1   W(0xE7B4U)
#define ARM  B(flash_key_0__addr)
#define ARM1 B(flash_key_1__addr)
#define ARM2 B(flash_key_2__addr)
#define ARM3 B(flash_key_3__addr)

/* the engine stopped or idle (st_eng_pwr 0 or 5); not a session check */
static int engine_idle(void)
{
    unsigned char s = ENG_STATE;

    return s == 0 || s == 5;
}

/* the byte at seg:lo from FFH to 00H, in the default session */
void BL_Routine_ProgramLevelFlag(unsigned lo, unsigned seg)
{
    const unsigned char _huge *p = (const unsigned char _huge *)((unsigned long)seg << 16 | lo);

    ARM = 0x65;
    ARM1 = 0xAC;
    if (BL_CheckRoutinePreconditions(SESSION_IDX, 0, 0) == 0)
        NRC = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
    else if (*p != 0) {
        REQ[1] = 0;
        ARM2 = 0xCA;
        ARM3 = 0x35;
        BL_Flash_Write_At((unsigned)REQ + 1, lo, seg, 1);
        if (*p != 0)
            NRC = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
    }
    ARM3 = 0;
    ARM2 = 0;
    ARM1 = 0;
    ARM = 0;
}

/* the format (80H or 00H, the bank in its low bits), a 16-bit address, a
   reserved 0, the 24-bit size */
void KWP_BL_SID_34_RequestDownload(void)
{
    unsigned char *r, fmt;

    if (!engine_idle()) {
        NRC = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
        return;
    }
    if (ASIZE + 5 != MSG_LEN) {
        NRC = KWP_NRC_0x79_WRONG_LENGTH;
        return;
    }
    r = REQ;
    fmt = r[0] & 0xE0;
    if (fmt != 0x80 && fmt != 0) {
        NRC = KWP_NRC_0x41_IMPROPER_DOWNLOAD_TYPE;
        return;
    }
    if (r[3] != 0) {
        NRC = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
        return;
    }
    BLOCK_SEQ = 0;
    ADDR_BANK = r[0] & 0x1F;
    ADDR_MID = r[1];
    ADDR_LO = r[2];
    B(0xE7B5U) = 0;
    SIZE_HI = r[4];
    SIZE_MID = r[5];
    SIZE_LO = r[6];
    if (BL_Download_Setup() == 1) {
        *REQ = (unsigned char)(BUF_LIMIT - 1);
        NRC = 0;
        MSG_LEN = 2;
    } else
        NRC = KWP_NRC_0x40_DOWNLOAD_NOT_ACCEPTED;
}

/* the block at src, len bytes, to the target: 1 written, 2 not (the write
   failed), 3 the target not allowed now, 4 no download, 0 not programming */
unsigned char _near BL_Program_TransferBlock(unsigned char *src, unsigned len)
{
    unsigned char r;

    ARM = 0x53;
    if (PROG_STATE != 2)
        r = 0;
    else {
        ARM1 = 0xAC;
        if (DL_SUBSTATE == 0)
            r = 4;
        else {
            r = 3;
            ARM2 = 0xCA;
            BL_Flash_ClassifyOpAddrRange();
            if (DL_SUBSTATE == 1) {
                if (DL_AREA == 2) {
                    ARM3 = 0x35;
                    r = 2;
                }
            } else if (DL_AREA == 1) {
                ARM3 = 0x35;
                r = 2;
            }
            if (r == 2) {
                unsigned long t, n;

                BL_Flash_Write_At((unsigned)src, TARGET_W0, TARGET_W1, len);
                t = ((unsigned long)TARGET_W1 << 16 | TARGET_W0) + len;
                TARGET_W0 = (unsigned)t;
                TARGET_W1 = (unsigned)(t >> 16);
                n = ((unsigned long)SIZE_W1 << 16 | SIZE_W0) - len;
                SIZE_W0 = (unsigned)n;
                SIZE_W1 = (unsigned)(n >> 16);
                if (WRITTEN)
                    r = 1;
            }
        }
    }
    ARM = 0;
    ARM1 = 0;
    ARM2 = 0;
    ARM3 = 0;
    return r;
}

/* the block (the message less its counter byte), no longer than what remains */
void KWP_BL_SID_36_TransferData(void)
{
    unsigned char r;

    if (!engine_idle()) {
        NRC = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
        return;
    }
    MSG_LEN--;
    if ((unsigned long)MSG_LEN > ((unsigned long)SIZE_W1 << 16 | SIZE_W0)) {
        NRC = KWP_NRC_0x79_WRONG_LENGTH;
        return;
    }
    r = BL_Program_TransferBlock(REQ, MSG_LEN);
    if (r == 1) {
        MSG_LEN = 1;
        NRC = 0;
    } else if (r == 3 || r == 2)
        NRC = KWP_NRC_0x42_CANT_DOWNLOAD_TO_ADDRESS;
    else
        NRC = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
}

/* a record's id, then its bytes: written to its place in flash */
void KWP_BL_SID_3B_WriteDataByLocalId(void)
{
    unsigned char id;
    unsigned want, lo, seg, len;

    if (!IN_BOOT) {
        NRC = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
        goto out;
    }
    ARM = 0x53;
    ARM1 = 0xAC;
    if (!engine_idle()) {
        NRC = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
        goto out;
    }
    ARM2 = 0xCA;
    ARM3 = 0x35;
    id = *REQ++;
    switch (id) {
    case KWP_WLID_0x8A_CAL_TESTER_CODE: want = 0x0C; lo = 0x7FE2; seg = 0x09; len = 0x0A; break;
    case KWP_WLID_0x8B_CAL_PROG_DATE: want = 0x06; lo = 0x7FEC; seg = 0x09; len = 0x04; break;
    case KWP_WLID_0x90_VIN: want = 0x13; lo = 0x008C; seg = 0x0A; len = 0x11; break;
    case KWP_WLID_0x98_TESTER_CODE: want = 0x0C; lo = 0x00A9; seg = 0x0A; len = 0x0A; break;
    case KWP_WLID_0x99_PROG_DATE: want = 0x06; lo = 0x00B3; seg = 0x0A; len = 0x04; break;
    case KWP_WLID_0xFA_SECURITY_KEY: want = 0x06; lo = 0x3E01; seg = 0x00; len = 0x04; break;
    default:
        NRC = KWP_NRC_0x12_SUBFUNCTION_NOT_SUPPORTED;
        goto done;
    }
    if (MSG_LEN == want)
        BL_Flash_Write_At((unsigned)REQ, lo, seg, len);
    else
        NRC = KWP_NRC_0x79_WRONG_LENGTH;
done:
    if (NRC != KWP_NRC_0x12_SUBFUNCTION_NOT_SUPPORTED && NRC != KWP_NRC_0x79_WRONG_LENGTH) {
        if (WRITTEN) {
            MSG_LEN = 2;
            NRC = 0;
        } else
            NRC = KWP_NRC_0x40_DOWNLOAD_NOT_ACCEPTED;
    }
out:
    ARM3 = 0;
    ARM2 = 0;
    ARM1 = 0;
    ARM = 0;
}
