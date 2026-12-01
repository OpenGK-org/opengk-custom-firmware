/*
 * Idle torque adaptation: the integrators of the idle torque difference
 * tq_dif_i_is (32 bits each, the high word clamped and published) with A/C
 * (state_out_fault bit 14) and without, with the converter (abs_def bit 2)
 * and without. Replaces tq_dif.a66. The assembly's mul32 (session.a66) is
 * the 32-bit product of the sign-extended difference and the zero-extended
 * factor. Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Reset_TQ_Dif_IS_Ad(void) __asm__("RESET_TQ_DIF_IS_AD");
void Calc_TQ_DIF_IS_AD(void) __asm__("CALC_TQ_DIF_IS_AD");

#define TST(w, n) (((w) & (1U << (n))) != 0)

void Reset_TQ_Dif_IS_Ad(void)
{
    ZS_U16(tq_dif_is_ad_acc_conv_inter) = 0;
    ZS_U16(lv_tq_f6a4) = 0;
    ZS_U16(tq_dif_is_ad_acc_1_inter) = 0;
    ZS_U16(lv_tq_f6a0) = 0;
    ZS_U16(tq_dif_is_ad_acc) = 0;
    ZS_U16(tq_dif_is_ad_conv_inter) = 0;
    ZS_U16(lv_tq_f6a8) = 0;
    ZS_U16(tq_dif_is_ad_conv) = 0;
    ZS_U16(tq_dif_is_ad_inter) = 0;
    ZS_U16(lv_tq_f69c) = 0;
    ZS_U16(tq_dif_is_ad) = 0;
}

static long step(unsigned fac)
{
    return (long)ZS_S16(tq_dif_i_is) * (long)fac;
}

/* integrator acc (low word at acc, high word hi) by sub/add, the high word
   clamped; returns it */
#define INTEGRATE(acc, hi, op, fac, lo_lim, hi_lim) ( \
    ZS_S32(acc) = op(ZS_S32(acc), step(fac)), \
    ZS_S16(hi) = Clamp_S16(ZS_S16(hi), lo_lim, hi_lim))

void Calc_TQ_DIF_IS_AD(void)
{
    int v;

    if (!TST(lv_ct, 10))
        return;
    if (TST(state_out_fault, 14)) {
        if (TST(abs_def, 2)) {
            v = INTEGRATE(tq_dif_is_ad_acc_conv_inter, lv_tq_f6a4, Sat_Sub_S32,
                          c_fac_tq_dif_is_ad_acc_conv, c_tq_dif_is_ad_acc_conv_min,
                          c_tq_dif_is_ad_acc_conv_max);
            ZS_S16(tq_dif_is_ad_acc_conv) = v;
        } else {
            v = INTEGRATE(tq_dif_is_ad_acc_1_inter, lv_tq_f6a0, Sat_Sub_S32, c_fac_tq_dif_is_ad_acc,
                          c_tq_dif_is_ad_acc_min, c_tq_dif_is_ad_acc_max);
            ZS_S16(tq_dif_is_ad_acc_1) = v;
        }
        ZS_S16(tq_dif_is_ad_acc) = Interp_S16(ZS_S16(tq_dif_is_ad_acc), v,
                                              (unsigned)c_crlc_tq_dif_is_ad_acc << 8);
    } else if (TST(abs_def, 2)) {
        ZS_S16(tq_dif_is_ad_conv) =
            INTEGRATE(tq_dif_is_ad_conv_inter, lv_tq_f6a8, Sat_Add_S32, c_fac_tq_dif_is_ad_conv,
                      c_tq_dif_is_ad_conv_min, c_tq_dif_is_ad_conv_max);
    } else {
        ZS_S16(tq_dif_is_ad) =
            INTEGRATE(tq_dif_is_ad_inter, lv_tq_f69c, Sat_Sub_S32, c_fac_tq_dif_is_ad,
                      c_tq_dif_is_ad_min, c_tq_dif_is_ad_max);
    }
}
