/*
 * EVAP diagnosis: the tank-pressure evacuation slope. Replaces evac.a66.
 * Both functions are near (RET): diagcp/diagcp_intr.c's evacuation arm,
 * in the same segment, calls them. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void _near Calc_DiagCP_Evac_Slop(void) __asm__("CALC_DIAGCP_EVAC_SLOP");
void _near Reset_uVar1_9b0(void) __asm__("RESET_UVAR1_9B0");

#define BIT(n) (1U << (n))
#define evac_mmv     ZS_S16(dtp_evac_mmv)       /* filtered tank pressure */
#define evac_slop    ZS_S16(dtp_evac_slop)
#define slop_mmv     ZS_S16(dtp_evac_slop_mmv)  /* filtered slope */
#define slop_mmv_max ZS_S16(dtp_evac_slop_mmv_max)
#define slop_mmv_min ZS_S16(dtp_evac_slop_mmv_min)
#define slop_mmv_dif ZS_U16(dtp_evac_slop_mmv_dif)
#define sword        ZS_S16(dtp_sword)          /* tank pressure */

/* the tank pressure filtered (factor c_dtp_evac_mmv_crlc / 100H), and the
   slope: twice its change since the last call, saturated */
static int slope(void)
{
    int old = evac_mmv;

    evac_mmv = Interp_S16(old, sword, (unsigned)c_dtp_evac_mmv_crlc << 8);
    evac_slop = Mul_S16_Sat16(Sat_Sub_S16(evac_mmv, old), 2);
    return evac_slop;
}

/* the slope filtered too; while the diagnosis runs (lv_diagcp_cdn_nok bit
   4) its range from the first value on (bit 5), and lv_act_diagcps bit 5
   once the range is wider than c_max_dif_slop_mmv */
void _near Calc_DiagCP_Evac_Slop(void)
{
    int s = slope();

    s = Interp_S16(slop_mmv, s, (unsigned)c_dtp_evac_slop_mmv_crlc << 8);
    slop_mmv = s;
    if (!(lv_diagcp_cdn_nok & BIT(4)))
        return;
    if (!(lv_diagcp_cdn_nok & BIT(5))) {
        slop_mmv_max = s;
        slop_mmv_min = s;
        _putbit(1, lv_diagcp_cdn_nok, 5);
        return;
    }
    if (s > slop_mmv_max)
        slop_mmv_max = s;
    if (s < slop_mmv_min)
        slop_mmv_min = s;
    slop_mmv_dif = Abs_Diff_S16(slop_mmv_max, slop_mmv_min);
    /* the flags with _putbit (BSET): as |=, the two BSETs of bit 5 are
       merged into one OR through a pointer (compiler issue 33) */
    if (slop_mmv_dif > c_max_dif_slop_mmv)
        _putbit(1, lv_act_diagcps, 5);
}

/* the slope, and the filtered slope started at it */
void _near Reset_uVar1_9b0(void)
{
    slop_mmv = slope();
}
