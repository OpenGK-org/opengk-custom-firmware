/*
 * The engine speed limit (n_max_thd: the lowest of the standstill, gear,
 * sensor-fault, throttle-fault, speed-ratio, cranking and transmission
 * limits, at least c_n_max_thd_min), the fuel pump request on the speed
 * ratio, the vehicle speed from the rear wheel's segment times with its
 * roughness check, and the start values of the temperatures and their
 * plausibility windows.
 *
 * Split from vs_seq.a66, which keeps Diag_TPS_Det and its arms
 * (Sched_TempDiag_Task, CylSeq_Cyl1-4: near `JMPI` targets ending in the
 * tail that pops its R9). Callers read nothing afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Reset_n_max_thd_49e(void) __asm__("RESET_N_MAX_THD_49E");
void EngSpeedLimit_Coord(void) __asm__("ENGSPEEDLIMIT_COORD");
void Set_Out_FuelReq_2(void) __asm__("SET_OUT_FUELREQ_2");
void Calc_VS_RR(void) __asm__("CALC_VS_RR");
void Acq_TIA_TCO_Inputs(void) __asm__("ACQ_TIA_TCO_INPUTS");
void Calc_TIA_TCO_Plaus(void) __asm__("CALC_TIA_TCO_PLAUS");
void Diag_TPS_Det(void) __asm__("DIAG_TPS_DET");
void DTC_Update_Debounced(unsigned rec, unsigned dtc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define ISA lv_n_max_isa_err
#define CRK lv_crk_tooth_err
#define U8(n)  ZS_U8(n)
#define U16(n) ZS_U16(n)

void Reset_n_max_thd_49e(void)
{
    n_max_thd = 0x1FE0;
    n_max_vs_0 = 0xFF;
    _putbit(0, ISA, 1);
    _putbit(0, ISA, 0);
    _putbit(0, CRK, 15);
    _putbit(0, CRK, 14);
    _putbit(0, CRK, 13);
    _putbit(0, CRK, 12);
}

/* the fuel pump request without the speed-ratio bit */
static void fuel_req(void)
{
    if (U8(state_fuel_req) == 0) {
        _putbit(1, state_out_fault, 13);
        if (!TST(state_out_req, 4))
            _putbit(1, state_out_diag, 13);
    } else {
        _putbit(0, state_out_fault, 13);
        if (!TST(state_out_req, 4))
            _putbit(0, state_out_diag, 13);
    }
}

static unsigned min8(unsigned char a, unsigned char b)
{
    return a < b ? a : b;
}

