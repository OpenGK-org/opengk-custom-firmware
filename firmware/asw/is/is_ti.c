/*
 * Idle injection time correction (ti_is). Replaces is_ti.a66. Callers read
 * no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Reset_TI_IS(void) __asm__("RESET_TI_IS");
void Calc_TI_IS(void) __asm__("CALC_TI_IS");

#define BIT(n) (1U << (n))
#define st ZS_S8(st_ti_is)        /* the filtered correction */

#define IP_TI_IS_COLD IP3D(0x4844)  /* over n_dif_cor, tq_add_ch (offset 8000H) */
#define IP_TI_IS_WARM IP3D(0x4850)

void Reset_TI_IS(void)
{
    ti_is_mmv = 0;
    st = 0;
    ti_is = 0;
}

/* a signed byte moved towards t by the factor f / 100H (Interp_S16 in
   1/100H units) */
static signed char towards(signed char s, signed char t, unsigned char f)
{
    return (signed char)(Interp_S16((int)((unsigned)(int)s << 8), (int)((unsigned)(int)t << 8),
                                    (unsigned)f << 8) >> 8);
}

/* lv_err_pres_mwss bit 12: no sensor or actuator error that disables the
   correction. ti_is from its map (cold or warm by the coolant temperature
   at start) during the diagnosis with lv_dc_rbm bit 10, else 0; st_ti_is
   follows it at once upwards from 0 and down from below it, filtered
   otherwise (with c_ti_is_crlc_pos or _neg); ti_is_mmv is that while
   enabled and beyond c_ti_is_mmv_min. */
void Calc_TI_IS(void)
{
    int ok;
    signed char s, t;

    ok = !((lv_cam_err & (BIT(0) | BIT(1) | BIT(2) | BIT(3))) ||
           (lv_dur_igc_0_err & (BIT(0) | BIT(1) | BIT(2) | BIT(3) | BIT(13) | BIT(14) | BIT(15))) ||
           (lv_ecu_err & (BIT(0) | BIT(7) | BIT(8) | BIT(9) | BIT(10))) ||
           (lv_cps_err & (BIT(0) | BIT(1) | BIT(5) | BIT(6))) ||
           (lv_lam_lim_1_err & (BIT(3) | BIT(4) | BIT(11) | BIT(13))));
    _putbit(ok, lv_err_pres_mwss, 12);

    if ((lv_cdn_diag_maf_dif_ch_int & BIT(14)) && (lv_dc_rbm & BIT(10)))
        ti_is = (signed char)(Get_IP_Byte_3D_Table_DWord_XWord_YWord(
                                  tco_st < c_tco_st_ti_is ? IP_TI_IS_COLD : IP_TI_IS_WARM,
                                  (unsigned)n_dif_cor + 0x8000U, (unsigned)tq_add_ch + 0x8000U) + 0x80);
    else
        ti_is = 0;

    s = st;
    t = ti_is;
    if (s >= 0)
        st = s < t ? t : towards(s, t, c_ti_is_crlc_pos);
    else
        st = s > t || t > c_ti_is_pos ? t : towards(s, t, c_ti_is_crlc_neg);

    ti_is_mmv = ok && Abs_S16_Safe(st) > c_ti_is_mmv_min ? st : 0;
}
