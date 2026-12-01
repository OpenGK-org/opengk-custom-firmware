/*
 * Altitude correction factor for the MAF signal. Replaces alti.a66.
 * Callers read no registers afterwards (tools/callers.py).
 */
#include "zone_syms.h"
#include "rt.h"

void Calc_maf_fac_alti_mmv(void) __asm__("CALC_MAF_FAC_ALTI_MMV");
void Calc_MAF_Alti_Cor(void) __asm__("CALC_MAF_ALTI_COR");

#define tmp ZS_U16(tmp32_lo)        /* the assembly kept the quotient here */

/* half of n / d rounded (FFFFh / 2 when it doesn't fit), also left in
   tmp32_lo, as a byte saturated to FFh */
static unsigned char half_ratio(unsigned long n, unsigned d)
{
    tmp = Div_U32_U16_Round(n, d) >> 1;
    return tmp > 0xFF ? 0xFF : (unsigned char)tmp;
}

/* the altitude factor: the ambient pressure * 100H / 2FADH / 2 */
void Calc_maf_fac_alti_mmv(void)
{
    ZS_U8(maf_fac_alti_mmv) = half_ratio((unsigned long)ZS_U16(amp_ad) << 8, 0x2FAD);
}

/* the MAF signal / the altitude factor / 2 */
void Calc_MAF_Alti_Cor(void)
{
    ZS_U8(maf_alti_cor) = half_ratio(ZS_U16(maf_word), ZS_U8(maf_fac_alti_mmv));
}
