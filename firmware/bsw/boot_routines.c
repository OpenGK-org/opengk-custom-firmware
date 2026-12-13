/*
 * 31H StartRoutineByLocalId and its flash routines: BL_Routine_EraseOrInit
 * (the application's validity marks cleared first: the program zone's header
 * at 0A0000H or the signature at 09FFF0H; then the sectors of page 0's address
 * table erased: 300H, six sectors 0A0000H-0F0000H, the whole application; or
 * 318H, one sector 090000H, the calibration) and the checksum routine (BL_Routine_ComputeChecksum:
 * the redundant blocks, the application's signature at 09FFF0H and the
 * program zone's start checked, the missing signatures written once the
 * checks passed; the result's bits for the tester).
 *
 * The flash writes need the exec magic armed step by step (0E7BCH-0E7BFH:
 * 65H or 53H, 0ACH, 0CAH, 35H), cleared after; bl_mode_status_flags bit 7
 * is the write's result. The 4 bytes written are on the stack, passed as
 * a near pointer (DPP3), as the asm's were.
 *
 * 31H: the routine in the request: 00H the erase of the application
 * (0A0000H-0FFFFFH), 01H of the calibration (090000H-09FFFFH) (the Hyundai level unlocked, the session's preconditions;
 * answered 78H first, run on the next call), 02H the checksum (78H first, the result once the CRCs ran),
 * 03H the checksum's bits in the response, 04H/05H the levels' flags,
 * 0FAH the MTOS loader (the Siemens level). While the application runs,
 * the erase goes through its pointer table (0A045EH) and page 0's 27AH.
 *
 * 31H far; the routines near (CALLA from 31H); callers read RL4 (the
 * erase) or R4.
 */
#include <c166.h>
#include "tables.h"
#include "zone_syms.h"
#include "kwp_ids.h"
#include "bsw/boot.h"

unsigned char _near BL_Routine_EraseOrInit(unsigned which) __asm__("BL_ROUTINE_ERASEORINIT");
unsigned _near BL_Routine_ComputeChecksum(void) __asm__("BL_ROUTINE_COMPUTECHECKSUM");
void KWP_BL_SID_31_StartRoutineByLocalId(void) __asm__("KWP_BL_SID_31_STARTROUTINEBYLOCALID");

typedef void (*fn0)(void);

#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define IN_BOOT _getbit(bl_mode_status_flags, 5)
#define WRITTEN _getbit(bl_mode_status_flags, 7)

#define PROG_STATE  B(0xE7C1U)
#define DL_SUBSTATE B(0xE7C4U)
#define DL_AREA     B(0xC18DU)          /* bl_dl_area: the download range's class */
#define CRC_STATUS  W(crc_status__addr)
#define ARM  B(flash_key_0__addr)
#define ARM1 B(flash_key_1__addr)
#define ARM2 B(flash_key_2__addr)
#define ARM3 B(flash_key_3__addr)
#define FN(lin) (*(const unsigned long _huge *)(lin))
#define REQ       (*(unsigned char **)kwp_req_ptr__addr)
#define MSG_LEN   W(kwp_msg_len__addr)
#define BUF_BASE  W(kwp_buf_base__addr)
#define NRC       B(kwp_nrc__addr)
#define ENG_STATE   B(st_eng_pwr__addr)
#define UNLOCKED  B(secacc_unlocked_bits__addr)
#define KC(n)     _getbit(kwp_comms_flags, n)
#define SET_KC(n) _putbit(1, kwp_comms_flags, n)
#define CLR_KC(n) _putbit(0, kwp_comms_flags, n)

/* which (low byte) 0: the calibration (its signature cleared, the sector
   090000H erased; the download area 2), 1: the application (its header
   cleared, 0A0000H-0F0000H erased; area 1); RL4 the erase's result over the
   address table, 0 refused */
