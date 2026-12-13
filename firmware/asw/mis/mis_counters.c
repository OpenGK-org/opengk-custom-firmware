/*
 * The misfire rate: per cylinder counts (0CA7AH the weighted A counts,
 * 0CA84H the B counts) over the catalyst-damaging window (A, 400 TDC)
 * and the emission window (B, 2000 TDC), their thresholds, the cylinders'
 * DTCs (47h-4Ah: records 0D4B2H + 14 c), the injection valve switched off
 * for the worst cylinder, the error flags in lv_er_carb_b4 (4 A fault,
 * 5 B fault, 3 B evaluated once, 6/7 the diagnosis inhibited, 12 a valve
 * off), and the crank-signal and multiple-misfire DTCs. Replaces
 * mis_counters.a66. Callers read no registers afterwards beyond R6-R9
 * (tools/callers.py; Calc_Mis_Rate_Err's caller, seg_er.c, doesn't read
 * the USR0 it leaves).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/dtc/dtc.h"
#include "asw/iga/iga.h"
#include "asw/mis/mis.h"
#include "asw/work/work.h"
#include "bits.h"

void Calc_Mis_Inh_IV(void) __asm__("CALC_MIS_INH_IV");

#define U8(n) ZS_U8(n)
#define U16(n) ZS_U16(n)
#define result U8(dtc_test_result)
#define B4 lv_er_carb_b4
#define CNT_A ((unsigned *)mis_a_0___addr)
#define CNT_B ((unsigned *)mis_b_0___addr)
#define ACT_OFF (FLAG(lv_er_fdout) && !FLAG(lv_state_crk_osc))

/* cylinder c's misfire DTC (its status into lv_ecu_err bit 7 + c) */
#define CYL_DTC(c, done) do { \
        DTC_Update_Debounced(dtc_rec_p0301__addr + 14 * (c), DTC_DESC(DTC_ID_0x47_P0301_MISFIRE_CYL_1) + 22 * (c), c_abc_max_er, c_abc_max_er); \
        _putbit(TST(dtc_status_work, 6), lv_ecu_err, 7 + (c)); \
        if (U8(done) & 0x20) \
            U16(dtc_ncpl_4_) &= ~(0x80U << (c)); \
    } while (0)

#define ALL_CYL_DTC() do { \
        CYL_DTC(0, dtc_flg_mis_cyl0); \
        CYL_DTC(1, dtc_flg_mis_cyl1); \
        CYL_DTC(2, dtc_flg_mis_cyl2); \
        CYL_DTC(3, dtc_flg_mis_cyl3); \
    } while (0)

/* the valves allowed to inject (with: the misfire's inhibitions) */
static void inj_mask(int with)
{
    if (FLAG(lv_conf_mis))
        U8(msk_inj_cyl_ok) = inh_iv_as | (with ? U8(inh_iv_mis) : 0) | U8(imob_inj_cut);
    else
        U8(msk_inj_cyl_ok) = inh_iv_as | U8(msk_cyl_igc_off) | U8(imob_inj_cut);
}

