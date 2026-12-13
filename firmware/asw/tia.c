/*
 * Intake air and coolant temperatures.
 *
 * Acq_TIA_Mes: tia_mes from the sensor's voltage, its range and gradient
 * diagnoses (the substitute value while the fault is set), the start
 * value, and the plausibility diagnosis against the coolant temperature
 * after a cold soak (the spread of tia since start against a minimum
 * while driving slowly).
 *
 * Acq_TCO_Mes: the measured value from the ADC sum (v_tco_fil, tco_mes),
 * its range DTC (too high, or too low against the intake air), the value
 * taken over (tco) unless a fault or too big a step holds it, its
 * gradient DTC, and the substitute model (tco_sub_word): integrated by
 * the air mass's warm-up step in a state machine of intermittent faults
 * (0 idle, 1 and 2 debouncing, 3 confirmed, 4 waiting at a part-load cut,
 * 5 cooling towards the start temperature), its rationality DTCs (the
 * spread of the measurement against the model's), and with a fault the
 * substitute in tco. At standstill (eng_state below 2) the start values.
 *
 * The assembly was tia.a66's Acq_TCO_Mes, jumping through the table at
 * 4C88H (data_0xa0500.a66) into sub.a66's state arms with the step in R9,
 * all ending in sub.a66's tail popping the R6/R8/R9 it pushed. Here the
 * dispatch is a switch over near arms taking the step; the table still
 * holds their offsets (nothing jumps through it now), so this stays at
 * tia.a66's place in the layout. Both are near: vs_seq.c calls them, and
 * reads nothing afterwards (tools/callers.py). Replaces tia.a66 and
 * sub.a66.
 */
#include "tables.h"
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/dtc/dtc.h"
#include "bits.h"

void _near tco_sub_St0_Idle(unsigned k) __asm__("TCO_SUB_ST0_IDLE");
void _near tco_sub_St1_IS1_Deb(unsigned k) __asm__("TCO_SUB_ST1_IS1_DEB");
void _near tco_sub_St2_IS2_Deb(unsigned k) __asm__("TCO_SUB_ST2_IS2_DEB");
void _near tco_sub_St3_Hold(unsigned k) __asm__("TCO_SUB_ST3_HOLD");
void _near tco_sub_St4_PUC_Wait(unsigned k) __asm__("TCO_SUB_ST4_PUC_WAIT");
void _near tco_sub_St5_PUC_Subst(unsigned k) __asm__("TCO_SUB_ST5_PUC_SUBST");

#define CAM   lv_cam_err
#define ISA   lv_n_max_isa_err
#define LAM   lv_lam_lim_1_err
#define MAF   lv_cdn_diag_maf_dif_ch_int
#define STATE ZS_U8(tco_sub_state)
#define DEB   ZS_U16(tco_sub_deb_ctr)
#define WORD  tco_sub_word
#define GRP   ZS_U16(dtc_ncpl_0_)

/* the range DTC (P0110 family, record 0D15CH) with the result set before */
static void tia_dtc(void)
{
    DTC_Update_Debounced(dtc_rec_tia__addr, DTC_DESC(DTC_ID_TIA), c_abc_inc_tia, c_abc_max_tia);
    _putbit(TST(dtc_status_work, 6), lv_cam_err, 10);
    if (ZS_U8(dtc_done_tia) & 0x20)
        ZS_U16(dtc_ncpl_0_) &= 0xFBFF;
}

static _Bool any_err(void)
{
    return TST(lv_cam_err, 12) || TST(lv_cam_err, 13) || TST(lv_cam_err, 14) ||
           TST(lv_lam_lim_1_err, 0) || TST(lv_lam_lim_1_err, 1);
}

