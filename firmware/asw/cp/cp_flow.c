/*
 * Canister purge: the cylinder air mass's transport delay (a second-order
 * delay with the air mass's time constant, filtered once more) and the
 * fuel vapour flow from the purge with the lambda deviation and the
 * purge's lambda share cl (filtered by speed and air mass when the
 * pressure allows).
 *
 * Split from cp_purge_2.a66, which keeps the `JMPI` arms ending in the
 * shared tail L_B2692. Both are near (called with CALLA in the segment),
 * so this sits next to cp_purge_2.a66 in the layout. Callers read nothing
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void _near Calc_MAF_Cyl_Delay(void) __asm__("CALC_MAF_CYL_DELAY");
void _near CanPurge_Calc_FuelFlow(void) __asm__("CANPURGE_CALC_FUELFLOW");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define U16(n) ZS_U16(n)
#define MULT(a, b, c) multipied_r12_r13_UGT_r14_rets_r4(a, b, c)

void _near Calc_MAF_Cyl_Delay(void)
{
    unsigned t, k1, k2, a, b;

    Get_IP_Word_Y_Axis(CAL_AT(ldpm_maf_cyl_ip_rel_flow_inc_cp), maf_cyl);
    t = Get_IP_Word_2D_Table(CAL_AT(ip_t_dly_cp__maf_cyl));
    U16(lv_maf_c6c2) = t;
    U16(lv_maf_c6c4) = MULT(t >> 1, t >> 1, 0xC000);
    U16(lv_maf_c6c6) = Sat_Add_U16_FFFF((U16(lv_maf_c6c2) >> 6) + 0x10, U16(lv_maf_c6c4));
    k1 = Div_Frac_U16_Q16(Sat_Add_S16_v2(U16(lv_maf_c6c4), Sat_Sub_S16_v2(0x10, U16(lv_maf_c6c2) >> 6)),
                          U16(lv_maf_c6c6));
    a = Mul_S16_Hi(Sat_Sub_S16_v2(maf_cyl, maf_cyl_dly_old), k1);
    k2 = Div_Q16_Round(Sat_Sub_S16_v2(0x10, U16(lv_maf_c6c4)), U16(lv_maf_c6c6) << 1);
    b = Mul_Q14_Sat_S16(Sat_Sub_S16_v2(maf_cyl_old, maf_cyl_dly), k2);
    maf_cyl_dly_old = maf_cyl_dly;
    maf_cyl_dly = Sat_Add_S16_v2(maf_cyl_old2, Sat_Add_S16(a, b));
    maf_cyl_old2 = maf_cyl_old;
    maf_cyl_old = maf_cyl;
    maf_dly_mmv = Interp_U16(maf_dly_mmv, maf_cyl_dly, c_maf_cyl_dly_crlc);
}

void _near CanPurge_Calc_FuelFlow(void)
{
    unsigned x;

    x = Div_Q16_Round(Mul_S16_Hi(lam_dif_cp, maf_dly_mmv), c_fuel_fac_cp);
    fuel_flow_cp = Sat_Add_U16(fuel_flow_add_ad_dly >> 1, (unsigned)((int)x >> 1));
    if (ZS_U8(lam_sum_cp) != 0) {
        ZS_U8(lam_sum_cp)--;
        return;
    }
    if (fuel_flow_cp < 0 || maf_cps_dly_2_mmv == 0) {
        cl = 0;
    } else {
        x = Div_Frac_U16_Q16(fuel_flow_cp >> 2, maf_cps_dly_2_mmv);
        cl = x < c_cl_max_cp ? x : c_cl_max_cp;
    }
    if (TST(lv_cam_ad_di_ivvt, 8) && prs_cps > c_prs_max_3_cps && (int)U16(lv_cp_cf10) > 0) {
        unsigned crlc;

        Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32_ip_rel_flow_min_cps), n_32);
        Get_IP_Byte_X_Axis(CAL_AT(ldpm_maf_ip_rel_flow_min_cps), ZS_U8(lv_iga_cc2b));
        if (cp_state == 3)
            crlc = Get_IP_Word_3D_Table(CAL_AT(ip_cl_crlc_ramp_open__n_32__maf));
        else
            crlc = Get_IP_Word_3D_Table(CAL_AT(ip_cl_crlc__n_32__maf));
        cl_mmv = Interp_U16(cl_mmv, cl, crlc);
    }
}