void Init_Misfire_Counters(void)
{
    if (!FLAG(lv_conf_mis))
        return;
    U16(mis_nr_tdc_a) = 0;
    U16(mis_nr_tdc_b) = 2;
    U8(mis_a_win_n_32_unt) = 0;
    U8(mis_a_win_n_32_ob) = 0;
    U8(mis_a_win_lm_unt) = 0;
    U8(mis_a_win_lm_ob) = 0;
    U8(mis_b_win_n_32_unt) = 0;
    U8(mis_b_win_n_32_ob) = 0;
    U8(mis_b_win_lm_unt) = 0;
    U8(mis_b_win_lm_ob) = 0;
    U16(mis_sum_a) = 0;
    U16(mis_a_0_) = 0;
    U16(mis_a_1_) = 0;
    U16(mis_a_2_) = 0;
    U16(mis_sum_b) = 0;
    U16(mis_b_0_) = 0;
    U16(mis_b_1_) = 0;
    U16(mis_b_2_) = 0;
    U8(mis_nr_a) = U8(ctr_mis_a);
    U8(mis_nr_b) = U8(ctr_mis_b);
    U16(mis_nr_a_inside_ftp) = 0;
    U8(mis_a_obd_ctr) = 0;
    U8(mis_b4_obd_ctr) = 0;
    U8(ctr_mis_b_startup) = 0;
    _putbit(0, obd_sf, 3);
    _putbit(0, B4, 4);
    _putbit(0, B4, 5);
    U8(inh_iv_mis) = 0;
    inj_mask(0);
    U8(mis_nr_off_iv) = 0;
    U8(dtc_abc_mis_cyl0) = 1;
    CYL_DTC(0, dtc_flg_mis_cyl0);
    U8(dtc_abc_mis_cyl1) = 1;
    CYL_DTC(1, dtc_flg_mis_cyl1);
    U8(dtc_abc_mis_cyl2) = 1;
    CYL_DTC(2, dtc_flg_mis_cyl2);
    U16(mis_a_3_) = 0;
    U16(mis_b_3_) = 0;
    U8(dtc_abc_mis_cyl3) = 1;
    CYL_DTC(3, dtc_flg_mis_cyl3);
    U8(igc_diag_mis) = 0;
    U8(iv_diag_mis) = 0;
}

/* an injector's DTC both confirmed and active */
static int inj_fault(void)
{
    return (U8(dtc_st_inj_cyl0) & 0x42) == 0x42 || (U8(dtc_st_inj_cyl1) & 0x42) == 0x42
           || (U8(dtc_st_inj_cyl2) & 0x42) == 0x42 || (U8(dtc_st_inj_cyl3) & 0x42) == 0x42;
}

/* cylinder c in window A: counted above the minimum or the worst */
#define A_CYL(c, cnt, st, done) do { \
        if (U16(cnt) > c_mis_a_min_nr || worst == (c)) { \
            DTC_Status_Proc_1(0x47 + (c)); \
            if (Calc_Mis_Rate_FromFault(0x47 + (c))) { \
                _putbit(1, B4, 4); \
                result = (U8(st) & 0x0F) | 1; \
            } \
        } \
        CYL_DTC(c, done); \
    } while (0)

#define B_CYL(c, cnt, st, done) do { \
        if (U16(cnt) > c_mis_b_min_nr || worst == (c)) { \
            _putbit(1, B4, 5); \
            DTC_Status_Proc_2(0x47 + (c)); \
            result = (U8(st) & 0x0F) | (TST(B4, 3) ? 4 : 2); \
        } \
        CYL_DTC(c, done); \
    } while (0)