void _near Acq_TIA_Mes(void)
{
    unsigned char r;

    v_tia = (ZS_U16(adc_tia) & 0x3FF) >> 2;
    Get_IP_Byte_Y_Axis(CAL_AT(sst_utal_kf_tal), v_tia);
    tia_mes = Get_IP_Byte_2D_Table(CAL_AT(ip_tia__vtia));
    if (tia_mes > c_tia_max_diag) {
        if (TST(sched_flags2, 14)) {
            ZS_U8(dtc_test_result) = 2;
            tia_dtc();
        }
    } else if (tia_mes < c_tia_min_diag) {
        if (TST(ISA, 4) && TST(sched_flags2, 14)) {
            ZS_U8(dtc_test_result) = 1;
            tia_dtc();
        }
    } else {
        if (TST(sched_flags2, 14))
            tia_dtc();
        if (TST(lv_cam_err, 10)) {
            _putbit(1, ISA, 7);
        } else {
            unsigned char d = tia_mes < tia ? tia - tia_mes : tia_mes - tia;

            /* a jump bigger than the gradient limit is taken the time after */
            if (!TST(ISA, 7) && d > c_tia_grd_max_diag) {
                _putbit(1, ISA, 7);
            } else {
                tia = tia_mes;
                _putbit(0, ISA, 7);
            }
        }
    }
    _putbit(ZS_U8(dtc_abc_tia) != 0, ISA, 15);
    /* the substitute value */
    if (TST(lv_cam_err, 10)) {
        if (any_err() || tco >= c_tco_diag)
            tia = c_tia_sub_tol_diag;
        else
            tia = c_tia_sub_bol_diag;
    }
    if (TST(lv_pl, 4) && TST(lv_pl, 8))
        tia_st = tia;
    if (!TST(lv_ecu_stat, 9) || !TST(sched_flags2, 14))
        return;

    /* plausibility: the timers since the coolant passed its threshold and
       since driving */
    if (tco > c_tco_tia_plaus) {
        if (ZS_U16(t_tco_min_tia_plaus) == 0)
            ZS_U16(t_tco_min_tia_plaus) = 0;
        else
            ZS_U16(t_tco_min_tia_plaus)--;
    } else {
        ZS_U16(t_tco_min_tia_plaus) = c_t_tco_min_tia_plaus;
    }
    if (vs > c_vs_min_tia_plaus) {
        if (ZS_U8(t_vs_min_tia_plaus) == 0)
            ZS_U8(t_vs_min_tia_plaus) = 0;
        else
            ZS_U8(t_vs_min_tia_plaus)--;
    }
    if (Get_IP_Word_2D_Table_DWord_YByte((const struct ip2d *)ip2d_tia_t_is__near, tia_st) < t_is)
        _putbit(1, ISA, 10);
    if (!TST(lv_cam_err, 10) && !TST(lv_cam_err, 7) && !TST(lv_cam_err, 8) && !TST(lv_cam_err, 12) &&
        !TST(lv_lam_lim_1_err, 1) && !TST(lv_cam_err, 13) && !TST(lv_cam_err, 14) &&
        !TST(lv_lam_lim_1_err, 0) && t_ast > c_t_tia_plaus && TST(ISA, 10) &&
        (int)tco - (int)tco_st > (int)c_tco_dif_tia_plaus - 0x40 && ZS_U16(t_tco_min_tia_plaus) == 0 &&
        ZS_U8(t_vs_min_tia_plaus) == 0)
        _putbit(1, ISA, 5);
    else
        _putbit(0, ISA, 5);
    if (tia < tia_min_tia_plaus_diag)
        tia_min_tia_plaus_diag = tia;
    else if (tia > tia_max_tia_plaus_diag)
        tia_max_tia_plaus_diag = tia;

    if (!TST(ISA, 5) || vs >= c_vs_tia_plaus) {
        ZS_U8(t_vs_tia_plaus) = c_t_vs_tia_plaus;
        return;
    }
    if (ZS_U8(t_vs_tia_plaus) > 1) {
        ZS_U8(t_vs_tia_plaus)--;
        return;
    }
    ZS_U8(t_vs_tia_plaus) = 0;
    r = 0;
    if ((unsigned char)Abs_Dif_Wrap(tia, tia_st) < c_tia_plaus_diag) {
        unsigned char spread = Abs_Dif_Wrap(tia_max_tia_plaus_diag,
                                                                      tia_min_tia_plaus_diag);

        if (spread < Get_IP_Byte_2D_Table_DWord_YByte((const struct ip2d *)ip2d_tia_spread_max__near, tia_st))
            r = 8;
    }
    ZS_U8(dtc_test_result) = r;
    DTC_Update_Debounced(dtc_rec_tia_plaus_diag__addr, DTC_DESC(DTC_ID_TIA_PLAUS_DIAG), c_abc_inc_tia_plaus_diag, c_abc_max_tia_plaus_diag);
    _putbit(TST(dtc_status_work, 6), lv_cam_err, 11);
    if (ZS_U8(dtc_done_tia_plaus_diag) & 0x20)
        ZS_U16(dtc_ncpl_0_) &= 0xF7FF;
    if (!TST(ISA, 11) && ((unsigned char)Div_Ratio_U8_Sat(c_abc_max_tia_plaus_diag, c_abc_inc_tia_plaus_diag) >> 1))
        _putbit(1, ISA, 11);
}

