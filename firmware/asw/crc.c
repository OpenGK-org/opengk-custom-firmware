/*
 * CRC16 checksum fault handling: the ECU DTCs (80h program, 100h,
 * 200h calibration) by the bits crc_status collects. Replaces crc.a66.
 *
 * The bootloader's handler, through its pointer at 27EH in page 0, runs
 * first (a far call through ___c166_icall, as Push_To_System_Stack did).
 * Reset_Dc2b6_e9a is a pointer-table target; callers read no registers
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"

void Diag_CRC16(void) __asm__("DIAG_CRC16");
void Reset_Dc2b6_e9a(void) __asm__("RESET_DC2B6_E9A");
void DTC_Calc_Activation_MIL(unsigned bit) __asm__("DTC_CALC_ACTIVATION_MIL");

typedef void (*bl_fn)(void);

#define BL_CRC (*(bl_fn const _far *)_mkfp(0x27E, 0))

/* report the DTC of sf bit 'bit': set when (crc_status & mask) == ok */
static void report(unsigned bit, unsigned mask, unsigned ok, unsigned done)
{
    if ((crc_status & mask) == ok)
        ecu_diag_sf_word &= ~bit;
    else
        ecu_diag_sf_word |= bit;
    DTC_Calc_Activation_MIL(bit);
    _putbit((dtc_status_work & (1U << 6)) != 0, lv_ecu_err, 3);
    if (ZS_U8(dtc_ecu_flags) & 0x20)
        ZS_U16(dtc_st_grp_ecu) &= 0xFFF7;
    crc_status &= ~done;
}

void Diag_CRC16(void)
{
    if (!(crc_status & 0x18C6))
        return;
    BL_CRC();
    if (crc_status & 0x2000)
        report(0x0080, 0x4400, 0x0400, 0x2000);
    if (crc_status & 0x0100)
        report(0x0100, 0x0220, 0x0020, 0x0100);
    if (crc_status & 0x0008) {
        ZS_U16(diag_cdc0) = cks_crc_cal;
        report(0x0200, 0x0011, 0x0001, 0x0008);
    }
}

void Reset_Dc2b6_e9a(void)
{
    ZS_U8(g_c2b6) = 0;
    ZS_U8(g_c2b5) = 0;
    ecu_diag_sf_word = 0;
    crc_status |= 0x1084;
}