static void window_a(void)
{
    unsigned sum = 0;
    unsigned char i, worst;

    _putbit(0, obd_sf, 3);
    for (i = 0; i < 4; i++)
        sum = Sat_Add_U16_FFFF(sum, CNT_A[i]);
    if (sum > c_mis_a_thd) {
        worst = ArgMax_U16_Arr(CNT_A, 4);
        if (U8(ctr_mis_a) != 0xFF) {
            U8(ctr_mis_a)++;
            U8(mis_nr_a) = U8(ctr_mis_a);
        }
        if (U16(mis_nr_a_inside_ftp) < c_mis_nr_a_min_ftp)
            U8(mis_a_obd_ctr) = 3;
        else if (U8(mis_a_obd_ctr) < 3)
            U8(mis_a_obd_ctr)++;
        U8(mis_n_bol) = U8(mis_a_win_n_32_unt);
        U8(mis_n_tol) = U8(mis_a_win_n_32_ob);
        U8(mis_maf_bol) = U8(mis_a_win_lm_unt);
        U8(mis_maf_tol) = U8(mis_a_win_lm_ob);
        A_CYL(0, mis_a_0_, dtc_st_mis_cyl0, dtc_flg_mis_cyl0);
        A_CYL(1, mis_a_1_, dtc_st_mis_cyl1, dtc_flg_mis_cyl1);
        A_CYL(2, mis_a_2_, dtc_st_mis_cyl2, dtc_flg_mis_cyl2);
        A_CYL(3, mis_a_3_, dtc_st_mis_cyl3, dtc_flg_mis_cyl3);
        if (TST(B4, 4)) {                       /* the worst valve off */
            if (!(U8(inh_iv_mis) & (1U << worst))) {
                if (U8(mis_nr_off_iv) < c_mis_max_nr_off_iv) {
                    U8(inh_iv_mis) |= 1U << worst;
                    inj_mask(1);
                    U8(mis_nr_off_iv)++;
                    U8(mis_nr_puc) = c_mis_min_nr_puc;
                    if (inj_fault())
                        _putbit(1, obd_sf, 3);
                } else {
                    _putbit(1, obd_sf, 3);
                }
            } else if (inj_fault()) {
                _putbit(1, obd_sf, 3);
            }
        }
    } else {
        if (U8(inh_iv_mis) == 0)
            _putbit(0, B4, 4);
        ALL_CYL_DTC();
    }
    U16(mis_nr_a_inside_ftp) = 0;
    U16(mis_nr_tdc_a) = 0;
    U8(mis_a_win_n_32_unt) = 0;
    U8(mis_a_win_n_32_ob) = 0;
    U8(mis_a_win_lm_unt) = 0;
    U8(mis_a_win_lm_ob) = 0;
    U16(mis_sum_a) = 0;
    U16(mis_a_0_) = 0;
    U16(mis_a_1_) = 0;
    U16(mis_a_2_) = 0;
    U16(mis_a_3_) = 0;
}

static void window_b(void)
{
    unsigned thd;
    unsigned char worst;

    if (U8(ctr_mis_b_startup) < 4) {
        U8(ctr_mis_b_startup)++;
    } else if (FLAG(lv_dc)) {
        Eval_DTC_Status(0x47);
        Eval_DTC_Status(0x48);
        Eval_DTC_Status(0x49);
        Eval_DTC_Status(0x4A);
    }
    if (TST(B4, 3))
        thd = FLAG(lv_conf_tcu_can) ? c_mis_b4_thd_at : c_mis_b4_thd;
    else
        thd = FLAG(lv_conf_tcu_can) ? c_mis_b1_thd_at : c_mis_b1_thd;
    if (thd < U16(mis_sum_b)) {
        worst = ArgMax_U16_Arr(CNT_B, 4);
        if (U8(ctr_mis_b) != 0xFF) {
            U8(ctr_mis_b)++;
            U8(mis_nr_b) = U8(ctr_mis_b);
        }
        if (TST(B4, 3) && U8(mis_b4_obd_ctr) < 4)
            U8(mis_b4_obd_ctr)++;
        if (!TST(B4, 3) || U8(mis_b4_obd_ctr) >= 4) {
            U8(mis_n_bol) = U8(mis_b_win_n_32_unt);
            U8(mis_n_tol) = U8(mis_b_win_n_32_ob);
            U8(mis_maf_bol) = U8(mis_b_win_lm_unt);
            U8(mis_maf_tol) = U8(mis_b_win_lm_ob);
            B_CYL(0, mis_b_0_, dtc_st_mis_cyl0, dtc_flg_mis_cyl0);
            B_CYL(1, mis_b_1_, dtc_st_mis_cyl1, dtc_flg_mis_cyl1);
            B_CYL(2, mis_b_2_, dtc_st_mis_cyl2, dtc_flg_mis_cyl2);
            B_CYL(3, mis_b_3_, dtc_st_mis_cyl3, dtc_flg_mis_cyl3);
        }
    } else {
        _putbit(0, B4, 5);
        ALL_CYL_DTC();
    }
    _putbit(1, B4, 3);
    U16(mis_nr_tdc_b) = 0;
    U8(mis_b_win_n_32_unt) = 0;
    U8(mis_b_win_n_32_ob) = 0;
    U8(mis_b_win_lm_unt) = 0;
    U8(mis_b_win_lm_ob) = 0;
    U16(mis_sum_b) = 0;
    U16(mis_b_0_) = 0;
    U16(mis_b_1_) = 0;
    U16(mis_b_2_) = 0;
    U16(mis_b_3_) = 0;
}

