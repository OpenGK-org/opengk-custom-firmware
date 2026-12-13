/*
 * The purge diagnosis's differential tank pressure: the sensor's samples
 * (a 16-entry ring at 0F7EEH, the mean of the last 10), its range and
 * shut-off valve DTCs, the plausibility window (the pressure, speed and
 * air-mass spans over a sample count) and its DTC, the noise DTC, and the
 * pressure (dtp_sword, a 4-entry ring at 0F80EH, its mean dtp_mv by
 * Div_S32_Signed in R4:R5 and R10:R11, compiler issue 41). Replaces
 * dtp_cp.a66; Acq_DiagCP_Pressure and Fill_DTP_Ring are near (CALLA, RET).
 * Callers read no registers afterwards beyond R6-R9 (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/dtc/dtc.h"
#include "asw/dtp/dtp.h"
#include "asw/misc/misc.h"
#include "bits.h"

void Diag_DTC_DTP_Plaus_Noise(unsigned which, unsigned fault) __asm__("DIAG_DTC_DTP_PLAUS_NOISE");

#define RING ((unsigned *)dtp_ring__addr)
#define DTP_RING ((int *)dtp_sword_ring__addr)
#define IDX ZS_U8(idx_cp_prs_ring)
#define DTP_IDX ZS_U8(idx_dtp_ring)
#define result ZS_U8(dtc_test_result)
#define NCPL ZS_U16(dtc_ncpl_2_)
#define NENA ZS_U16(dtc_nena_2_)

void _near Acq_DiagCP_Pressure(void)
{
    IDX = 16;
    do {
        IDX--;
        RING[IDX] = *(volatile unsigned *)adc_cp_prs__addr & 0x3FF;    /* read each step */
    } while (IDX != 0);
}

void _near Fill_DTP_Ring(int p)
{
    DTP_IDX = 4;
    do {
        DTP_IDX--;
        DTP_RING[DTP_IDX] = p;
    } while (DTP_IDX != 0);
}

/* the DTCs: the record's status bit 6 into lv_cps_err.bit, the group bit
   cleared (grp &= keep) when the done byte has bit 5 (macros: _putbit's
   bit number is a constant) */
#define DONE(bit, done, keep) do { \
        _putbit(TST(dtc_status_work, 6), lv_cps_err, bit); \
        if (ZS_U8(done) & 0x20) \
            NCPL &= (keep); \
    } while (0)
#define SENSOR() do { \
        DTC_Update_Debounced(dtc_rec_dtp_sens__addr, DTC_DESC(DTC_ID_0x27_P0452_P0453_DTP_SENS), c_abc_inc_dtp_sens, c_abc_max_dtp_sens); \
        DONE(7, dtc_done_dtp_sens, 0xFF7F); \
    } while (0)
#define SOV() do { \
        DTC_Update_Debounced(dtc_rec_sov_mecha__addr, DTC_DESC(DTC_ID_0x2F_P0449_SOV_MECHA), c_abc_inc_sov_mecha, c_abc_max_sov_mecha); \
        DONE(15, dtc_done_sov_mecha, 0x7FFF); \
    } while (0)

/* the pressure's mean over the last 10 samples, its range and the valve */
static void sensor(void)
{
    unsigned char i;
    unsigned v;

    v_dtp_mes = 0;
    for (i = (IDX - 10) & 0x0F; i != IDX; i = (i + 1) & 0x0F)
        v_dtp_mes += RING[i];
    v = v_dtp_mes / 10;
    v_dtp_mes = v;
    if (!FLAG(lv_cdn_vb_obd2)) {
        t_v_dtp_mes = 0;
    } else if (v > c_v_dtp_max_diag) {
        t_v_dtp_mes = 0;
        result = 1;
        SENSOR();
    } else if (v_dtp_mes <= c_v_dtp_min_sov) {
        if (t_v_dtp_mes < c_t_v_dtp_mes) {
            if (v_dtp_mes <= c_v_dtp_min_diag) {
                result = 2;
                SENSOR();
            } else {
                t_v_dtp_mes++;
                v_dtp = v_dtp_mes;
            }
        } else {
            if (FLAG(lv_st_end) && !FLAG(lv_act_diagcps) && !(lv_cps_err & 0x4380))
                result = 8;
            else
                result = 0;
            SOV();
            v_dtp = v_dtp_mes;
        }
    } else {
        t_v_dtp_mes = 0;
        v_dtp = v_dtp_mes;
        result = 0;
        SENSOR();
        SOV();
    }
}

static void window_reset(void)
{
    nr_dtp_con_diag_sample = c_nr_dtp_con_diag_sample;
    v_dtp_max_diag = v_dtp;
    v_dtp_min_diag = v_dtp;
    v_dtp_dif_diag = 0;
    maf_cps_max_diag = maf_cps;
    maf_cps_min_diag = maf_cps;
    maf_cps_dif_diag = 0;
    vs_dtp_max_diag = 0;
}

