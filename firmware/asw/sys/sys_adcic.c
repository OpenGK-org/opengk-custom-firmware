/*
 * The ADC's and a few outputs' set-up and resets: Set_lv_err_com_resp_imob
 * (the MAF linearisation table's address 1B8AH and its page (DPP0's) for
 * the measurement, its averaging set up, the ADC's results read and
 * dropped (ADDAT, ADDAT2 twice), then each of the 16 channels converted
 * once into 0FA6AH, waiting up to 2EH T1 counts for each, channel 0CH next
 * and ADCIC 7AH), Reset_ADCIC_4da (ADCIC and ADCON cleared, twice as in the
 * assembly), Reset_P3_4f0 (P2.10 a low input, P3.12 a high open-drain
 * output, P2.9 a low push-pull output, CC10's interrupt 47H and its mode)
 * and Reset_CC10IC_514 (CC10 and CC17 off).
 *
 * Under EXTR the assembly's register-form operands are the ESFRs at the
 * same short address: `EXTR #1 / MOV maf_raw, ADDAT` reads ADDAT2, and
 * `EXTR #1 / BSET DP3.0CH` sets ODP3.12 (the BSET DP3.0CH after it DP3's).
 * The two unlabeled, unreachable fragments after Reset_CC10IC_514 (CC22's
 * set-up and reset) are gone.
 *
 * All far; callers read nothing they leave (tools/callers.py;
 * FuelPump_Out_Init's caller passes R13-R15 on to the bootloader:
 * Reset_ADCIC_4da leaves them alone, the test checks it). Replaces
 * sys_adcic.a66, whose section was fixed at 0A3424H in the page-28H block
 * although only far calls by name reach it: it moves to region A.
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"

void Set_lv_err_com_resp_imob(void) __asm__("SET_LV_ERR_COM_RESP_IMOB");
void Reset_ADCIC_4da(void) __asm__("RESET_ADCIC_4DA");
void Reset_P3_4f0(void) __asm__("RESET_P3_4F0");
void Reset_CC10IC_514(void) __asm__("RESET_CC10IC_514");

#define U8 ZS_U8
#define U16 ZS_U16
#define TST(w, n) (((w) & (1U << (n))) != 0)
#define MAF_LIN_TAB 0x1B8AU                         /* the table's near address (DPP0: page 24H) */
#define ADC_RES ((unsigned *)0xFA6AU)               /* the 16 channels' results */

void Set_lv_err_com_resp_imob(void)
{
    unsigned ch;

    U16(p_maf_lin_tab) = MAF_LIN_TAB & 0x3FFF;
    U16(imob_fa8c) = DPP0;                           /* the DPP of MAF_LIN_TAB >> 14, 0 */
    _putbit(0, can_fd58, 14);
    U8(ctr_maf_rng) = 3;
    _putbit(0, can_fd58, 13);
    U8(div_maf_avg2) = 8;
    U16(maf_avg_acc) = 0;
    U16(maf_avg2_acc) = 0;
    U8(div_acp_avg) = 8;
    U16(acp_avg_acc) = 0;
    U8(div_adc_ch1) = 2;
    U8(div_adc_ch2) = 0x15;
    U16(maf_raw) = ADDAT;
    U16(maf_raw) = ADDAT2;
    U16(maf_raw) = ADDAT;
    U16(maf_raw) = ADDAT2;
    U16(maf_raw) = 0;
    U8(ctr_maf_fault) = 0;
    _putbit(0, lv_err_com_resp_imob, 7);
    for (ch = 0; ch < 0x10; ch++) {
        unsigned t0;

        _putbit(0, ADCON, 7);
        ADCON = 0x0080 | ch;
        t0 = T1;
        while (TST(ADCON, 8) && (unsigned)(T1 - t0) < 0x2E)
            ;
        ADC_RES[ch] = ADDAT;
    }
    ADDAT = 0;
    U8(adc_ch_sel) = 0x0C;
    _putbit(1, lv_err_com_resp_imob, 9);
    _bfld(ADCIC, 0xFF, 0x7A);
}

void Reset_ADCIC_4da(void)
{
    _bfld(ADCIC, 0xFF, 0);
    _bfld(ADCON, 0xFF00, 0);
    _bfld(ADCON, 0x00FF, 0);
    _bfld(ADCON, 0xFF00, 0);
    _bfld(ADCON, 0x00FF, 0);
}

void Reset_P3_4f0(void)
{
    _putbit(0, P2, 10);
    _putbit(0, ODP2, 10);
    _putbit(0, DP2, 10);
    _putbit(1, P3, 12);
    _putbit(1, ODP3, 12);
    _putbit(1, DP3, 12);
    _putbit(0, P2, 9);
    _putbit(0, ODP2, 9);
    _putbit(1, DP2, 9);
    _putbit(0, lv_err_com_resp_imob, 4);
    _bfld(CC10IC, 0xFF, 0x47);
    _bfld(CCM2, 0x0F00, 0x0A00);
}

void Reset_CC10IC_514(void)
{
    _bfld(CC10IC, 0xFF, 0);
    _bfld(CCM2, 0x0F00, 0);
    _bfld(CC17IC, 0xFF, 0);
    _bfld(CCM4, 0xF0, 0);
}
