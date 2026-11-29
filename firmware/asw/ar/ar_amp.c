/*
 * Reset/init helpers for ambient-pressure and reduced-area adaptation values.
 * Replaces ar_amp.a66. Called from diag/diag_s1a8.a66 and maf/maf_variables.a66.
 */
#include "zone_syms.h"
#include "cal.h"

void Reset_amp_ad_00c(void) __asm__("RESET_AMP_AD_00C");
void Reset_amp_mdl_026(void) __asm__("RESET_AMP_MDL_026");
void Reset_ar_red_ad_add_048(void) __asm__("RESET_AR_RED_AD_ADD_048");
void Reset_Dcc92_06e(void) __asm__("RESET_DCC92_06E");
void Nop_c4080(void) __asm__("NOP_C4080");

#define g_cc92 ZS_S16(g_cc92)       /* ar_red_ad_add, stored by Reset_Dcc92_06e */
#define g_cc94 ZS_S16(g_cc94)       /* ar_red_ad_fac, the same */

/* adapted ambient pressure back to its calibrated start, adaptations cleared */
void Reset_amp_ad_00c(void)
{
    amp_ad = c_amp_ini;
    ar_red_ad_add = 0;
    g_cc92 = 0;
    ar_red_ad_fac = 0;
    g_cc94 = 0;
}

/* the pressure models restarted from the adapted ambient pressure */
void Reset_amp_mdl_026(void)
{
    unsigned int p = amp_ad;

    boost_est_available = 0;
    map_est = 0;
    boost_est = 0;
    amp_mdl = p;
    amp = p;
    map_mdl_mv = p;
    map_mdl = p;
    amp_mdl_dif_i_mmv = 0;
    amp_ad_dif = 0;
    ar_red_dif_i_rel_mmv = 0;
}

/* each adaptation becomes the mean of its value and the one stored by
   Reset_Dcc92_06e (each halved first, rounding towards minus infinity) */
void Reset_ar_red_ad_add_048(void)
{
    ar_red_ad_add = (ar_red_ad_add >> 1) + (g_cc92 >> 1);
    ar_red_ad_fac = (ar_red_ad_fac >> 1) + (g_cc94 >> 1);
}

void Reset_Dcc92_06e(void)
{
    g_cc92 = ar_red_ad_add;
    g_cc94 = ar_red_ad_fac;
}

void Nop_c4080(void)
{
}
