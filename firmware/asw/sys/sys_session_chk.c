/*
 * The programming session's checks: Is_BL_Prog_Session (1 while
 * bl_prog_session_state is neither 0 (running) nor 5 (inhibited)) and
 * Sub32_8 (0 for the linear address 082000H, else 1).
 *
 * Both far, their byte in RL4; comm_cmd01.c calls Is_BL_Prog_Session and
 * reads only RL4 (Sub32_8 has no caller in the firmware). Split from
 * sys_sub32.a66, which keeps Interp_Scale_Buffer (ADDRSEL2 and the flash
 * write, Phase 4).
 */
#include <c166.h>
#include "zone_syms.h"

unsigned char Is_BL_Prog_Session(void) __asm__("IS_BL_PROG_SESSION");
unsigned char Sub32_8(unsigned long addr) __asm__("SUB32_8");

unsigned char Is_BL_Prog_Session(void)
{
    unsigned char st = ZS_U8(bl_prog_session_state);

    return st != 0 && st != 5;
}

unsigned char Sub32_8(unsigned long addr)
{
    return addr != 0x82000UL;
}