/* the coolant range DTC (record 0D178H) */
static void range_dtc(void)
{
    DTC_Update_Debounced(dtc_rec_tco__addr, DTC_DESC(DTC_ID_TCO), c_abc_inc_tco, c_abc_max_tco);
    _putbit(TST(dtc_status_work, 6), CAM, 12);
    if (ZS_U8(dtc_done_tco) & 0x20)
        GRP &= 0xEFFF;
}

/* the rationality DTC (record 0D1A2H) */
static void rat_dtc(void)
{
    DTC_Update_Immediate(dtc_rec_tco_rat__addr, DTC_DESC(DTC_ID_TCO_RAT));
    _putbit(TST(dtc_status_work, 6), CAM, 15);
    if (ZS_U8(dtc_done_tco_rat) & 0x20)
        GRP &= 0x7FFF;
}

/* a fault that makes the substitute the coolant temperature */
static _Bool sub_fault(void)
{
    return TST(CAM, 12) || TST(LAM, 0) || (TST(CAM, 13) && TST(ISA, 9)) || (TST(CAM, 14) && TST(ISA, 13)) ||
           (TST(LAM, 1) && TST(lv_inh_fsd_cp, 9));
}

/* the model's warm-up step for the air mass: the close-start map while
   the intake air's start temperature is near the coolant's */
static unsigned step(void)
{
    unsigned a;

    if (((unsigned)tia_st << 8) > c_tco_st_tco_sub_min &&
        Abs_Diff_U16((unsigned)tco_st << 8, (unsigned)tia_st << 8) < c_tia_tco_dif_min_tco_sub) {
        a = Get_IP_Word_2D_Table_DWord_YWord(IP2D(ip2d_tco_sub_inc_diag_fast__near), maf_kgh);
        return Read_MulDiv_MD(a, Get_IP_Byte_3D_Table_DWord_XWord_YWord(IP3D(ip3d_fac_tco_sub_inc_fast__near), WORD, maf_kgh));
    }
    a = Get_IP_Word_2D_Table_DWord_YWord(IP2D(ip2d_tco_sub_inc_diag_slow__near), maf_kgh);
    return Read_MulDiv_MD(a, Get_IP_Byte_3D_Table_DWord_XWord_YWord(IP3D(ip3d_fac_tco_sub_inc_slow__near), WORD, maf_kgh));
}

static _Bool pl_cut(void)
{
    return TST(lv_pl, 2) || !TST(lv_ecu_stat, 9);
}

static void add(unsigned k)
{
    WORD = Sat_Add_U16_FFFF(WORD, k);
}

/* cooling towards the start temperature */
static void cool(unsigned k)
{
    WORD = Sat_Sub_U16(WORD, k);
    if (WORD < (unsigned)tco_st << 8)
        WORD = (unsigned)tco_st << 8;
}

static void to_puc(void)
{
    DEB = c_t_tco_sub_puc;
    STATE = 4;
}

/* integrating; the fault starts the first debounce, else idle */
static void restart(unsigned k)
{
    add(k);
    if (TST(MAF, 14)) {
        DEB = c_t_tco_sub_is_1;
        STATE = 1;
    } else {
        STATE = 0;
    }
}

