/*
 * Snapshots of the rate-based monitor states, and the catalyst diagnosis
 * inhibit. Replaces rbm_states.a66. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include "zone_syms.h"

void Snapshot_RBM_States(void) __asm__("SNAPSHOT_RBM_STATES");
void Set_Cat_Diag_Inh_2(void) __asm__("SET_CAT_DIAG_INH_2");

#define BIT(n) (1U << (n))
#define lc_inh_dc_rbm (*(const unsigned char *)0x046BU)    /* calibration, 9046BH */
#define ctr           ZS_U8(lv_cat_c383)

#define SN(m) ZS_U8(sn_rbm_##m) = ZS_U8(state_rbm_##m)

static void snapshot(void)
{
    SN(cat_diag);
    SN(vls_up_plaus);
    SN(vls_up_frq);
    SN(leak_small);
    SN(cam_dif_ivvt_in);
    SN(lsh_up_obd2);
    SN(lsh_down_obd2);
    SN(tco_stuck);
    SN(tco_plaus);
    SN(th_det);
    SN(ls_down_swt);
    SN(vls_down_plaus);
    SN(toil_stuck);
    SN(cps_mecha);
    SN(leak_large);
    SN(dtp_noise);
    SN(maf_dif_ch);
    SN(tco_stuck_rng);
    SN(tia_plaus);
}

void Snapshot_RBM_States(void)
{
    snapshot();
}

/* With the monitors enabled: the catalyst diagnosis inhibited (and kept so,
   lv_cat_diag_inh_1 bit 14) on a sensor error or when calibrated. Every
   tenth call a snapshot. */
void Set_Cat_Diag_Inh_2(void)
{
    if ((obd_sf & BIT(13)) && !(lv_cat_diag_inh_1 & BIT(14)) &&
        ((lv_cam_err & (BIT(0) | BIT(2) | BIT(7) | BIT(8) | BIT(10) | BIT(11))) ||
         (lv_amp_ad_rst & BIT(15)) || (lv_err_maf_tps_ratio_2 & BIT(0)) || lc_inh_dc_rbm))
        lv_cat_diag_inh_1 |= BIT(14);
    if (ctr < 9) {
        ctr = ctr + 1;
        return;
    }
    ctr = 0;
    snapshot();
}
