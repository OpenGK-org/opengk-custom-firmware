/*
 * Torque pattern efficiency update. Replaces scc_eff_2.a66.
 * Called from hi/hi_iga.a66 (Calc_Eff_SCC_Upd) and maf/maf_pu.a66 (the reset).
 */
#include "zone_syms.h"

void Reset_Dc33d_612(void) __asm__("RESET_DC33D_612");
void Calc_Eff_SCC_Upd(void) __asm__("CALC_EFF_SCC_UPD");

/* a history of five counts, newest first: how many of bits 0-3 of
   prev_state_iv were set at each update */
#define hist0 ZS_U8(g_c33a)
#define hist1 ZS_U8(g_c33b)
#define hist2 ZS_U8(g_c33c)
#define hist3 ZS_U8(g_c33d)
#define hist4 ZS_U8(g_c33e)
#define eff_raw ZS_U16(g_cdb8)

#define EFF_SCC_VALID (1U << 10)    /* lv_act_aj */

void Reset_Dc33d_612(void)
{
    hist3 = 0;
    hist2 = 0;
    hist1 = 0;
    hist4 = 0;
}

void Calc_Eff_SCC_Upd(void)
{
    unsigned int i, e;

    hist4 = hist3;
    hist3 = hist2;
    hist2 = hist1;
    hist1 = hist0;
    hist0 = 0;
    for (i = 0; i < 4; i++)
        if (prev_state_iv & (1U << i))
            hist0++;

    /* the newest plus the oldest count, times 1000h (the assembly shifts a
       32-bit value left 15 and right 3 and keeps the low word) */
    e = (unsigned int)(hist0 + hist4) << 12;
    eff_raw = e;
    if (e < 0x8000U && !(lv_act_aj & EFF_SCC_VALID)) {
        eff_scc_av = 0x8000U;
        return;
    }
    eff_scc_av = e;
    lv_act_aj |= EFF_SCC_VALID;
}
