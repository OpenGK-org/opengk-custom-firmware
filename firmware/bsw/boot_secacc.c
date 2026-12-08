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
