/*
 * Coolant temperature plausibility (the thermostat monitor's
 * preconditions: the warm-up time and the minimum coolant temperature
 * for the closed loop) and its in-use ratio. Replaces tco.a66. Five are
 * pointer-table targets; callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/dtc/dtc.h"
#include "bits.h"

void Clr_fsd_Cat_Eff_Unused(void) __asm__("CLR_FSD_CAT_EFF_UNUSED");
void Clr_fsd_9_Unused(void) __asm__("CLR_FSD_9_UNUSED");
void ClrBits_lv_inh_fsd_cp(void) __asm__("CLRBITS_LV_INH_FSD_CP");
void Calc_FSD_Precond_2(void) __asm__("CALC_FSD_PRECOND_2");

#define fsd lv_inh_fsd_cp
#define t_min ZS_U16(t_tco_min)
#define st ZS_U8(state_rbm_tco_plaus)
#define rate ZS_U16(rate_rbm_tco_plaus)

/* a coolant or lambda sensor fault */
static int sensor_err(void)
{
    return TST(lv_cam_err, 12) || TST(lv_cam_err, 13) || TST(lv_cam_err, 14) ||
           TST(ZS_U16(lv_lam_lim_1_err), 0);
}

/* nothing calls this one or the next */
void Clr_fsd_Cat_Eff_Unused(void)
{
    if (conf_cat_eff == 1) {
        _putbit(0, fsd, 5);
        _putbit(0, fsd, 4);
        _putbit(0, fsd, 7);
    }
}

void Clr_fsd_9_Unused(void)
{
    if (!TST(obd_sf, 13))
        _putbit(0, fsd, 9);
}

void ClrBits_lv_inh_fsd_cp(void)
{
    _putbit(0, fsd, 9);
}

static void inhibit(void)
{
    _putbit(1, fsd, 9);
    ZS_U16(dtc_nena_1_) &= 0xFFFD;
}

void Calc_FSD_Precond(void)
{
    if (TST(obd_sf, 13))
        return;
    if (sensor_err()) {
        inhibit();
        return;
    }
    _putbit(0, fsd, 9);
    ZS_U16(t_ast_max_lscl) = 0;
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_tia_st_ip_t_tco_min), ZS_U8(tia_st));
    t_min = Get_IP_Word_2D_Table(CAL_AT(ip_t_tco_min__tia_st));
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_tco_st_ip_t_ast_max_lscl), tco_st);
    ZS_U16(t_ast_max_lscl) = Get_IP_Word_2D_Table(CAL_AT(ip_t_ast_max_lscl__tco_st));
    ZS_U16(tmr_fsd_precond) = 5;
}

void Reset_state_rbm_tco_plaus(void)
{
    st = 0;
    rate = 0xFFFF;
}

void ClrBits_state_rbm_tco_plaus(void)
{
    st &= 0xFD;
}

/* when the coolant hasn't reached the closed-loop minimum in the time
   (lv_inh_fsd_cp bit 8: too slow) the thermostat DTC is set */
void Calc_FSD_Precond_2(void)
{
    unsigned char lim;

    if (sensor_err()) {
        inhibit();
        return;
    }
    if (TST(sched_flags2, 14) && !TST(lv_cdn_diag_maf_dif_ch_int, 11) && !TST(lv_pl, 4) &&
        !TST(lv_pl, 2) && t_min != 0)
        t_min--;
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_tco_st_ip_t_ast_max_lscl), tco_st);
    if (Get_IP_Word_2D_Table(CAL_AT(ip_t_ast_max_lscl__tco_st)) < t_ast)
        ZS_U16(t_ast_max_lscl) = t_ast;
    Get_IP_Byte_Y_Axis(CAL_AT(sstm_tkw_1_8), tco_st);
    lim = TST(lv_cdn_diag_maf_dif_ch_int, 14) ? Get_IP_Byte_2D_Table(CAL_AT(ip_tco_lam_min_is__tco_st))
                                             : Get_IP_Byte_2D_Table(CAL_AT(ip_tco_lam_min__tco_st));
    if (!TST(obd_sf, 13)) {
        ZS_U16(tmr_fsd_precond) = 5;
    } else if (lim <= tco_st) {
        _putbit(1, fsd, 9);
    } else if (lim < tco) {
        _putbit(0, fsd, 8);
        Diag_DTC_TCO_Lam();
        _putbit(1, fsd, 9);
    } else if (lim < ZS_U8(tco_sub_byte_1_) && t_min == 0) {
        _putbit(1, fsd, 8);
        Diag_DTC_TCO_Lam();
        _putbit(1, fsd, 9);
    } else {
        ZS_U16(tmr_fsd_precond) = 5;
    }
}

void Calc_RBM_TCO_Plaus(void)
{
    unsigned long q;

    if (!TST(obd_sf, 13))
        return;
    if (!(st & 1) && !(ZS_U16(dtc_ncpl_1_) & 2))
        st |= 1;
    if (!(st & 2) && sensor_err())
        st |= 2;
    if (!(st & 4))
        st |= 4;
    q = Div_U32_U16_Round32((unsigned long)ZS_U16(ctr_comp_rbm_tco_plaus) << 16,
                            ZS_U16(ctr_cdn_rbm_tco_plaus)) >> 3;
    rate = q > 0xFFFF ? 0xFFFF : (unsigned)q;
}
