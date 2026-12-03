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

void Init_Misfire_Counters(void) __asm__("INIT_MISFIRE_COUNTERS");
void Calc_Mis_Rate_Err(void) __asm__("CALC_MIS_RATE_ERR");
void Calc_Mis_Inh_IV(void) __asm__("CALC_MIS_INH_IV");
void Diag_DTC_dd496(void) __asm__("DIAG_DTC_DD496");
void Diag_DTC_dd4a4(void) __asm__("DIAG_DTC_DD4A4");

void DTC_Update_Debounced(unsigned rec, unsigned dtc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED");
void DTC_Update_Immediate(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_IMMEDIATE");
void DTC_Status_Proc_1(unsigned id) __asm__("DTC_STATUS_PROC_1");
void DTC_Status_Proc_2(unsigned id) __asm__("DTC_STATUS_PROC_2");
void Eval_DTC_Status(unsigned id) __asm__("EVAL_DTC_STATUS");
_Bool Calc_Mis_Rate_FromFault(unsigned id) __asm__("CALC_MIS_RATE_FROMFAULT");
void Check_N_Window(unsigned p) __asm__("CHECK_N_WINDOW");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define U8(n) ZS_U8(n)
#define U16(n) ZS_U16(n)
#define W(a) (*(unsigned *)(a))
#define result U8(dtc_test_result)
#define B4 lv_er_carb_b4
#define CNT_A ((unsigned *)0xCA7AU)
#define CNT_B ((unsigned *)0xCA84U)
#define ACT_OFF (TST(lv_act_diagcps, 15) && !TST(lv_carb_err, 9))

/* cylinder c's misfire DTC (its status into lv_ecu_err bit 7 + c) */
#define CYL_DTC(c, done) do { \
        DTC_Update_Debounced(0xD4B2 + 14 * (c), 0x5848 + 22 * (c), c_abc_max_er, c_abc_max_er); \
        _putbit(TST(dtc_status_work, 6), lv_ecu_err, 7 + (c)); \
        if (U8(done) & 0x20) \
            U16(dtc_st_grp_ecu) &= ~(0x80U << (c)); \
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
    if (TST(lv_conf_mis, 2))
        U8(msk_inj_cyl_ok) = inh_iv_as | (with ? U8(inh_iv_mis) : 0) | U8(imob_c286);
    else
        U8(msk_inj_cyl_ok) = inh_iv_as | U8(lv_iga_c2ea) | U8(imob_c286);
}

void Init_Misfire_Counters(void)
{
    if (!TST(lv_conf_mis, 2))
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
    U8(g_d4b3) = 1;
    CYL_DTC(0, dtc_flg_mis_cyl0);
    U8(g_d4c1) = 1;
    CYL_DTC(1, dtc_flg_mis_cyl1);
    U8(g_d4cf) = 1;
    CYL_DTC(2, dtc_flg_mis_cyl2);
    U16(mis_a_3_) = 0;
    U16(mis_b_3_) = 0;
    U8(g_d4dd) = 1;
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
    } else if (TST(obd_sf, 13)) {
        Eval_DTC_Status(0x47);
        Eval_DTC_Status(0x48);
        Eval_DTC_Status(0x49);
        Eval_DTC_Status(0x4A);
    }
    if (TST(B4, 3))
        thd = TST(lv_conf_mis, 10) ? c_mis_b4_thd_at : c_mis_b4_thd;
    else
        thd = TST(lv_conf_mis, 10) ? c_mis_b1_thd_at : c_mis_b1_thd;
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
    if (!TST(lv_cdn_diag_maf_dif_ch_int, 11)) {
        unsigned lo = U16(mis_nr_tdc_er), hi = U16(mis_nr_tdc_er_hi);

        U16(tmp32_lo) = lo;
        U16(tmp32_hi) = hi;
        U16(mis_nr_tdc_er_hw) = U16(tmp32_hi);
        U16(mis_nr_tdc_er_lw) = U16(tmp32_lo);
        if (!TST(lv_act_diagcps, 15) && U8(er_igc_dur_iv_sum) >= 0x32) {   /* a misfire counted */
            unsigned char f, s;

            Get_IP_Byte_Y_Axis(CAL_AT(sst_n_kf_wf_auss_a), U16(mis_crank_seg) >> 5);
            Get_IP_Byte_X_Axis(CAL_AT(sst_lm_kf_wf_auss_a), U8(diag_d049));
            f = Get_IP_Byte_3D_Table(CAL_AT(ip_mis_a_fac__n__maf));
            s = U8(seg_nr_er);
            CNT_A[s] += f;
            CNT_B[U8(seg_nr_er)] += 1;
            U16(mis_sum_a)++;
            U16(mis_sum_b)++;
            Check_N_Window(0xCA68);
            Check_N_Window(0xCA6C);
        }
        if (n_32 <= c_n_mis_ftp_max && U8(lv_iga_cc2b) <= c_maf_mis_ftp_max)
            U16(mis_nr_a_inside_ftp)++;
        if (!ACT_OFF && ++U16(mis_nr_tdc_a) == 0x190)
            window_a();
        _putbit(U8(mis_nr_off_iv) > 0, B4, 12);
        if (!ACT_OFF && ++U16(mis_nr_tdc_b) == 0x7D0)
            window_b();
        Diag_DTC_dd4a4();
    }
    _putbit((lv_cam_err & 0x006C) || (lv_dur_igc_0_err & 0x000F) || (lv_cps_err & 0x0060) || !TST(can_fd58, 12),
            B4, 6);
    _putbit((lv_cam_err & 0x006C) || TST(lv_carb_err, 9) || !TST(can_fd58, 12) || TST(lv_diag_trip_avl_ivvt, 4)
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

void Diag_DTC_dd496(void)
{
    if (TST(lv_act_diagcps, 13))
        result = 1;
    DTC_Update_Debounced(0xD496, 0x581C, c_abc_inc_t_seg_diag, c_abc_max_t_seg_diag);
    _putbit(TST(dtc_status_work, 6), lv_ecu_err, 5);
    if (U8(diag_d4a0) & 0x20)
        U16(dtc_st_grp_ecu) &= 0xFFDF;
}

/* two or more cylinders misfiring */
void Diag_DTC_dd4a4(void)
{
    unsigned char n = TST(lv_ecu_err, 7) + TST(lv_ecu_err, 8) + TST(lv_ecu_err, 9) + TST(lv_ecu_err, 10);

    if (n >= 2)
        result = 1;
    DTC_Update_Immediate(0xD4A4, 0x5832);
    _putbit(TST(dtc_status_work, 6), lv_ecu_err, 6);
    if (U8(diag_d4ae) & 0x20)
        U16(dtc_st_grp_ecu) &= 0xFFBF;
}