void EngSpeedLimit_Coord(void)
{
    unsigned a, b, d, e, n;

    /* standstill: the limit after the time at idle with the engine warm */
    if (vs == 0 && !TST(lv_ct, 0) && !TST(abs_def, 2) && tco > c_tco_n_max_vs_0 &&
        (n_32 > c_n_max_vs_0 || TST(CRK, 12)) &&
        !TST(lv_cam_err, 5) && !TST(lv_cam_err, 12) && !TST(lv_cam_err, 13) && !TST(lv_cam_err, 14) &&
        !TST(lv_lam_lim_1_err, 0) && !TST(lv_lam_lim_1_err, 1) && !TST(lv_cam_err, 7) &&
        !TST(lv_cam_err, 8)) {
        if (U16(lv_vs_cdc4) >= c_t_n_max_vs_0) {
            _putbit(1, CRK, 12);
            n_max_vs_0 = c_n_max_vs_0;
        } else {
            U16(lv_vs_cdc4)++;
        }
    } else {
        _putbit(0, CRK, 12);
        U16(lv_vs_cdc4) = 0;
        n_max_vs_0 = 0xFF;
    }
    /* the gear */
    if (!TST(lv_cam_err, 7) && !TST(lv_cam_err, 8) &&
        ((!TST(abs_def, 4) && gr_mt >= c_gr_mt) || (TST(abs_def, 4) && gr_at >= c_gr_at))) {
        U8(lv_vs_c34a) = c_n_max_gr;
        _putbit(1, CRK, 13);
    } else {
        U8(lv_vs_c34a) = 0xFF;
        _putbit(0, CRK, 13);
    }
    /* the speed sensors */
    if ((TST(lv_cam_err, 7) || TST(lv_cam_err, 8)) && (!TST(abs_def, 4) || gr_at >= c_gr_at)) {
        U8(lv_vs_c34b) = c_n_max_vs_err;
        _putbit(1, CRK, 14);
    } else {
        U8(lv_vs_c34b) = 0xFF;
        _putbit(0, CRK, 14);
    }
    /* throttle and air mass both failed */
    if ((TST(lv_cam_err, 0) || TST(lv_cam_err, 1)) && (TST(lv_cam_err, 2) || TST(lv_cam_err, 3))) {
        U8(lv_vs_c34c) = c_n_max_tps_maf_err;
        _putbit(1, CRK, 15);
    } else {
        U8(lv_vs_c34c) = 0xFF;
        _putbit(0, CRK, 15);
    }
    /* the idle actuator */
    if ((TST(lv_dur_igc_0_err, 13) && (U8(g_d426) & 2)) || (TST(lv_dur_igc_0_err, 14) && (U8(g_d434) & 5))) {
        _putbit(1, ISA, 0);
        if (TST(lv_cam_err, 0) || TST(lv_cam_err, 1)) {
            U8(lv_vs_c34d) = c_n_max_isa_err;
        } else {
            Get_IP_Byte_Y_Axis(CAL_AT(sst_dk_kf_nmax_diag_1), tps);
            U8(lv_vs_c34d) = Get_IP_Byte_2D_Table(CAL_AT(ip_n_max_isa_err__tps));
        }
    } else {
        U8(lv_vs_c34d) = 0xFF;
        _putbit(0, ISA, 0);
    }
    /* the speed ratio */
    vs_ratio = Div_Frac_U16_Q16((unsigned)U8(vs_max) << 3, (unsigned)vs << 8);
    n_max_vs_max = Mul_Shift_U16_Sat32(n_C93C, vs_ratio, 11);
    if (n_max_vs_max > 0x1FE0)
        n_max_vs_max = 0x1FE0;
    if (vs_ratio <= 0x7FF) {
        _putbit(1, ISA, 1);
        if (pat_inh_iv == 8) {
            if (TST(state_out_fault, 13) && U16(lv_vs_f984) == 0)
                U16(lv_vs_f984) = c_t_efp;
        } else {
            U16(lv_vs_f984) = 0;
            U8(state_fuel_req) &= 0xFB;
            fuel_req();
        }
    } else {
        _putbit(0, ISA, 1);
        U16(lv_vs_f984) = 0;
        U8(state_fuel_req) &= 0xFB;
        fuel_req();
    }
    U8(lv_vs_c34e) = U8(crank_tim_6) == 0 ? 0xFF : c_n_max_crk_lih;
    if (!TST(lv_ch, 6))
        n_max_tm = TST(abs_def, 4) ? c_n_max_at : c_n_max_mt;
    else
        n_max_tm = TST(abs_def, 4) ? c_n_max_at_dt : c_n_max_mt_dt;

    /* the lowest */
    a = min8(n_max_vs_0, U8(lv_vs_c34a));
    b = min8(U8(lv_vs_c34b), U8(lv_vs_c34c));
    if (b < a)
        a = b;
    d = n_max_vs_max >> 5;
    if ((unsigned char)d > U8(lv_vs_c34d))
        d = U8(lv_vs_c34d);
    e = min8(U8(lv_vs_c34e), n_max_tm);
    if (e < d)
        d = e;
    n = d < a ? d : a;
    if (c_n_max_thd_min > n)
        n = c_n_max_thd_min;
    n_max_thd = n << 5;
}

void Set_Out_FuelReq_2(void)
{
    U8(state_fuel_req) |= 4;
    fuel_req();
}

/* a segment time (40 us) to 1/1.5: x * AAAAh >> 15, FFFFh past BFFFh */
static unsigned seg_t(unsigned x)
{
    if (x > 0xBFFF)
        return 0xFFFF;
    return (unsigned)(((unsigned long)x * 0xAAAAU) >> 15);
}

void Calc_VS_RR(void)
{
    if (vs != 0 && !TST(lv_cam_err, 8) && !TST(lv_cam_err, 7))
        vs_rr = vs;
    else
        vs_rr = 0;
    if (vs_rr <= c_vs_min_rr || vs_rr >= c_vs_max_rr) {
        wheel_grd_mmv = 0;
        wheel_grd = 0;
        _putbit(0, ISA, 3);
        U8(g_f4a3) = *(unsigned char *)*(unsigned *)(U16(p_vs_meas) + 6);
    } else {
        unsigned char end;

        Get_IP_Byte_Y_Axis(CAL_AT(ldp_vs_rr_ip_wheel_grd_mmv_thd), vs_rr);
        wheel_grd_mmv_thd = Get_IP_Word_2D_Table(CAL_AT(ip_wheel_grd_mmv_thd__vs_rr));
        end = *(unsigned char *)*(unsigned *)(U16(p_vs_meas) + 6);
        /* each new segment time in the ring: the change from the one before */
        while (end != U8(g_f4a3)) {
            if (!TST(ISA, 3)) {
                _putbit(1, ISA, 3);
            } else {
                unsigned ring = *(unsigned *)(U16(p_vs_meas) + 0x0A);
                const unsigned *t1 = (const unsigned *)(ring + ((U8(g_f4a3) - 1U) & 15U) * 4U);
                const unsigned *t0;

                U16(tmp32_lo) = t1[0];
                U16(tmp32_hi) = t1[1];
                t0 = (const unsigned *)(*(unsigned *)(U16(p_vs_meas) + 0x0A) + (unsigned)U8(g_f4a3) * 4U);
                U16(vs_div_num_lo) = t0[0];
                U16(vs_div_num_hi) = t0[1];
                seg_t_mes_1_rr_bas = U16(tmp32_hi) != 0 ? 0xFFFF : U16(tmp32_lo);
                seg_t_mes_0_rr_bas = U16(vs_div_num_hi) != 0 ? 0xFFFF : U16(vs_div_num_lo);
                seg_t_mes_1_rr = seg_t(seg_t_mes_1_rr_bas);
                seg_t_mes_0_rr = seg_t(seg_t_mes_0_rr_bas);
                if (seg_t_mes_0_rr <= 0xF424 && seg_t_mes_1_rr <= 0xF424) {
                    wheel_grd = Div_Frac_U16_Q16(Abs_Diff_U16(seg_t_mes_1_rr, seg_t_mes_0_rr), seg_t_mes_1_rr);
                    wheel_grd_mmv = Interp_U16(wheel_grd_mmv, wheel_grd, c_wheel_grd_crlc_rr);
                    if (wheel_grd_mmv > wheel_grd_mmv_thd) {
                        sum_rr++;           /* SUBB sum_rr,ONES */
                        U16(g_f77a) = c_dly_er_rr;
                        _putbit(1, ISA, 2);
                    }
                }
            }
            U8(g_f4a3) = (U8(g_f4a3) + 1) & 15;
        }
    }
    if (TST(ISA, 2)) {
        if (U16(g_f77a) == 0)
            _putbit(0, ISA, 2);
        else
            U16(g_f77a)--;
    }
}

