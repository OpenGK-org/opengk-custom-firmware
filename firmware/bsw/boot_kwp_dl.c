/*
 * The bootloader's KWP download services: 34H RequestDownload (the target
 * and size, the download's set-up), 36H TransferData (a block written
 * through the elevated write, the target and remaining size advanced), 3BH
 * WriteDataByLocalId (six fixed records in flash), and SID 31H's routines
 * 04H/05H, which clear a security level's auto-grant byte in page 0.
 *
 * The flash writes go through Elevated_Write_Routine_Wrapper only when the
 * exec words are armed (0E7BCH-0E7BFH: 53H or 65H, 0ACH, 0CAH, 35H), set
 * step by step as the checks pass and cleared after; bl_mode_status_flags
 * bit 7 is the write's result. The download's target (0E7AEH, 32 bits:
 * offset, then bank and the block counter's byte) and remaining size
 * (0E7B2H, 32 bits) are words over the byte variables the request sets.
 *
 * Sessions: bl_prog_session_state 0 or 5. All far but the transfer's block
 * write (near, CALLA, RL4); callers read nothing else.
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"

void BL_Routine_ProgramLevelFlag(unsigned lo, unsigned seg) __asm__("BL_ROUTINE_PROGRAMLEVELFLAG");
void KWP_BL_SID_34_RequestDownload(void) __asm__("KWP_BL_SID_34_REQUESTDOWNLOAD");
void KWP_BL_SID_36_TransferData(void) __asm__("KWP_BL_SID_36_TRANSFERDATA");
void KWP_BL_SID_3B_WriteDataByLocalId(void) __asm__("KWP_BL_SID_3B_WRITEDATABYLOCALID");
unsigned char _near BL_Program_TransferBlock(unsigned char *src, unsigned len) __asm__("BL_PROGRAM_TRANSFERBLOCK");

/* elsewhere in the bootloader */
void Elevated_Write_Routine_Wrapper(unsigned src, unsigned lo, unsigned hi, unsigned len)
    __asm__("ELEVATED_WRITE_ROUTINE_WRAPPER");
unsigned char BL_CheckRoutinePreconditions(unsigned idx, unsigned p2, unsigned p3)
    __asm__("BL_CHECKROUTINEPRECONDITIONS");
unsigned char _near BL_Download_Setup(void) __asm__("BL_DOWNLOAD_SETUP");
unsigned char _near BL_Flash_ClassifyOpAddrRange(void) __asm__("BL_FLASH_CLASSIFYOPADDRRANGE");

#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define IN_BOOT _getbit(bl_mode_status_flags, 5)
#define WRITTEN _getbit(bl_mode_status_flags, 7)

#define REQ       (*(unsigned char **)kwp_req_ptr__addr)
#define MSG_LEN   W(kwp_msg_len__addr)
#define BUF_LIMIT W(kwp_buf_limit__addr)
#define NRC       B(kwp_nrc__addr)
#define SESSION   B(bl_prog_session_state__addr)
#define SESSION_IDX B(0xE65CU)          /* kwp_session_type_idx */
#define ASIZE     B(0xE7D2U)
#define PROG_STATE  B(0xE7C1U)
#define DL_SUBSTATE B(0xE7C4U)
#define MTOS_STATE  B(0xC18DU)          /* mtos_driver_state */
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
#define ARM  B(bl_exec_arm_magic__addr)
#define ARM1 B(bl_exec_magic_b1__addr)
#define ARM2 B(bl_exec_magic_b2__addr)
#define ARM3 B(bl_exec_magic_b3__addr)

static int prog_session(void)
{
    unsigned char s = SESSION;

    return s == 0 || s == 5;
}

/* the byte at seg:lo from FFH to 00H, in the default session */
void BL_Routine_ProgramLevelFlag(unsigned lo, unsigned seg)
{
    const unsigned char _huge *p = (const unsigned char _huge *)((unsigned long)seg << 16 | lo);

    ARM = 0x65;
    ARM1 = 0xAC;
    if (BL_CheckRoutinePreconditions(SESSION_IDX, 0, 0) == 0)
        NRC = 0x22;
    else if (*p != 0) {
        REQ[1] = 0;
        ARM2 = 0xCA;
        ARM3 = 0x35;
        Elevated_Write_Routine_Wrapper((unsigned)REQ + 1, lo, seg, 1);
        if (*p != 0)
            NRC = 0x22;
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

    if (!prog_session()) {
        NRC = 0x22;
        return;
    }
    if (ASIZE + 5 != MSG_LEN) {
        NRC = 0x79;
        return;
    }
    r = REQ;
    fmt = r[0] & 0xE0;
    if (fmt != 0x80 && fmt != 0) {
        NRC = 0x41;
        return;
    }
    if (r[3] != 0) {
        NRC = 0x22;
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
        NRC = 0x40;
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
                if (MTOS_STATE == 2) {
                    ARM3 = 0x35;
                    r = 2;
                }
            } else if (MTOS_STATE == 1) {
                ARM3 = 0x35;
                r = 2;
            }
            if (r == 2) {
                unsigned long t, n;

                Elevated_Write_Routine_Wrapper((unsigned)src, TARGET_W0, TARGET_W1, len);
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

    if (!prog_session()) {
        NRC = 0x22;
        return;
    }
    MSG_LEN--;
    if ((unsigned long)MSG_LEN > ((unsigned long)SIZE_W1 << 16 | SIZE_W0)) {
        NRC = 0x79;
        return;
    }
    r = BL_Program_TransferBlock(REQ, MSG_LEN);
    if (r == 1) {
        MSG_LEN = 1;
        NRC = 0;
    } else if (r == 3 || r == 2)
        NRC = 0x42;
    else
        NRC = 0x22;
}

/* a record's id, then its bytes: written to its place in flash */
void KWP_BL_SID_3B_WriteDataByLocalId(void)
{
    unsigned char id;
    unsigned want, lo, seg, len;

    if (!IN_BOOT) {
        NRC = 0x22;
        goto out;
    }
    ARM = 0x53;
    ARM1 = 0xAC;
    if (!prog_session()) {
        NRC = 0x22;
        goto out;
    }
    ARM2 = 0xCA;
    ARM3 = 0x35;
    id = *REQ++;
    switch (id) {
    case 0x8A: want = 0x0C; lo = 0x7FE2; seg = 0x09; len = 0x0A; break;
    case 0x8B: want = 0x06; lo = 0x7FEC; seg = 0x09; len = 0x04; break;
    case 0x90: want = 0x13; lo = 0x008C; seg = 0x0A; len = 0x11; break;
    case 0x98: want = 0x0C; lo = 0x00A9; seg = 0x0A; len = 0x0A; break;
    case 0x99: want = 0x06; lo = 0x00B3; seg = 0x0A; len = 0x04; break;
    case 0xFA: want = 0x06; lo = 0x3E01; seg = 0x00; len = 0x04; break;
    default:
        NRC = 0x12;
        goto done;
    }
    if (MSG_LEN == want)
        Elevated_Write_Routine_Wrapper((unsigned)REQ, lo, seg, len);
    else
        NRC = 0x79;
done:
    if (NRC != 0x12 && NRC != 0x79) {
        if (WRITTEN) {
            MSG_LEN = 2;
            NRC = 0;
        } else
            NRC = 0x40;
    }
out:
    ARM3 = 0;
    ARM2 = 0;
    ARM1 = 0;
    ARM = 0;
}
