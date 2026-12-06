/*
 * CCP set-up and GET_SEED: CCP_DAQ_Security (the DAQ lists' object
 * pointers at 0E18AH from the 8 descriptors of 10 bytes at 6378H in page
 * 28H, by their CAN object's index, the active mask from them, the
 * security state reset), CCP_Prog_State (the programming state and its 8
 * bytes at 0C512H cleared) and CCP_GetSeed_0x12 (the response object of
 * the command (cmd[2] -> +4) framed 0FAFFH, the request's 8 bytes from
 * cmd + 5 copied to its data at +7, then 0E7FFH; no seed is generated, as
 * in the assembly).
 *
 * All far; their callers read RL4 (GetSeed's 0) or nothing
 * (tools/callers.py). Split from comm_ccp_2.a66 and comm_seed.a66 before
 * their XP1IC masking (EXTR) could be C (compiler issue 45); the rest is
 * in comm_ccp_2.c and comm_seed.c.
 */
#include <c166.h>
#include "zone_syms.h"

void CCP_DAQ_Security(void) __asm__("CCP_DAQ_SECURITY");
void CCP_Prog_State(void) __asm__("CCP_PROG_STATE");
unsigned char CCP_GetSeed_0x12(unsigned char *cmd) __asm__("CCP_GETSEED_0X12");
void Move_xFF_items__from_PTR_R12_to_PTR_R13(unsigned char *dst, const unsigned char *src, unsigned n)
    __asm__("MOVE_XFF_ITEMS__FROM_PTR_R12_TO_PTR_R13");

#define DAQ_OBJ ((unsigned *)0xE16CU)                       /* 15 words */
#define DAQ_PTR ((unsigned *)0xE18AU)
#define DESC 0x6378U                                        /* 0A2378H (DPP1), 10 bytes each */

void CCP_DAQ_Security(void)
{
    unsigned i, d = DESC, mask = 0;

    for (i = 0; i < 0x0F; i++)
        DAQ_OBJ[i] = 0;
    for (i = 0; i < 8; i++) {
        unsigned k = ((*(const unsigned *)(d + 4) - 0xEE10U) & 0xF0) >> 4;

        DAQ_PTR[k] = d;
        d += 10;
        mask |= 1U << k;
    }
    ZS_U16(ccp_daq_active_mask) = mask;
    ZS_U16(ccp_security_state) = 0;
}

void CCP_Prog_State(void)
{
    unsigned char i;

    for (i = 0; i < 8; i++)
        ((unsigned char *)0xC512U)[i] = 0;
    ZS_U16(ccp_prog_state_D798) = 0;
}

unsigned char CCP_GetSeed_0x12(unsigned char *cmd)
{
    volatile unsigned *obj = (volatile unsigned *)*(unsigned *)(*(unsigned *)(cmd + 2) + 4);  /* a CAN message object */

    *obj = 0xFAFF;
    Move_xFF_items__from_PTR_R12_to_PTR_R13((unsigned char *)obj + 7, cmd + 5, 8);
    *obj = 0xE7FF;
    return 0;
}
