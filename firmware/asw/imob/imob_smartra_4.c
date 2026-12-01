/*
 * SMARTRA immobiliser: wipe the learnt keys, save the key data to the NVM
 * block (three copies of the 36h bytes at 0CA08H, at 102H, 138H and 16EH
 * of the block at page offset diag_f890, page diag_f892). Replaces
 * imob_smartra_4.a66. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"

void SMARTRA_disable(void) __asm__("SMARTRA_DISABLE");
void SMARTRA_Save_data_to_EEPROM(void) __asm__("SMARTRA_SAVE_DATA_TO_EEPROM");
void Elevated_Write_Routine_prg_zone_wrapper(unsigned lo, unsigned hi, unsigned src, unsigned n)
    __asm__("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER");

#define KEYS ((unsigned char *)0xCA0CU)     /* 4 keys of 4 bytes */

void SMARTRA_disable(void)
{
    unsigned i, j;

    imob_data_ctl_key_nr_learn_imob = 0;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            KEYS[i * 4 + j] = 0xFF;
    ZS_U16(key_imob_1) = 0xFFFF;
    ZS_U16(imob_ca50) = 0xFFFF;
    ZS_U16(key_imob_2) = 0xFFFF;
    ZS_U16(imob_ca54) = 0xFFFF;
    ZS_U16(key_imob_3) = 0xFFFF;
    ZS_U16(imob_ca58) = 0xFFFF;
    ZS_U16(key_imob_4) = 0xFFFF;
    ZS_U16(imob_ca5c) = 0xFFFF;
}

/* the block's word k as a linear address, as the assembly builds it */
static void save(unsigned k)
{
    unsigned pag = ZS_U16(diag_f892);

    Elevated_Write_Routine_prg_zone_wrapper((ZS_U16(diag_f890) + k) | pag << 14, pag >> 2, 0xCA08,
                                            0x36);
}

void SMARTRA_Save_data_to_EEPROM(void)
{
    if (!(lv_conf_mis & (1U << 8)))
        return;
    ZS_U8(ctr_dflt_imob_1) = ZS_U8(ctr_imob_nvm_1);
    ZS_U8(ctr_dflt_imob_2) = ZS_U8(ctr_imob_nvm_2);
    ZS_U8(key_nr_learn_dflt_imob) = imob_data_ctl_key_nr_learn_imob;
    ZS_U16(bw_imob_dflt) = imob_bw & 0x0E00;
    save(0x102);
    save(0x138);
    save(0x16E);
}
