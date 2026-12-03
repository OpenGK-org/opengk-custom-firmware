/*
 * Canister purge: the interruption state machine (cp_norm_deac_state 1 or
 * 2 holds the purge and saves its lambda and flow values, counting the
 * time; back at 0 it restores them and resumes at state 3 or 4 if the
 * interruption was short enough, else ramps open again).
 *
 * Split from di.a66, which keeps CanPurge_Calc_RelFlow (a `JMPI`
 * dispatcher into cp_purge_2.a66's arms). Near: cp_deac.a66 calls it with
 * CALLA, so it sits next to di.a66 in the layout. Callers read nothing
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void _near CanPurge_Control_SM(void) __asm__("CANPURGE_CONTROL_SM");

#define U16(n) ZS_U16(n)

/* the delay of the purge's lambda effect: the air mass's time constant
   / 400h plus c_t_dly_cp_cl */
static void resume(void)
{
    cp_tra_state = 0;
    maf_cyl_dly_old = maf_cyl;
    maf_cyl_old2 = maf_cyl;
    maf_cyl_old = maf_cyl;
    maf_dly_mmv = 0;
    Get_IP_Word_Y_Axis(CAL_AT(ldpm_maf_cyl_ip_rel_flow_inc_cp), maf_cyl);
    ZS_U8(lam_sum_cp) = (unsigned char)(Get_IP_Word_2D_Table(CAL_AT(ip_t_dly_cp__maf_cyl)) >> 10) + c_t_dly_cp_cl;
}

void _near CanPurge_Control_SM(void)
{
    switch (cp_norm_deac_state) {
    case 0:
        if (U16(state_cp_ctl) == 2) {
            /* after a deactivation */
            if (t_di_max_cp < c_t_di_max_cp) {
                cl_mmv = cl_mmv_di;
                rel_flow_cps = rel_flow_cps_di;
                U16(cp_flow) = lam_0_cp_di;
                cp_state = 4;
                resume();
            } else {
                _putbit(0, lv_fcut_fast, 7);
                _putbit(0, lv_cp_act, 12);
                if (cp_state == 1) {
                    cp_tra_state = 0;
                } else {
                    cp_tra_state = 11;
                    cp_state = 6;
                }
            }
            U16(state_cp_ctl) = 0;
            t_di_max_cp = 0;
        } else if (U16(state_cp_ctl) == 1) {
            /* after an interruption of the ramp */
            if (t_di_ramp_open_cp < c_t_di_ramp_open_cp) {
                cl = cl_di;
                cl_mmv = cl_mmv_di;
                cl_mmv_old = cl_mmv_old_di;
                rel_flow_cps = rel_flow_cps_di;
                rel_flow_cps_old = rel_flow_cps_old_di;
                rel_flow_cps_old_min = rel_flow_cps_old_di;
                U16(cp_flow) = lam_0_cp_di;
                cp_state = 3;
                resume();
            } else if (cp_state == 1) {
                cp_tra_state = 0;
            } else if (c_t_wait_ramp_open == 0) {
                cp_state = 3;
                cp_tra_state = 0;
            } else {
                cp_state = 6;
                cp_tra_state = 11;
            }
            U16(state_cp_ctl) = 0;
            t_di_ramp_open_cp = 0;
        }
        break;
    case 1:
        if (cp_norm_deac_state == (int)U16(state_cp_ctl)) {
            t_di_ramp_open_cp++;
        } else {
            cl_di = cl;
            cl_mmv_di = cl_mmv;
            cl_mmv_old_di = cl_mmv_old;
            rel_flow_cps_di = rel_flow_cps;
            rel_flow_cps_old_di = rel_flow_cps_old;
            lam_0_cp_di = U16(cp_flow);
            U16(state_cp_ctl) = cp_norm_deac_state;
        }
        break;
    case 2:
        if (cp_norm_deac_state == (int)U16(state_cp_ctl)) {
            t_di_max_cp++;
        } else {
            cl_mmv_di = cl_mmv;
            rel_flow_cps_di = rel_flow_cps;
            lam_0_cp_di = U16(cp_flow);
            U16(state_cp_ctl) = cp_norm_deac_state;
        }
        break;
    }
}