void Acq_TIA_TCO_Inputs(void)
{
    _putbit(1, ISA, 7);
    _putbit(0, ISA, 11);
    v_tia = (U16(lv_tco_fa86) & 0x3FF) >> 2;
    Get_IP_Byte_Y_Axis(CAL_AT(sst_utal_kf_tal), v_tia);
    tia_mes = Get_IP_Byte_2D_Table(CAL_AT(ip_tia__vtia));
    if (tia_mes > c_tia_max_diag || tia_mes < c_tia_min_diag)
        _putbit(1, ISA, 8);
    else
        tia = tia_mes;
    U8(lv_tco_d16b) = 1;
    DTC_Update_Debounced(0xD16A, 0x5320, c_abc_inc_tia_plaus_diag, c_abc_max_tia_plaus_diag);
    _putbit(TST(dtc_status_work, 6), lv_cam_err, 11);
    if (U8(lv_tco_d174) & 0x20)
        U16(dtc_grp_maf_dif) &= 0xF7FF;
    _putbit(1, ISA, 6);
    v_tco_word = (U16(g_fa80) & 0x3FF) << 6;
    U16(tco_adc_sum) = 0;
    v_tco_fil = v_tco_word;
    U8(tco_adc_cnt) = 0;
    Get_IP_Word_Y_Axis(CAL_AT(sst_utkw_kf_tkw), v_tco_word);
    U8(tco_mes_z) = tco_mes = Get_IP_Byte_2D_Table(CAL_AT(ip_tco__vtco));
    if (tco_mes > c_tco_max_diag || tco_mes < c_tco_min_diag) {
        if (TST(ISA, 8))
            tia = c_tia_sub_tol_diag;
        if (TST(lv_cam_err, 10) || TST(lv_cam_err, 11) || TST(ISA, 8))
            tco = c_tco_sub_bol_diag;
        else
            tco = tia;
    } else {
        if (TST(ISA, 8))
            tia = tco_mes < c_tco_diag ? c_tia_sub_bol_diag : c_tia_sub_tol_diag;
        tco = tco_mes;
    }
    tco_sub_dif_diag = 0;
    tco_mes_dif_diag = 0;
    Diag_TPS_Det();
    Diag_TPS_Det();
    Diag_TPS_Det();
    Diag_TPS_Det();
    Diag_TPS_Det();
}

void Calc_TIA_TCO_Plaus(void)
{
    tia_st = tia;
    tia_max_tia_plaus_diag = tia;
    tia_min_tia_plaus_diag = tia;
    tco_st = tco;
    tco_mes_max_diag = tco;
    tco_mes_min_diag = tco;
    tco_sub_word = (unsigned)tco_st << 8;
    tco_sub_max_diag = tco_sub_word;
    tco_sub_min_diag = tco_sub_word;
    t_dly_tco_sub = c_t_dly_tco_sub;
    if (!TST(obd_sf, 13)) {
        _putbit(0, ISA, 9);
        U8(lv_tco_c356) = c_t_vs_min_tia_plaus;
        _putbit(0, ISA, 10);
    }
    if (TST(lv_cam_err, 12) || TST(lv_cam_err, 13) || TST(lv_cam_err, 14) || TST(lv_lam_lim_1_err, 0) ||
        !TST(lv_conf_mis, 1)) {
        _putbit(1, lv_inh_fsd_cp, 9);
        return;
    }
    if (!TST(obd_sf, 13) || !TST(lv_inh_fsd_cp, 9) || state_th_diag == 0)
        U8(tco_sub_state) = 0;
}
