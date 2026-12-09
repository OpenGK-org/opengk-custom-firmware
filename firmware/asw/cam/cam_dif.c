/*
 * IVVT intake cam-difference rate-based monitor (IUMPR). Replaces
 * cam_dif.a66. Callers read no registers afterwards (tools/callers.py).
 */
#include "zone_syms.h"
#include "rt.h"
#include "iumpr.h"
#include "asw/cam/cam.h"

#define BIT(n) (1U << (n))
#define state state_rbm_cam_dif_ivvt_in
#define inh   ivvt_in_1_struct_diag_mec_inci_ivvt_lv_inh_rbm_cam_dif_ivvt

static void nop(void)
{
}
void Nop_c1650(void) __attribute__((alias("nop")));
void Nop_c1652(void) __attribute__((alias("nop")));

void Reset_state_rbm_cam_dif_ivvt_in_654(void)
{
    state = 0;
    rate_rbm_cam_dif_ivvt_in = 0xFFFF;
}

void ClrBits_state_rbm_cam_dif_ivvt_in_65e(void)
{
    state &= ~BIT(1);
}

/* With the monitor enabled (obd_sf bit 13): state bit 0 once bit 1 of the
   diagnosis word at F86EH is clear, bit 1 once the monitor is inhibited,
   bit 2 always; the rate (iumpr.h). */
void Calc_RBM_CamDif_IVVT(void)
{
    if (!(obd_sf & BIT(13)))
        return;
    if (!(state & BIT(0)) && !(ZS_U16(diag_f86e) & BIT(1)))
        state |= BIT(0);
    if (!(state & BIT(1)) && inh)
        state |= BIT(1);
    state |= BIT(2);
    rate_rbm_cam_dif_ivvt_in = iumpr_rate(ctr_comp_rbm_cam_dif_ivvt_in, ctr_cdn_rbm_cam_dif_ivvt_in);
}
