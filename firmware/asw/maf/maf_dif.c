/*
 * The air mass difference diagnosis in catalyst heating (DTC 0D108H): at
 * steady conditions the set point's difference to the measured air mass
 * and to the intake model, integrated (32 bits, within +-1F3FE0CH) until
 * enough segments, against limits by their count; its readiness monitor
 * (state_rbm_maf_dif_ch, rate_rbm_maf_dif_ch). Replaces maf_dif.a66. (The
 * cooling fan's torque loss is in cfa.c now, the ignition-off reset of the
 * engine state, Reset_Eng_State, in maf_pu.c.) Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "tables.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/cat/cat.h"
#include "asw/comm/comm.h"
#include "asw/conf/conf.h"
#include "asw/dtc/dtc.h"
#include "asw/iga/iga.h"
#include "asw/ivvt/ivvt.h"
#include "asw/knk/knk.h"
#include "asw/lamb/lamb.h"
#include "asw/maf/maf.h"
#include "asw/mis/mis.h"
#include "asw/scc/scc.h"
#include "asw/ti/ti.h"
#include "asw/tipr/tipr.h"
#include "asw/toil/toil.h"
#include "asw/tooth/tooth.h"
#include "asw/tq/tq.h"
#include "asw/tqi/tqi.h"
#include "asw/vls/vls.h"
#include "asw/work/work.h"
#include "bits.h"

#define cdn lv_cdn_diag_maf_dif_ch_int
#define B(n) ZS_U8(n)
#define W(n) ZS_U16(n)
#define MAF_SP_Z ((unsigned *)maf_sp_z0__addr)           /* z0..z3 */
#define N_GRD_Z ((signed char *)n_grd_z0__addr)
#define INT_LIM 0x01F3FE0CL

static void dtc_d108(void)
{
    DTC_Update_Immediate(dtc_rec_maf_dif_ch__addr, DTC_DESC(DTC_ID_0x04_P0505_MAF_DIF_CH));
    PUTFLAG(TST(dtc_status_work, 6), lv_maf_dif_diag_ch_int_err);
    if (B(dtc_done_maf_dif_ch) & 0x20)
        W(dtc_ncpl_0_) &= 0xFFEF;
}

void Diag_DTC_MAF_Dif_Ch(void)
{
    B(dtc_test_result) = 0;
    dtc_d108();
}

/* the integral of a difference, within +-1F3FE0CH */
static long integrate(long i, int d)
{
    if (i >= INT_LIM)
        return INT_LIM;
    if (i <= -INT_LIM)
        return -INT_LIM;
    return Sat_Add_S32(i, d);
}

static unsigned uabs(int x)
{
    return x < 0 ? -(unsigned)x : (unsigned)x;
}

/* a limit by the segment count, x 400H */
static long limit(unsigned t)
{
    return (long)(int)(Get_IP_Word_2D_Table_DWord_YWord(IP2D(t), nr_seg_ctr_maf_dif_diag_ch_2) + 0x8000U) * 0x400;
}