void _near tco_sub_St0_Idle(unsigned k)
{
    if (pl_cut()) {
        to_puc();
        return;
    }
    add(k);
    if (TST(MAF, 14)) {
        DEB = c_t_tco_sub_is_1;
        STATE = 1;
    }
}

void _near tco_sub_St1_IS1_Deb(unsigned k)
{
    if (pl_cut()) {
        to_puc();
    } else if (TST(MAF, 14)) {
        if (--DEB != 0) {
            add(k);
        } else {
            DEB = c_t_tco_sub_is_2;
            STATE = 2;
        }
    } else {
        add(k);
        STATE = 0;
    }
}

void _near tco_sub_St2_IS2_Deb(unsigned k)
{
    if (pl_cut()) {
        to_puc();
    } else if (TST(MAF, 14)) {
        if (--DEB == 0) {
            add(k);
            STATE = 3;
        }
    } else {
        add(k);
        STATE = 0;
    }
}

void _near tco_sub_St3_Hold(unsigned k)
{
    if (pl_cut()) {
        to_puc();
        return;
    }
    add(k);
    if (!TST(MAF, 14))
        STATE = 0;
}

void _near tco_sub_St4_PUC_Wait(unsigned k)
{
    if (!pl_cut()) {
        restart(k);
    } else if (--DEB == 0) {
        cool(k);
        STATE = 5;
    }
}

void _near tco_sub_St5_PUC_Subst(unsigned k)
{
    if (!pl_cut())
        restart(k);
    else
        cool(k);
}

/* the spreads of the measurement and of the model since the start, and
   the rationality DTCs when the model moved but the measurement didn't */
static void rationality(void)
{
    if (!TST(lv_ecu_stat, 9) || !TST(sched_flags2, 14) || TST(ISA, 9))
        return;
    if (TST(CAM, 12) || TST(CAM, 14) || TST(LAM, 1) || TST(LAM, 0)) {
        ZS_U16(dtc_nena_0_) &= 0xDFFF;
        return;
    }
    if (tco_mes < tco_mes_min_diag)
        tco_mes_min_diag = tco_mes;
    else if (tco_mes > tco_mes_max_diag)
        tco_mes_max_diag = tco_mes;
    tco_mes_dif_diag = tco_mes_max_diag - tco_mes_min_diag;
    if (WORD < tco_sub_min_diag)
        tco_sub_min_diag = WORD;
    else if (WORD > tco_sub_max_diag)
        tco_sub_max_diag = WORD;
    tco_sub_dif_diag = tco_sub_max_diag - tco_sub_min_diag;
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tco_st__ip_tco_dif_diag), tco_st);
    if (Get_IP_Word_2D_Table(CAL_AT(ip_tco_sub_dif_min_diag__tco_st)) >= tco_sub_dif_diag)
        return;
    if (Get_IP_Byte_2D_Table(CAL_AT(ip_tco_mes_dif_min_diag__tco_st)) > tco_mes_dif_diag)
        ZS_U8(dtc_test_result) = 2;
    DTC_Update_Imm_V2(dtc_rec_tco_sub__addr, DTC_DESC(DTC_ID_TCO_SUB));
    _putbit(TST(dtc_status_work, 6), CAM, 13);
    if (ZS_U8(dtc_done_tco_sub) & 0x20)
        GRP &= 0xDFFF;
    if (TST(CAM, 13)) {
        ZS_U8(dtc_test_result) = 2;
        rat_dtc();
    }
    _putbit(1, ISA, 9);
}

/* with a fault the substitute, at most the tolerance, is the coolant
   temperature */
static void substitute(void)
{
    unsigned char t;

    if (!sub_fault())
        return;
    t = tco;
    if (t >= c_tco_sub_tol_diag) {
        tco = c_tco_sub_tol_diag;
        WORD = (unsigned)c_tco_sub_tol_diag << 8;
        return;
    }
    tco_sub_byte_1_ = t;
    add(step());
    if (tco_sub_byte_1_ >= c_tco_sub_tol_diag)
        WORD = (unsigned)c_tco_sub_tol_diag << 8;
    tco = tco_sub_byte_1_;
}

