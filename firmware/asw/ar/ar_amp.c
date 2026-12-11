/*
 * Reset/init helpers for ambient-pressure and reduced-area adaptation values.
 * Replaces ar_amp.a66. Called from diag/diag_s1a8.c and maf/maf_variables.c.
 */
#include "zone_syms.h"
#include "cal.h"
#include "asw/ar/ar.h"

#define ADD_PREV ZS_S16(ar_red_ad_add_prev)     /* ar_red_ad_add, stored by Store_AR_Red_Ad_Prev */
#define FAC_PREV ZS_S16(ar_red_ad_fac_prev)     /* ar_red_ad_fac, the same */

/* adapted ambient pressure back to its calibrated start, adaptations cleared */
void Reset_amp_ad_00c(void)
{
    amp_ad = c_amp_ini;
    ar_red_ad_add = 0;
    ADD_PREV = 0;
    ar_red_ad_fac = 0;
    FAC_PREV = 0;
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
   Store_AR_Red_Ad_Prev (each halved first, rounding towards minus infinity) */
void Reset_ar_red_ad_add_048(void)
{
    ar_red_ad_add = (ar_red_ad_add >> 1) + (ADD_PREV >> 1);
    ar_red_ad_fac = (ar_red_ad_fac >> 1) + (FAC_PREV >> 1);
}

void Store_AR_Red_Ad_Prev(void)
{
    ADD_PREV = ar_red_ad_add;
    FAC_PREV = ar_red_ad_fac;
}

void Nop_c4080(void)
{
}