/* the plausibility window: the pressure must move with speed and air mass */
static void window(void)
{
    if (v_dtp > v_dtp_max_diag)
        v_dtp_max_diag = v_dtp;
    else if (v_dtp < v_dtp_min_diag)
        v_dtp_min_diag = v_dtp;
    v_dtp_dif_diag = Sat_Sub_U16(v_dtp_max_diag, v_dtp_min_diag);
    if (vs > vs_dtp_max_diag)
        vs_dtp_max_diag = vs;
    if (maf_cps > maf_cps_max_diag)
        maf_cps_max_diag = maf_cps;
    else if (maf_cps < maf_cps_min_diag)
        maf_cps_min_diag = maf_cps;
    maf_cps_dif_diag = Sat_Sub_U16(maf_cps_max_diag, maf_cps_min_diag);
    if ((lv_cps_err & 0x02C0) || (lv_cam_err & 0x0180) || (lv_inh_int_puc_1 & 0x0060)) {
        window_reset();
        NENA &= 0xFEFF;
    } else if (nr_dtp_con_diag_sample != 0) {
        nr_dtp_con_diag_sample--;
    } else {
        if (maf_cps_dif_diag > c_maf_cps_dif_min_diag && v_dtp > c_v_dtp_min_con_diag
            && vs_dtp_max_diag > c_vs_dtp_diag)
            Diag_DTC_DTP_Plaus_Noise(0, v_dtp_dif_diag < c_v_dtp_plaus_con_diag);
        window_reset();
    }
}

void DiagCP_Acq_Dtp(void)
{
    unsigned char i;
    long sum;

    if (conf_diagcp == 0)
        return;
    sensor();
    if (!FLAG(lv_es) && FLAG(lv_cdn_vb_obd2) && tam >= c_tam_min_diagcp)
        window();
    if (FLAG(lv_dtp_con_err)) {
        NENA &= 0xFDFF;
    } else if (cdn_dtp_noise_state_diag == 1) {
        Diag_DTC_DTP_Plaus_Noise(1, 0);
        cdn_dtp_noise_state_diag = 3;
    } else if (cdn_dtp_noise_state_diag == 2) {
        Diag_DTC_DTP_Plaus_Noise(1, 1);
        cdn_dtp_noise_state_diag = 4;
    }
    ZS_S16(dtp_sword_old) = dtp_sword;
    Get_IP_Word_Y_Axis(CAL_AT(ldp_v_dtp_ip_dtp), v_dtp);
    dtp_sword = Sat_Sub_S16((int)(Get_IP_Word_2D_Table(CAL_AT(ip_dtp__v_dtp)) + 0x8000U), dtp_ofs);
    DTP_RING[DTP_IDX] = dtp_sword;
    DTP_IDX = (DTP_IDX + 1) & 3;
    sum = 0;
    i = 4;
    do {
        i--;
        sum += DTP_RING[i];
    } while (i != 0);
    ZS_S32(dtp_sum_ring) = sum;
    dtp_mv = (int)Div_S32_Signed(sum, 4);
}

#define CON() do { \
        DTC_Update_Debounced(dtc_rec_dtp_con__addr, DTC_DESC(DTC_ID_0x28_P0451_DTP_CON), c_abc_inc_dtp_con, c_abc_max_dtp_con); \
        DONE(8, dtc_done_dtp_con, 0xFEFF); \
    } while (0)
#define NOISE() do { \
        DTC_Update_Immediate(dtc_rec_dtp_noise__addr, DTC_DESC(DTC_ID_0x29_P0454_DTP_NOISE)); \
        DONE(9, dtc_done_dtp_noise, 0xFDFF); \
    } while (0)

/* which 0: the plausibility DTC, 1: the noise DTC (debounced here) */
void Diag_DTC_DTP_Plaus_Noise(unsigned which, unsigned fault)
{
    unsigned char f = fault;

    switch ((unsigned char)which) {
    case 0:
        result = f ? 8 : 0;
        CON();
        break;
    case 1:
        if (f == 0) {
            ZS_U8(abc_dtp_noise) = 0;
            result = 0;
            NOISE();
        } else {
            ZS_U8(abc_dtp_noise) = Sat_Add_U8(ZS_U8(abc_dtp_noise), c_abc_inc_dtp_noise);
            if (ZS_U8(abc_dtp_noise) >= c_abc_max_dtp_noise)
                ZS_U8(abc_dtp_noise) = c_abc_max_dtp_noise;
            if (ZS_U8(abc_dtp_noise) == c_abc_max_dtp_noise) {
                result = 8;
                NOISE();
            }
        }
        break;
    default:
        break;
    }
}
