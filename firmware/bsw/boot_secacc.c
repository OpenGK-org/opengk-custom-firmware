/*
 * The bootloader's SecurityAccess state, the helpers around SID 27H.
 *
 * secacc_unlocked_bits (0E65DH): bit 0 always, bit 1 the Siemens level (MTOS
 * execution, 31 FA), bit 2 the Hyundai level (erase and program, 31 00/01);
 * a level's fuse in page 0 left erased (FFh: 3FBEH Siemens, 3E00H Hyundai)
 * grants it without seed and key. The lockout byte (0E79DH): bit 0 a penalty
 * delay requested, bit 1 it runs, bit 2 it is over (seed requests allowed),
 * bit 3 kept; the delay's count at 0E79AH, in ticks of the main loop's
 * 200-pass counter (and the application's, through page 0 at 202H/206H).
 *
 * All far. Callers read RL4 after the two flag reads and nothing after the
 * others; the R12-R15 that tools/callers.py lists after them are the
 * assumption it makes for the indirect calls further on (rt_callfar_via_r5r4
 * through page 0), each of which sets its own arguments.
 */
#include <c166.h>
#include "zone_syms.h"

void KWP_SecAccess_GrantFromFlashFlags(void) __asm__("KWP_SECACCESS_GRANTFROMFLASHFLAGS");
void KWP_SecAccess_SetPenaltyDelay(unsigned why) __asm__("KWP_SECACCESS_SETPENALTYDELAY");
void KWP_SecAccess_PenaltyTick(void) __asm__("KWP_SECACCESS_PENALTYTICK");
void BL_Toggle_e79d_bit3(void) __asm__("BL_TOGGLE_E79D_BIT3");
void BL_Set_e79d_bit3(void) __asm__("BL_SET_E79D_BIT3");
unsigned char BL_Read_e79d_flag(void) __asm__("BL_READ_E79D_FLAG");
unsigned char KWP_BL_IsCommsUnlocked_e79d_b2(void) __asm__("KWP_BL_ISCOMMSUNLOCKED_E79D_B2");
void KWP_BL_SID_27_SecurityAccess(void) __asm__("KWP_BL_SID_27_SECURITYACCESS");

#define UNLOCKED  ZS_U8(secacc_unlocked_bits)
#define LOCKOUT   (*(unsigned char *)0xE79DU)
#define DELAY     (*(unsigned *)0xE79AU)
#define FUSE(a)   (*(const unsigned char _huge *)(a))     /* page 0 */

void KWP_SecAccess_GrantFromFlashFlags(void)
{
    UNLOCKED = FUSE(0x3FBEUL) == 0xFF ? 3 : 1;
    if (FUSE(0x3E00UL) == 0xFF)
        UNLOCKED |= 4;
}

/* RL12 0 (power-on) or 1 (a failed key): 10 ticks before the next seed; only
   the low byte counts (the application calls it through page 0 at 206H) */
void KWP_SecAccess_SetPenaltyDelay(unsigned why)
{
    if ((unsigned char)why <= 1) {
        DELAY = 10;
        LOCKOUT = 1;
    }
}

void KWP_SecAccess_PenaltyTick(void)
{
    if (LOCKOUT & 4)
        return;
    if (LOCKOUT & 1)
        LOCKOUT = (LOCKOUT & 8) | 2;
    if (DELAY <= 1) {
        DELAY = 0;
        LOCKOUT = (LOCKOUT & 8) | 4;
    } else {
        DELAY--;
    }
}

void BL_Toggle_e79d_bit3(void)
{
    LOCKOUT ^= 8;
}

void BL_Set_e79d_bit3(void)
{
    LOCKOUT |= 8;
}

unsigned char BL_Read_e79d_flag(void)
{
    return (LOCKOUT & 8) != 0;
}

unsigned char KWP_BL_IsCommsUnlocked_e79d_b2(void)
{
    return (LOCKOUT & 4) != 0;
}

/*
 * 27H SecurityAccess: requestSeed (an odd sub-function, the message 2
 * bytes) finds the level whose sub-function page 0's table at 4D0H holds
 * (0 or 1): a level already unlocked answers with a zero seed, else the
 * seed (its length at 4D2H, its linear address at 4C8H + 4 x level) goes
 * out. sendKey (even, the message the seed's length + 2, at least 4)
 * compares the key, stored after the seed, byte by byte: a mismatch counts
 * (0E7C2H; the second sets the penalty delay), a match unlocks the level
 * (secacc_unlocked_bits 2 << level). Refused (37H) while the lockout runs.
 */
