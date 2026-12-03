/*
 * The purge diagnosis's differential tank pressure: the sensor's samples
 * (a 16-entry ring at 0F7EEH, the mean of the last 10), its range and
 * shut-off valve DTCs, the plausibility window (the pressure, speed and
 * air-mass spans over a sample count) and its DTC, the noise DTC, and the
 * pressure (dtp_sword, a 4-entry ring at 0F80EH, its mean dtp_mv by
 * Div_S32_Signed in R4:R5 and R10:R11, compiler issue 41). Replaces
 * dtp_cp.a66; Acq_DiagCP_Pressure and Delay_Dc397 are near (CALLA, RET).
 * Callers read no registers afterwards beyond R6-R9 (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void _near Acq_DiagCP_Pressure(void) __asm__("ACQ_DIAGCP_PRESSURE");
void _near Delay_Dc397(int p) __asm__("DELAY_DC397");
void DiagCP_Acq_Dtp(void) __asm__("DIAGCP_ACQ_DTP");
void DiagCP_SetDTC_d300(unsigned which, unsigned fault) __asm__("DIAGCP_SETDTC_D300");

void DTC_Update_Debounced(unsigned rec, unsigned dtc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED");
void DTC_Update_Immediate(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_IMMEDIATE");
long Div_S32_Signed(long n __attribute__((c166_regparam("R4"))), long d __attribute__((c166_regparam("R10"))))
    __asm__("DIV_S32_SIGNED");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define RING ((unsigned *)0xF7EEU)
#define DTP_RING ((int *)0xF80EU)
#define IDX ZS_U8(idx_cp_prs_ring)
#define DTP_IDX ZS_U8(g_c397)
#define result ZS_U8(dtc_test_result)
#define GRP ZS_U16(dtc_st_grp_cp)
#define F874 ZS_U16(lv_cat_f874)

void _near Acq_DiagCP_Pressure(void)
{
    IDX = 16;
    do {
        IDX--;
        RING[IDX] = *(volatile unsigned *)adc_cp_prs__addr & 0x3FF;    /* read each step */
    } while (IDX != 0);
}

void _near Delay_Dc397(int p)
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
            GRP &= (keep); \
    } while (0)
#define SENSOR() do { \
        DTC_Update_Debounced(0xD2F2, 0x5588, c_abc_inc_dtp_sens, c_abc_max_dtp_sens); \
        DONE(7, g_d2fc, 0xFF7F); \
    } while (0)
#define SOV() do { \
        DTC_Update_Debounced(0xD362, 0x5638, c_abc_inc_sov_mecha, c_abc_max_sov_mecha); \
        DONE(15, g_d36c, 0x7FFF); \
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
    if (!TST(can_fd58, 12)) {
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
            if (TST(lv_pl, 9) && !TST(lv_act_diagcps, 3) && !(lv_cps_err & 0x4380))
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
        F874 &= 0xFEFF;
    } else if (nr_dtp_con_diag_sample != 0) {
        nr_dtp_con_diag_sample--;
    } else {
        if (maf_cps_dif_diag > c_maf_cps_dif_min_diag && v_dtp > c_v_dtp_min_con_diag
            && vs_dtp_max_diag > c_vs_dtp_diag)
            DiagCP_SetDTC_d300(0, v_dtp_dif_diag < c_v_dtp_plaus_con_diag);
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
    if (!TST(lv_cdn_diag_maf_dif_ch_int, 11) && TST(can_fd58, 12) && tam >= c_tam_min_diagcp)
        window();
    if (TST(lv_cps_err, 8)) {
        F874 &= 0xFDFF;
    } else if (cdn_dtp_noise_state_diag == 1) {
        DiagCP_SetDTC_d300(1, 0);
        cdn_dtp_noise_state_diag = 3;
    } else if (cdn_dtp_noise_state_diag == 2) {
        DiagCP_SetDTC_d300(1, 1);
        cdn_dtp_noise_state_diag = 4;
    }
    ZS_S16(g_cfba) = dtp_sword;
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
    ZS_S32(g_cfc6) = sum;
    dtp_mv = (int)Div_S32_Signed(sum, 4);
}

#define CON() do { \
        DTC_Update_Debounced(0xD300, 0x559E, c_abc_inc_dtp_con, c_abc_max_dtp_con); \
        DONE(8, diag_d30a, 0xFEFF); \
    } while (0)
#define NOISE() do { \
        DTC_Update_Immediate(0xD30E, 0x55B4); \
        DONE(9, diag_d318, 0xFDFF); \
    } while (0)

/* which 0: the plausibility DTC, 1: the noise DTC (debounced here) */
void DiagCP_SetDTC_d300(unsigned which, unsigned fault)
{
    unsigned char f = fault;

    switch ((unsigned char)which) {
    case 0:
        result = f ? 8 : 0;
        CON();
        break;
    case 1:
        if (f == 0) {
            ZS_U8(diag_c39f) = 0;
            result = 0;
            NOISE();
        } else {
            ZS_U8(diag_c39f) = Sat_Add_U8(ZS_U8(diag_c39f), c_abc_inc_dtp_noise);
            if (ZS_U8(diag_c39f) >= c_abc_max_dtp_noise)
                ZS_U8(diag_c39f) = c_abc_max_dtp_noise;
            if (ZS_U8(diag_c39f) == c_abc_max_dtp_noise) {
                result = 8;
                NOISE();
            }
        }
        break;
    default:
        break;
    }
}
