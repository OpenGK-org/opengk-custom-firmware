/*
 * IVVT short-trip forced diagnosis. Replaces ivvt_short.a66.
 *
 * lv_diag_trip_avl_ivvt bits: 6 trip conditions not met, 7 trip
 * started, 8 engine not quiet (diagnosis or crank timing pending),
 * 9/13 trip requested (now / last call), 10 trip available (returned in
 * USR0 by Set_IVVT_Trip_Avl, read by ivvt_meas), 11 cam set point
 * change count reached, 12 cam set point above the initial position.
 * state_ivvt and the trip state are words (the header declares bytes).
 * Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

_Bool Set_IVVT_Trip_Avl(unsigned r12) __asm__("SET_IVVT_TRIP_AVL");
void Diag_IVVT_ShortTrip(void) __asm__("DIAG_IVVT_SHORTTRIP");

#define BIT(n) (1U << (n))
#define TST(w, n) (((w) & BIT(n)) != 0)
#define trip lv_diag_trip_avl_ivvt
#define n_min_cam ZS_U8(lv_ivvt_c2ed)
#define n_max_cam ZS_U8(lv_ivvt_c2ee)
#define st_trip   ZS_U16(ivvt_in_1_struct_diag_mec_ivvt_state_trip_ivvt)

/* r12 low byte: 0 leaves bit 10, else bit 10 = (low nibble != 0) */
_Bool Set_IVVT_Trip_Avl(unsigned r12)
{
    if ((unsigned char)r12 != 0)
        _putbit((r12 & 0x0F) != 0, trip, 10);
    return (trip >> 10) & 1;
}

void Diag_IVVT_ShortTrip(void)
{
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_toil_3_ivvt), toil);
    n_min_cam = Get_IP_Byte_2D_Table(CAL_AT(ip_n_min_diag_cam_dif_ivvt));
    n_max_cam = Get_IP_Byte_2D_Table(CAL_AT(ip_n_max_diag_cam_dif_ivvt));

    if (ctr_cam_sp_chg < c_ctr_max_cam_sp_chg) {
        if ((unsigned char)sub_r12_13_ret_r4(c_cam_ini_in, c_cam_hys_ad_ivvt) >
            ivvt_in_struct_sp_ivvt_cam_sp_ivvt) {
            _putbit(1, trip, 12);
        } else if (TST(trip, 12)) {
            ctr_cam_sp_chg++;
            _putbit(0, trip, 12);
        }
    } else {
        _putbit(1, trip, 11);
    }

    ivvt_in_1_struct_diag_mec_inci_ivvt_lv_inh_rbm_cam_dif_ivvt =
        TST(lv_can_bus_off_err, 9) || TST(lv_can_bus_off_err, 10) ||
        TST(lv_can_bus_off_err, 12) || TST(lv_can_bus_off_err, 11) || TST(trip, 1);

    ivvt_in_1_struct_diag_mec_inci_ivvt_lv_inh_diag_cam_dif_ivvt =
        !(n_min_cam <= n_32 && n_max_cam >= n_32 &&
          c_toil_min_diag_cam_dif_ivvt <= toil && c_toil_max_diag_cam_dif_ivvt >= toil &&
          TST(trip, 11) &&
          ivvt_in_1_struct_diag_mec_inci_ivvt_lv_inh_rbm_cam_dif_ivvt == 0 &&
          ivvt_in_1_struct_diag_mec_ivvt_lv_end_psn_act_diag_ivvt == 0 &&
          ivvt_in_1_struct_hpwm_de_ad_ivvt_lv_adh_end_ivvt != 0);

    _putbit(!(ZS_U16(state_ivvt) == 2 &&
              n_32 >= c_n_min_trip_ivvt && n_32 <= c_n_max_trip_ivvt &&
              toil >= c_toil_min_trip_ivvt && toil <= c_toil_max_trip_ivvt &&
              (lv_dur_igc_0_err & 0x0F) == 0 && !TST(lv_can_bus_off_err, 9)),
            trip, 6);

    if (TST(trip, 6)) {
        _putbit(0, trip, 7);
    } else if ((!TST(trip, 13) && TST(trip, 9)) || lc_diag_trip_ext_req_st_ivvt != 0) {
        if (st_trip == 0 || st_trip == 5) {
            st_trip = 0;
            _putbit(1, trip, 7);
            _putbit(0, lv_cam_ad_di_ivvt, 5);
        }
    }

    _putbit(TST(trip, 9), trip, 13);
    if (TST(trip, 9) && TST(lv_cam_ad_di_ivvt, 5))
        _putbit(0, trip, 9);

    _putbit(ZS_U8(diag_c340) != 0 || ZS_U8(crank_tim_0) != 0 || ZS_U8(lv_ivvt_d62d) != 0 ||
            ZS_U8(lv_ivvt_d5f5) != 0 || ZS_U8(lv_ivvt_d61f) != 0,
            trip, 8);
}