#define B(a)      (*(unsigned char *)(a))
#define W(a)      (*(unsigned *)(a))
#define REQ       (*(unsigned char **)kwp_req_ptr__addr)
#define MSG_LEN   W(kwp_msg_len__addr)
#define NRC       B(kwp_nrc__addr)
#define SUBFN     B(0xE766U)
#define SKLEN     B(0xE767U)
#define LEVEL     B(0xE768U)
#define FAILS     B(0xE7C2U)
#define P0B(a)    (*(const unsigned char _huge *)(unsigned long)(a))
#define P0W(a)    (*(const unsigned _huge *)(unsigned long)(a))

/* the level's seed: page:offset from its linear address (page 0's table) */
static unsigned seed_page(void)
{
    unsigned a = (unsigned)LEVEL << 2;

    return P0W(0x04CAUL + a) << 2 | P0W(0x04C8UL + a) >> 14;
}

static unsigned seed_off(void)
{
    return P0W(0x04C8UL + ((unsigned)LEVEL << 2)) & 0x3FFF;
}

static unsigned char pbyte(unsigned page, unsigned off)
{
    return *(const unsigned char _huge *)((unsigned long)page << 14 | (off & 0x3FFFU));
}

void KWP_BL_SID_27_SecurityAccess(void)
{
    unsigned i, page, off;

    if (KWP_BL_IsCommsUnlocked_e79d_b2() == 0) {
        NRC = 0x37;
        return;
    }
    if (*REQ & 1) {                             /* requestSeed */
        if (MSG_LEN != 2) {
            SUBFN = 0xFF;
            NRC = 0x79;
            return;
        }
        SKLEN = 0;
        SUBFN = 0xFF;
        NRC = 0x22;
        LEVEL = 0;
        do {
            if (P0B(0x04D0UL + LEVEL) == *REQ) {
                SUBFN = *REQ;
                if (UNLOCKED & (2U << (LEVEL & 15))) {
                    KWP_SecAccess_GrantFromFlashFlags();
                    UNLOCKED |= (unsigned char)(2U << (LEVEL & 15));
                    REQ[1] = 0;
                    REQ[2] = 0;
                    SUBFN = 0;
                    MSG_LEN = 4;
                } else {
                    SKLEN = P0B(0x04D2UL + LEVEL);
                    MSG_LEN = SKLEN;
                    page = seed_page();
                    off = seed_off();
                    for (i = 0; i < SKLEN; i++)
                        REQ[1 + i] = pbyte(page, off + i);
                    MSG_LEN += 2;
                }
                NRC = 0;
                return;
            }
            LEVEL++;
        } while (LEVEL < 2);
        return;
    }
    if (SKLEN + 2 != MSG_LEN || MSG_LEN < 4) {   /* sendKey */
        NRC = 0x79;
        return;
    }
    if (SUBFN == 0 || (UNLOCKED & (unsigned char)(2U << (LEVEL & 15)))) {
        REQ[1] = 0x34;
        MSG_LEN = 3;
        NRC = 0;
        return;
    }
    if (SUBFN == 0xFF) {
        NRC = 0x22;
        return;
    }
    SUBFN++;
    if (*REQ != SUBFN)
        NRC = 0x33;
    else {
        NRC = 0;
        page = seed_page();
        off = seed_off();
        for (i = 0; i < SKLEN; i++)
            if (pbyte(page, off + SKLEN + i) != REQ[1 + i]) {
                if (FAILS >= 1) {
                    FAILS = 0;
                    KWP_SecAccess_SetPenaltyDelay(1);
                } else
                    FAILS++;
                NRC = 0x35;
                break;
            }
        if (NRC == 0) {
            KWP_SecAccess_GrantFromFlashFlags();
            UNLOCKED |= (unsigned char)(2U << (LEVEL & 15));
            SUBFN = 0;
            REQ[1] = 0x34;
            MSG_LEN = 3;
        }
    }
    SKLEN = 0;
}