void Diag_MAF_Dif_CH(void)
{
    int tq;

    MAF_SP_Z[3] = MAF_SP_Z[2];
    MAF_SP_Z[2] = MAF_SP_Z[1];
    MAF_SP_Z[1] = MAF_SP_Z[0];
    MAF_SP_Z[0] = maf_sp;
    N_GRD_Z[3] = N_GRD_Z[2];
    N_GRD_Z[2] = N_GRD_Z[1];
    N_GRD_Z[1] = N_GRD_Z[0];
    N_GRD_Z[0] = n_grd;
    if (!FLAG(lv_st_end)) {
        _putbit(0, cdn, 7);
        goto out;
    }
    if (!TST(cdn, 10)) {                        /* the first call: from 0 */
        _putbit(0, cdn, 7);
        _putbit(0, cdn, 6);
        _putbit(0, cdn, 8);
        err_sym_maf_dif_diag_ch_int = 0;
        maf_dif_diag_ch_1 = 0;
        maf_dif_diag_ch_int_1 = 0;
        maf_dif_diag_ch_2 = 0;
        maf_dif_diag_ch_int_2 = 0;
        maf_sp_grd_diag_ch = 0;
        n_grd_diag_ch = 0;
        nr_seg_ctr_maf_dif_diag_ch_1 = 0;
        nr_seg_ctr_maf_dif_diag_ch_2 = 0;
        goto out;
    }
    if (FLAG(lv_err_tps_det) || FLAG(lv_tps_plaus_err) || FLAG(lv_tia_err) || FLAG(lv_tco_err) ||
        FLAG(lv_cps_err) || FLAG(lv_isa_1_err) || FLAG(lv_isa_2_err) || FLAG(lv_err_maf_det) ||
        FLAG(lv_maf_plaus_err) || FLAG(lv_cps_mecha_err) || FLAG(lv_lam_lim_1_err) || amp < c_amp_min_cssm ||
        TST(state_lam_ctl, 0)) {
        _putbit(1, cdn, 6);
        _putbit(0, cdn, 7);
        goto out;
    }
    if (TST(cdn, 8) || !FLAG(lv_ch) || FLAG(lv_dri)) {
        _putbit(0, cdn, 7);
        goto out;
    }
    _putbit(1, cdn, 7);
    maf_sp_grd_diag_ch = (int)Sat_Sub_S16_v2(maf_sp, MAF_SP_Z[3]) >> 2;
    maf_mes_fil_dif_diag_ch = Sat_Sub_S16_v2(maf_mes_fil, W(maf_mes_fil_z));
    maf_im_mdl_dif_diag_ch = Sat_Sub_S16_v2(maf_im_mdl, W(maf_im_mdl_z));
    n_grd_diag_ch = Sat_Sub_S16(n_grd, N_GRD_Z[3]) >> 2;
    tq = Mul_S16_Q23(Get_IP_Word_3D_Table_DWord_XWord_YByte(IP3D(ip3d_tq_add_ch_is_2__near), n_32, tqi_req_tra) + 0x8000U,
                     (unsigned)fac_ch_red << 2);
    tq = Sat_Sub_S16(tq, c_tq_add_ch_diag_hys);

    /* steady: no set point rise, gradient and speed difference within
       their windows, less torque than catalyst heating adds */
    if (Sat_Sub_S16_Min(maf_sp_grd_diag_ch, c_maf_sp_grd_diag_ch) > 0 || n_grd_diag_ch <= c_n_grd_diag_ch_min ||
        n_grd_diag_ch >= c_n_grd_diag_ch_max || n_dif <= c_n_dif_diag_ch_min || n_dif >= c_n_dif_diag_ch_max ||
        tq >= tq_add_ch) {
        nr_seg_ctr_maf_dif_diag_ch_1 = 0;
    } else if (nr_seg_ctr_maf_dif_diag_ch_1 < c_nr_seg_ctr_maf_dif_diag_ch ||
               uabs(maf_mes_fil_dif_diag_ch) > c_maf_mes_fil_dif_diag_ch ||
               uabs(maf_im_mdl_dif_diag_ch) > c_maf_im_mdl_dif_diag_ch) {
        nr_seg_ctr_maf_dif_diag_ch_1++;
    } else {
        maf_dif_diag_ch_1 = Sat_Sub_S16_v2(maf_sp, maf_mes_fil);
        maf_dif_diag_ch_2 = Sat_Sub_S16_v2(maf_sp, maf_im_mdl);
        if (maf_dif_diag_ch_1 > c_maf_dif_diag_ch_1 && maf_dif_diag_ch_2 > c_maf_dif_diag_ch_2) {
            maf_dif_diag_ch_int_1 = integrate(maf_dif_diag_ch_int_1, maf_dif_diag_ch_1);
            maf_dif_diag_ch_int_2 = integrate(maf_dif_diag_ch_int_2, maf_dif_diag_ch_2);
            if (nr_seg_ctr_maf_dif_diag_ch_2 < 0xFFFF)
                nr_seg_ctr_maf_dif_diag_ch_2++;
            else
                nr_seg_ctr_maf_dif_diag_ch_2 = 0xFFFF;
        }
    }
    if (nr_seg_ctr_maf_dif_diag_ch_2 > c_nr_seg_ast_maf_dif_diag_ch) {
        long a = limit(0x5202), b = limit(0x520A);

        if (a < maf_dif_diag_ch_int_1 && b < maf_dif_diag_ch_int_2) {
            B(dtc_test_result) = 2;
            err_sym_maf_dif_diag_ch_int = 8;
        } else {
            B(dtc_test_result) = 0;
            err_sym_maf_dif_diag_ch_int = 0;
        }
        dtc_d108();
        _putbit(1, cdn, 8);
    }
out:
    _putbit(FLAG(lv_st_end), cdn, 10);
    _putbit(FLAG(lv_ch), cdn, 9);
    W(maf_mes_fil_z) = maf_mes_fil;
    W(maf_im_mdl_z) = maf_im_mdl;
}

void Set_state_rbm_maf_dif_ch(void)
{
    state_rbm_maf_dif_ch = 0;
}

void ClrBits_state_rbm_maf_dif_ch(void)
{
    state_rbm_maf_dif_ch &= 0xFD;
}

void Calc_RBM_MAF_Dif_CH(void)
{
    unsigned long r;

    if (!FLAG(lv_dc))
        return;
    if (!(state_rbm_maf_dif_ch & 1) && TST(cdn, 8))
        state_rbm_maf_dif_ch |= 1;
    if (!(state_rbm_maf_dif_ch & 2) && TST(cdn, 6))
        state_rbm_maf_dif_ch |= 2;
    if (!(state_rbm_maf_dif_ch & 4) && t_ast > 100 && FLAG(lv_ch))
        state_rbm_maf_dif_ch |= 4;
    r = Div_U32_U16_Round32((unsigned long)ctr_comp_rbm_maf_dif_ch << 16, ctr_cdn_rbm_maf_dif_ch) >> 3;
    rate_rbm_maf_dif_ch = r < 0xFFFF ? (unsigned)r : 0xFFFF;
}
