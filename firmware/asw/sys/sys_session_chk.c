/*
 * The programming's checks: Is_Eng_Busy (1 while st_eng_pwr is neither 0
 * (the ignition on, the engine stopped) nor 5 (inhibited)) and
 * Sub32_8 (0 for the linear address 082000H, else 1).
 *
 * Both far, their byte in RL4; comm_cmd01.c calls Is_Eng_Busy and
 * reads only RL4 (Sub32_8 has no caller in the firmware). Split from
 * sys_sub32.a66, which keeps Interp_Scale_Buffer (ADDRSEL2 and the flash
 * write, Phase 4).
 */
#include <c166.h>
#include "zone_syms.h"
#include "asw/sys/sys.h"

unsigned char Sub32_8(unsigned long addr) __asm__("SUB32_8");

unsigned char Is_Eng_Busy(void)
{
    unsigned char st = ZS_U8(st_eng_pwr);

    return st != 0 && st != 5;
}

unsigned char Sub32_8(unsigned long addr)
{
    return addr != 0x82000UL;
}
