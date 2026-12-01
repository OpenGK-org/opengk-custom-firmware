/*
 * The raw cam position, the MAF for IVVT and the VVT factor. Replaces
 * ivvt_raw.a66. Callers read no registers afterwards (tools/callers.py);
 * the assembly of Acq_Cam_Raw also left a flag in PSW.USR0, which its
 * caller (hi_iga.a66) doesn't read.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Acq_Cam_Raw(void) __asm__("ACQ_CAM_RAW");
void Snapshot_MAF_IVVT(void) __asm__("SNAPSHOT_MAF_IVVT");
void Calc_fac_vvt_1(void) __asm__("CALC_FAC_VVT_1");

#define BIT(n) (1U << (n))
#define IP_FAC_VVT_1 IP2D(0x4A0A)     /* over vo_1, not interpolated */

/* the cam position (modulo 3C0H) plus its reference correction and the
   speed's correction (offset 8000H, saturated), less 809FH (not below 0),
   as a byte (FFh above); the capture time and cam level saved; the trip
   flag bit 15 from the cam error bit 6 */
void Acq_Cam_Raw(void)
{
    unsigned cor, p;

    Get_IP_Byte_Y_Axis(CAL_AT(ldp_n_32_ip_cam_cor), n_32);
    cor = Get_IP_Word_2D_Table(CAL_AT(ip_cam_cor_n_32)) + 0x8000U;
    ivvt_in_1_struct_raw_ivvt_lv_cam_level_save_ivvt = ZS_U8(cam_1_level) != 0;
    /* the 32-bit capture time (crank_tim_14, _15) */
    ivvt_in_1_struct_raw_ivvt_cam_psn_cap_save_ivvt = ZS_U32(crank_tim_14);
    p = ZS_U16(cam_1_psn_av);
    if (p > 0x3C0)
        p -= 0x3C0;
    p = Add_r12_r13_Return_r4(p, c_cam_ref_cor_ivvt_in_1);
    p = Sat_Add_S16_v2(p, (int)cor);
    ivvt_in_1_struct_raw_ivvt_cam_raw = (unsigned char)Sat_HiByte_ff(sub_r12_r13_rets_r4(p, 0x809F));
    _putbit((lv_cam_err & BIT(6)) != 0, lv_diag_trip_avl_ivvt, 15);
}

/* the idle actuator's MAF addition for the speed and its opening, scaled
   by the throttle factor; the MAF for IVVT from the speed and throttle (or
   the speed alone with a cam error) plus that, per cylinder, filtered */
void Snapshot_MAF_IVVT(void)
{
    unsigned char a, f, m;

    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_1_1), n_32);
    Get_IP_Word_X_Axis(CAL_AT(ldp_isapwm_ip_maf_add_isapwm), ZS_U16(opg_av_isa));
    a = Get_IP_Byte_3D_Table(CAL_AT(ip_maf_add_isapwm__n_32__isapwm));
    Get_IP_Byte_X_Axis(CAL_AT(ldpm_tps_ip_maf_ivvt), tps);
    f = Get_IP_Byte_3D_Table(CAL_AT(ip_maf_tps_fac__n_32__tps));
    ZS_U8(maf_add_isa) = (unsigned char)Ret_Const_fe0f(a, f);
    if (lv_cam_err & (BIT(0) | BIT(1)))
        m = Get_IP_Byte_2D_Table(CAL_AT(ip_maf_ivvt_2__n_32));
    else
        m = Get_IP_Byte_3D_Table(CAL_AT(ip_maf_ivvt_1__n_32__tps));
    ZS_U16(maf_sub_ivvt) = Div_Frac_U16_Q16(Add_r12_r13_Return_r4(m, ZS_U8(maf_add_isa)) << 7,
                                           (unsigned)ZS_U8(lv_cyl_f393) << 8);
    maf_ivvt = Interp_U16(maf_ivvt, ZS_U16(maf_sub_ivvt), (unsigned)c_crlc_maf_ivvt << 8);
}

/* the valve overlap: the mean of the cam operating positions plus C8H less
   the intake cam position and the initial exhaust position, not below 0;
   the VVT factor for it */
void Calc_fac_vvt_1(void)
{
    int v = (int)(((unsigned)c_cam_op_in + c_cam_op_ex) >> 1) + 0xC8 -
            ZS_U8(ivvt_in_1_struct_pos_ivvt_cam) - c_cam_ini_ex;

    if (v < 0)
        v = 0;
    ZS_U16(vo_1) = (unsigned)v;
    ZS_U8(fac_vvt_1) = (unsigned char)Get_IP_Byte_2D_Table_DWord_YWord(IP_FAC_VVT_1, (unsigned)v);
    ZS_U16(vo) = ZS_U16(vo_1);
    ZS_U16(vo_iga) = ZS_U16(vo_1);
}