unsigned char _near BL_Routine_EraseOrInit(unsigned which)
{
    unsigned buf[2];
    unsigned char r = 0;

    ARM = 0x65;
    if (PROG_STATE != 2 || !IN_BOOT)
        goto out;
    ARM1 = 0xAC;
    if (DL_SUBSTATE != 0)
        goto out;
    ARM2 = 0xCA;
    BL_Flash_ClassifyOpAddrRange();
    buf[0] = 0;
    buf[1] = 0;
    if ((unsigned char)which == 0 && DL_AREA == 2) {
        ARM3 = 0x35;
        if (BL_check_app_signature_09fff0() == 1) {
            if (BL_Flash_Guard_Bank9_Pre_RetOk() == 0 || BL_Flash_Guard_Bank9_Post_RetOk() == 0)
                goto out;
            BL_Flash_Write_At((unsigned)buf, 0xFFF0, 0x09, 4);
            if (!WRITTEN)
                goto out;
        }
        r = BL_Flash_Erase_Table(0x0318, 0, 1);
    } else if ((unsigned char)which == 1 && DL_AREA == 1) {
        ARM3 = 0x35;
        if (Compare_start_of_PRG_zone_to_hardcoded_values_rets_bool_rl4() == 1) {
            if (BL_Flash_Guard_Bank10_Pre_RetOk() == 0 || BL_Flash_Guard_Bank10_Post_RetOk() == 0)
                goto out;
            BL_Flash_Write_At((unsigned)buf, 0x0000, 0x0A, 4);
            if (!WRITTEN)
                goto out;
        }
        r = BL_Flash_Erase_Table(0x0300, 0, 6);
    }
out:
    ARM = 0;
    ARM1 = 0;
    ARM2 = 0;
    ARM3 = 0;
    return r;
}

/* the result: the redundant blocks' check (low byte), then a bit for each
   check and write (crc_status 9 and 120H, the signature at 09FFF0H and the
   program zone's start: present, written, missing), bit 6 not programming,
   bit 7 all of 1120H */
unsigned _near BL_Routine_ComputeChecksum(void)
{
    unsigned r, buf[2];
    unsigned char s;

    ARM = 0x53;
    ARM1 = 0xAC;
    r = BL_load_verify_redundant_blocks(0xFE00, 0xFCC0);
    if ((CRC_STATUS & 0x09) == 0x09)
        r |= 0x8000;
    s = BL_check_app_signature_09fff0();
    if (s == 2) {
        r |= 0x4000;
        if ((r & 0x8020) == 0x8020) {
            ARM2 = 0xCA;
            ARM3 = 0x35;
            buf[0] = 0x2442;
            buf[1] = 0x9048;
            BL_Flash_Write_At((unsigned)buf, 0xFFF0, 0x09, 4);
            if (WRITTEN)
                r = (r | 0x3000) & 0xBFFF;
            ARM2 = 0;
            ARM3 = 0;
        }
    } else if (s == 1)
        r |= 0x3000;
    if ((CRC_STATUS & 0x120) == 0x120)
        r |= 0x0800;
    s = Compare_start_of_PRG_zone_to_hardcoded_values_rets_bool_rl4();
    if (s == 2) {
        r |= 0x0400;
        if ((r & 0x0800) && !(r & 0x0B)) {
            ARM2 = 0xCA;
            ARM3 = 0x35;
            buf[0] = 0x4890;
            buf[1] = 0x4224;
            BL_Flash_Write_At((unsigned)buf, 0x0000, 0x0A, 4);
            if (WRITTEN)
                r = (r | 0x0300) & 0xFBFF;
            ARM2 = 0;
            ARM3 = 0;
        }
    } else if (s == 1)
        r |= 0x0300;
    if (PROG_STATE != 2)
        r |= 0x0040;
    if ((r & 0x1120) == 0x1120)
        r |= 0x0080;
    ARM = 0;
    ARM1 = 0;
    return r;
}

/* the level unlocked and the session's preconditions */
static int allowed(unsigned char level)
{
    return (UNLOCKED & level) && BL_CheckRoutinePreconditions(B(kwp_session_type_idx__addr), 1, 1) != 0;
}

