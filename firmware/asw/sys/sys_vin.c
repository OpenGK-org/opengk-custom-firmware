/*
 * The immobilizer's VIN block (local identifier 90H): whether the block
 * in page 0 at 3E1DH (17 bytes) is still erased (Check_VIN_Programmed:
 * kwp_lid90_idx 0 and the copy at 0D72EH all FFH, else 4), its write by
 * KWP 3BH (KWP_SID3B_WriteBlock90: up to three writes counted in
 * kwp_lid90_idx, the 17 bytes copied to 0D72EH), and the erased check
 * itself (Is_Block_Erased: 17 bytes at a page and offset all FFH).
 *
 * Is_Block_Erased and KWP_SID3B_WriteBlock90 return a _Bool in USR0, as
 * the assembly did (comm_local.c reads it). All far. Split from
 * sys_programmed.a66, which keeps BL_Set_ExecMagic_Full_2 (it disables
 * the interrupts and enters the bootloader through its vector at 286H).
 */
#include <c166.h>
#include "zone_syms.h"

void Check_VIN_Programmed(void) __asm__("CHECK_VIN_PROGRAMMED");
_Bool KWP_SID3B_WriteBlock90(const unsigned char *src) __asm__("KWP_SID3B_WRITEBLOCK90");
_Bool Is_Block_Erased(unsigned off, unsigned pag) __asm__("IS_BLOCK_ERASED");

#define VIN ((unsigned char *)0xD72EU)                  /* 17 bytes */
#define IDX ZS_U8(kwp_lid90_idx)

_Bool Is_Block_Erased(unsigned off, unsigned pag)
{
    unsigned i;

    for (i = 0; i < 0x11; i++)
        if (*(const unsigned char _far *)_mkfp(off + i, pag) != 0xFF)
            break;
    return i == 0x11;
}

void Check_VIN_Programmed(void)
{
    unsigned i;

    if (!Is_Block_Erased(0x3E1D, 0)) {
        IDX = 4;
        return;
    }
    for (i = 0; i < 0x11; i++)
        VIN[i] = 0xFF;
    IDX = 0;
}

_Bool KWP_SID3B_WriteBlock90(const unsigned char *src)
{
    unsigned i;

    if (IDX >= 3) {
        IDX = 4;
        return 0;
    }
    IDX++;
    for (i = 0; i < 0x11; i++)
        VIN[i] = src[i];
    return 1;
}