/* the measurement taken over unless a fault or too big a step holds it */
static void take_over(void)
{
    unsigned char d;

    if (sub_fault()) {
        _putbit(1, ISA, 6);
        return;
    }
    d = tco_mes >= tco ? tco_mes - tco : tco - tco_mes;
    if (!TST(ISA, 6) && d > c_tco_grd_max_diag) {
        _putbit(1, ISA, 6);
        return;
    }
    tco = tco_mes;
    _putbit(0, ISA, 6);
}

void _near Acq_TCO_Mes(void)
{
    unsigned q, c;
    unsigned char g;

    c = ZS_U8(tco_adc_cnt);
    q = _divu32((unsigned long)ZS_U16(tco_adc_sum) << 6, c);
    v_tco_fil = q;
    ZS_U16(tco_adc_sum) = 0;
    ZS_U8(tco_adc_cnt) = 0;
    Get_IP_Word_Y_Axis(CAL_AT(sst_utkw_kf_tkw), q);
    tco_mes = Get_IP_Byte_2D_Table(CAL_AT(ip_tco__vtco));
    if (tco_mes > c_tco_max_diag) {
        if (TST(sched_flags2, 14)) {
            ZS_U8(dtc_test_result) = 2;
            range_dtc();
        }
    } else if (tco_mes < c_tco_min_diag) {
        /* too low unless the intake air is too cold to tell (or its own
           sensor faulty), the cold start check aside */
        if (TST(sched_flags2, 14) &&
            (!(tia < c_tia_tco_diag || TST(CAM, 10) || TST(CAM, 11)) || TST(ISA, 4))) {
            ZS_U8(dtc_test_result) = 1;
            range_dtc();
        }
    } else {
        if (TST(sched_flags2, 14))
            range_dtc();
        take_over();
    }
    _putbit(ZS_U8(tco_diag_ena) != 0, ISA, 14);
    if (TST(lv_ecu_stat, 9) && TST(sched_flags2, 14)) {
        g = tco_mes > ZS_U8(tco_mes_z) ? tco_mes - ZS_U8(tco_mes_z) : ZS_U8(tco_mes_z) - tco_mes;
        ZS_U8(tco_mes_grd) = g;
        ZS_U8(tco_mes_z) = tco_mes;
        if (ZS_U8(tco_mes_grd) > c_tco_mes_grd_max_diag)
            ZS_U8(dtc_test_result) = 2;
        DTC_Update_Debounced(dtc_rec_tco_grd__addr, DTC_DESC(DTC_ID_TCO_GRD), c_abc_inc_tco_grd_diag, c_abc_max_tco_grd_diag);
        _putbit(TST(dtc_status_work, 6), LAM, 0);
        if (ZS_U8(dtc_done_tco_grd) & 0x20)
            ZS_U16(dtc_ncpl_1_) &= 0xFFFE;
    }
    if (eng_state < 2) {
        /* the start values */
        if (TST(lv_pl, 4) && TST(lv_pl, 8)) {
            tco_st = tco;
            tco_mes_max_diag = tco;
            tco_mes_min_diag = tco;
            WORD = (unsigned)tco_st << 8;
            tco_sub_max_diag = WORD;
            tco_sub_min_diag = WORD;
        } else if (TST(MAF, 11)) {
            tco_st = tco;
        }
    } else {
        if (!TST(CAM, 12)) {
            if (t_dly_tco_sub != 0) {
                t_dly_tco_sub--;
            } else {
                unsigned k = step();

                switch (STATE) {
                case 0: tco_sub_St0_Idle(k); break;
                case 1: tco_sub_St1_IS1_Deb(k); break;
                case 2: tco_sub_St2_IS2_Deb(k); break;
                case 3: tco_sub_St3_Hold(k); break;
                case 4: tco_sub_St4_PUC_Wait(k); break;
                case 5: tco_sub_St5_PUC_Subst(k); break;
                default: STATE = 0; break;
                }
            }
            if (WORD > 0xFE00)
                WORD = 0xFE00;
        }
        rationality();
        substitute();
    }
    if (!(GRP & 0x2000) && !TST(CAM, 13) && !(GRP & 0x4000) && !TST(CAM, 14))
        rat_dtc();
}