/* 78H responsePending: the routine runs on the next call */
static void pending(void)
{
    SET_KC(11);
    NRC = KWP_NRC_0x78_RESPONSE_PENDING;
    BUF_BASE += MSG_LEN;
}

void KWP_BL_SID_31_StartRoutineByLocalId(void)
{
    unsigned r;
    unsigned char s;

    if (!((MSG_LEN == 2 && (ENG_STATE == 0 || ENG_STATE == 5)) || KC(11))) {
        NRC = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
        return;
    }
    NRC = 0;
    if (REQ[0] <= 1) {                  /* erase the application or the calibration */
        if (!allowed(4)) {
            NRC = KWP_NRC_0x33_SECURITY_ACCESS_DENIED;
            return;
        }
        if (!KC(11)) {
            pending();
            return;
        }
        if (!IN_BOOT) {
            ((fn0)FN(app_if_bl_entry__addr))();
            if (B(bl_entry_refused__addr) != 0) {
                CLR_KC(11);
                NRC = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
            } else
                ((fn0)FN(0x0027AUL))();
            return;
        }
        CLR_KC(11);
        PROG_STATE = 2;
        if (REQ[0] == KWP_ROUTINE_0x00_ERASE_PROGRAM) {   /* else 01H: the calibration */
            W(0xE7AEU) = 0x0010;        /* 0A0010H, 2 bytes */
            W(0xE7B0U) = 0x0A;
            W(0xE7B2U) = 2;
            W(0xE7B4U) = 0;
            s = BL_Routine_EraseOrInit(1);
        } else {                        /* 01H: the calibration */
            W(0xE7AEU) = 0;             /* 090000H, 2 bytes */
            W(0xE7B0U) = 0x09;
            W(0xE7B2U) = 2;
            W(0xE7B4U) = 0;
            s = BL_Routine_EraseOrInit(0);
        }
        if (s == 0)
            NRC = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
        return;
    }
    switch (REQ[0]) {
    case KWP_ROUTINE_0x02_CHECKSUM:
        if (!allowed(4)) {
            NRC = KWP_NRC_0x33_SECURITY_ACCESS_DENIED;
            return;
        }
        if (KC(11)) {
            if ((CRC_STATUS & 0x108) == 0x108) {
                CLR_KC(11);
                if (!(BL_Routine_ComputeChecksum() & 0x80))
                    NRC = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
            } else
                SET_KC(10);
        } else {
            CRC_STATUS |= 0x84;
            pending();
        }
        return;
    case KWP_ROUTINE_0x03_CHECKSUM_STATUS:          /* the checksum's bits */
        if (!allowed(4)) {
            NRC = KWP_NRC_0x33_SECURITY_ACCESS_DENIED;
            return;
        }
        r = BL_Routine_ComputeChecksum();
        REQ[1] = (unsigned char)(r >> 8);
        REQ[2] = (unsigned char)r;
        MSG_LEN = 4;
        return;
    case KWP_ROUTINE_0x04_CLEAR_FUSE:
        BL_Routine_ProgramLevelFlag(0x3E00, 0);
        return;
    case KWP_ROUTINE_0x05_CLEAR_FUSE_2:
        BL_Routine_ProgramLevelFlag(0x3FBE, 0);
        return;
    case KWP_ROUTINE_0xFA_MTOS_LOADER:
        if (!allowed(2)) {
            NRC = KWP_NRC_0x33_SECURITY_ACCESS_DENIED;
            return;
        }
        if (IN_BOOT || KC(11)) {
            CLR_KC(11);
            s = BL_Routine_VerifyAndRunMTOS();
            if (s == 1)
                NRC = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
            else if (s == 2)
                NRC = KWP_NRC_0x40_DOWNLOAD_NOT_ACCEPTED;
            else
                SET_KC(10);
        } else if (MSG_LEN == 2)
            pending();
        else
            NRC = KWP_NRC_0x12_SUBFUNCTION_NOT_SUPPORTED;
        return;
    default:
        NRC = KWP_NRC_0x12_SUBFUNCTION_NOT_SUPPORTED;
    }
}
