/*
 * Estimate manifold pressure and positive boost for logging from measured MAF
 * and the existing volumetric-efficiency model. Ambient pressure and every
 * engine-control signal retain their original meanings and calculations.
 * Assumes steady airflow; availability describes input validity, not accuracy
 * during manifold filling, compressor heating, EGR or throttle transients.
 * See docs/boost-estimate.md.
 *
 * Called from Calc_AirCharge_Model (asw/map.a66) after the air model update.
 */
#include <c166.h>
#include "zone_syms.h"

void OGK_EstimateBoost(void) __asm__("OGK_ESTIMATEBOOST");

void OGK_EstimateBoost(void)
{
    unsigned int slope, flow, sum, map;
    unsigned long num;

    boost_est_available = 0;
    map_est = 0;
    boost_est = 0;

    if (n_C93C == 0)
        return;
    if (ZS_TEST(lv_maf_err) || ZS_TEST(lv_maf_plaus_err) ||
        ZS_TEST(lv_err_maf_det) || ZS_TEST(lv_err_maf_plaus_det) ||
        ZS_TEST(lv_tia_err) || ZS_TEST(lv_tia_plaus_err))
        return;
    slope = eff_vol_slop;
    if (slope == 0 || amp == 0)
        return;
    flow = maf_kgh_mes;
    if (flow == 0 || flow == 0xFFFFU)       /* no flow, or saturated airflow */
        return;

    /* Invert flow = max(0, (map * slope >> 11) - offset). A product saturated
       at 0xFFFF has no unique inverse, even when the offset makes the final
       flow smaller: reject that case before dividing. */
    sum = flow + eff_vol_ofs;
    if (sum < flow || sum == 0xFFFFU)
        return;

    /* round to the nearest pressure count, with a 32-bit numerator */
    num = ((unsigned long)sum << 11) + (slope >> 1);
    if ((unsigned int)(num >> 16) >= slope)  /* quotient would overflow a word */
        return;
    map = _divu32(num, slope);

    map_est = map;
    boost_est = map > amp ? map - amp : 0;   /* zero boost under vacuum */
    boost_est_available = 1;                 /* published after both values */
}