void Calc_Mis_Rate_Err(void)
{
    if (!FLAG(lv_es)) {
        unsigned lo = U16(mis_nr_tdc_er), hi = U16(mis_nr_tdc_er_hi);

        U16(tmp32_lo) = lo;
        U16(tmp32_hi) = hi;
        U16(mis_nr_tdc_er_hw) = U16(tmp32_hi);
        U16(mis_nr_tdc_er_lw) = U16(tmp32_lo);
        if (!FLAG(lv_er_fdout) && U8(er_igc_dur_iv_sum) >= 0x32) {   /* a misfire counted */
            unsigned char f, s;

            Get_IP_Byte_Y_Axis(CAL_AT(sst_n_kf_wf_auss_a), U16(mis_crank_seg) >> 5);
            Get_IP_Byte_X_Axis(CAL_AT(sst_lm_kf_wf_auss_a), U8(mis_maf_in_byte_1_));
            f = Get_IP_Byte_3D_Table(CAL_AT(ip_mis_a_fac__n__maf));
            s = U8(seg_nr_er);
            CNT_A[s] += f;
            CNT_B[U8(seg_nr_er)] += 1;
            U16(mis_sum_a)++;
            U16(mis_sum_b)++;
            Check_N_Window(&mis_a_win_n_32_unt);
            Check_N_Window(&mis_b_win_n_32_unt);
        }
        if (n_32 <= c_n_mis_ftp_max && U8(maf_word_byte_1_) <= c_maf_mis_ftp_max)
            U16(mis_nr_a_inside_ftp)++;
        if (!ACT_OFF && ++U16(mis_nr_tdc_a) == 0x190)
            window_a();
        _putbit(U8(mis_nr_off_iv) > 0, B4, 12);
        if (!ACT_OFF && ++U16(mis_nr_tdc_b) == 0x7D0)
            window_b();
        Diag_DTC_Mis();
    }
    _putbit((lv_cam_err & 0x006C) || (lv_dur_igc_0_err & 0x000F) || (lv_cps_err & 0x0060) || !FLAG(lv_cdn_vb_obd2),
            B4, 6);
    _putbit((lv_cam_err & 0x006C) || FLAG(lv_state_crk_osc) || !FLAG(lv_cdn_vb_obd2) || FLAG(lv_slv_ivvt_l_in_1_err)
            || TST(B4, 8), B4, 7);
}

void Calc_Mis_Inh_IV(void)
{
    if (U8(mis_nr_puc) != 0) {
        U8(mis_nr_puc)--;
        return;
    }
    U8(inh_iv_mis) = 0;
    inj_mask(0);
    U8(mis_nr_off_iv) = 0;
}

void Diag_DTC_T_Seg(void)
{
    if (FLAG(lv_seg_ad_lim))
        result = 1;
    DTC_Update_Debounced(dtc_rec_t_seg__addr, DTC_DESC(DTC_ID_0x45_P0315_T_SEG), c_abc_inc_t_seg_diag, c_abc_max_t_seg_diag);
    PUTFLAG(TST(dtc_status_work, 6), lv_seg_t_ad_err);
    if (U8(dtc_done_t_seg) & 0x20)
        U16(dtc_ncpl_4_) &= 0xFFDF;
}

/* two or more cylinders misfiring */
void Diag_DTC_Mis(void)
{
    unsigned char n = FLAG(lv_mis_0_err) + FLAG(lv_mis_1_err) + FLAG(lv_mis_2_err) + FLAG(lv_mis_3_err);

    if (n >= 2)
        result = 1;
    DTC_Update_Immediate(dtc_rec_mis__addr, DTC_DESC(DTC_ID_0x46_P0300_MIS));
    PUTFLAG(TST(dtc_status_work, 6), lv_mis_mpl_err);
    if (U8(dtc_done_mis) & 0x20)
        U16(dtc_ncpl_4_) &= 0xFFBF;
}
