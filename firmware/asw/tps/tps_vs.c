/*
 * The throttle sensor's range, gradient and noise diagnosis, and the
 * vehicle speed: its source's configuration (conf_vs 0: one input, 1/2:
 * the input learnt, 3: learning) and scale, the speed from the capture
 * ring of the measuring structure (0CDE0H or 0CDECH: +0 state, +1 speed,
 * +2 timeout, +6/+8 the write and read index bytes, +0AH the ring of
 * 32-bit periods), its plausibility DTCs and the crank/speed ratio.
 * The divisions normalise a 32-bit divisor by PRIOR (__builtin_clz) as
 * the assembly does. Replaces tps_vs.a66; Acq_VehicleSpeed is near
 * (CALLA, RET). Callers read no registers afterwards beyond R6-R9, and
 * RL4 after Acq_VehicleSpeed (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"
#include "asw/dtc/dtc.h"
#include "asw/sys/sys.h"
#include "asw/tps/tps.h"
#include "bits.h"

void Set_t_vs_min_diag(void) __asm__("SET_T_VS_MIN_DIAG");
unsigned _near Acq_VehicleSpeed(unsigned char *p) __asm__("ACQ_VEHICLESPEED");

#define W(a) (*(unsigned *)(a))
#define result ZS_U8(dtc_test_result)
#define DET lv_err_tps_det
#define GRP ZS_U16(dtc_ncpl_0_)
#define NOISE_T2 ZS_U16(t_tps_noise_2)       /* from c_t_tps_noise_2 */
#define NOISE_T4 ZS_U16(t_tps_noise_3)       /* from c_t_tps_noise_3 */
#define TMP_LO ZS_U16(tmp32_lo)
#define TMP_HI ZS_U16(tmp32_hi)
#define NUM_LO ZS_U16(vs_div_num_lo)
#define NUM_HI ZS_U16(vs_div_num_hi)
#define MEAS1 0xCDE0U
#define MEAS2 0xCDECU
#define CONF10 FLAG(lv_conf_tcu_can)

void Acq_TPS_Mes_Mon(void)
{
    unsigned raw = ZS_U16(adc_tps) & 0x3FF;

    tps_mes = raw >> 2;
    if (tps_mes < c_tps_mes_min_diag) {
        result = 2;
    } else if (tps_mes > c_tps_mes_max_diag) {
        result = 1;
    } else if (Abs_Diff_U16(raw, tps_mes_10_diag) <= c_tps_hys) {
        _putbit(0, DET, 11);
    } else if ((unsigned char)Abs_Dif_Wrap(tps_mes, tps_mes_diag) < c_tps_grd_max
               || TST(DET, 11)) {
        _putbit(0, DET, 11);
        tps_mes_10_diag = raw;
        tps_mes_diag = tps_mes;
    } else {
        _putbit(1, DET, 11);
    }
    if (FLAG(lv_cdn_vb_min_diag)) {
        DTC_Update_Debounced(dtc_rec_p0123__addr, DTC_DESC(DTC_ID_0x00_P0122_P0123_TPS_CIRCUIT), c_abc_inc_tps_mes, c_abc_max_tps_mes);
        PUTFLAG(TST(dtc_status_work, 6), lv_tps_err);
        if (ZS_U8(dtc_table) & 0x20)
            GRP &= 0xFFFE;
    } else {
        result = 0;
    }
    _putbit(ZS_U8(dtc_abc_tps_mes) != 0, DET, 4);
    tps_mes_dif = Sat_Sub_S16_v2(tps_mes, ZS_U8(tps_mes_prev));
    _putbit(n_32 < c_n_max_tps_noise && !(lv_cam_err & 0x000F), DET, 14);
    /* noise: a jump up and back down within c_t_tps_noise_1 */
    if (TST(DET, 14) && (int)c_tps_mes_pos_dif < tps_mes_dif) {
        _putbit(1, DET, 12);
        if (t_tps_noise_1 < 0xFF)
            t_tps_noise_1++;
    } else if (TST(DET, 14) && TST(DET, 12)) {
        if (-(int)c_tps_mes_neg_dif > tps_mes_dif) {
            if (t_tps_noise_1 < c_t_tps_noise_1) {
                NOISE_T2 = c_t_tps_noise_2 * 10U;
                _putbit(0, DET, 12);
                t_tps_noise_1 = 0;
                if (ctr_tps_noise < c_ctr_max_tps_noise)
                    ctr_tps_noise++;
            } else {
                _putbit(0, DET, 12);
                t_tps_noise_1 = 0;
            }
        } else if (t_tps_noise_1 < 0xFF) {
            t_tps_noise_1++;
        }
    } else {
        _putbit(0, DET, 12);
        t_tps_noise_1 = 0;
    }
    if (NOISE_T2 > 0) {
        _putbit(1, DET, 13);
        NOISE_T2--;
    } else {
        _putbit(0, DET, 13);
    }
    if (TST(DET, 13) && ctr_tps_noise >= c_ctr_max_tps_noise && TST(DET, 12))
        NOISE_T4 = c_t_tps_noise_3 * 10U;
    else if (!TST(DET, 13) && ctr_tps_noise > 0)
        ctr_tps_noise = 0;
    if (NOISE_T4 > 0) {
        _putbit(1, DET, 10);
        NOISE_T4--;
    } else {
        _putbit(0, DET, 10);
    }
    ZS_U8(tps_mes_prev) = tps_mes;
    _putbit(TST(DET, 4) || FLAG(lv_err_tps_plaus_det) || FLAG(lv_sym_err_maf_tps_ratio) || TST(DET, 10), DET, 5);
    Get_IP_Word_Y_Axis(CAL_AT(ldp_n_ip_maf_max_isa), n_eng);
    maf_tps_diag = Sat_Sub_U16(maf_kgh, Mul_U16_Hi(Get_IP_Word_2D_Table(CAL_AT(ip_maf_max_isa__n)), opg_av_isa));
    if (FLAG(lv_err_maf_det)) {
        tps_sub_diag = c_tps_sub_diag;
    } else {
        Get_IP_Byte_Y_Axis(CAL_AT(ldp_n_32__tps_sub_diag), n_32);
        Get_IP_Word_X_Axis(CAL_AT(ldp_maf_tps_diag__tps_sub_diag), maf_tps_diag);
        tps_sub_diag = Get_IP_Byte_3D_Table(CAL_AT(ip_tps_sub_diag));
    }
}

/* the dividend normalised with the divisor (hi:lo, hi > 0): the divisor
   into TMP_LO, the dividend (n_hi:n_lo) shifted left as the assembly does
   (its high word only n_hi's shifted-out bits) */
static void normalise(unsigned hi, unsigned lo, unsigned n_hi, unsigned n_lo)
{
    unsigned s = __builtin_clz(hi);              /* PRIOR */
    unsigned r = 16 - s;

    TMP_LO = hi << s | lo >> (r & 15);          /* SHR by 16 shifts by 0 */
    NUM_HI = n_hi >> (r & 15);
    NUM_LO = n_hi << s | (unsigned)((((unsigned long)n_hi << 16) | n_lo) >> r);
}

void Calc_VS(void)
{
    unsigned char vmin;
    unsigned long prod;

    ZS_U16(p_vs_meas) = MEAS1;
    ZS_U8(vs_cap_ctr0) = 0;
    ZS_U8(vs_cap_ctr1) = 0;
    ZS_U8(vs1_speed) = 0;
    ZS_U8(vs2_speed) = 0;
    ZS_U8(vs1_state) = 0;
    ZS_U8(vs2_state) = 0;
    ZS_U16(p_vs1_wr) = 0xF5EC;
    ZS_U16(p_vs1_rd) = 0xF5ED;
    ZS_U16(p_vs1_ring) = 0xFB08;
    ZS_U16(p_vs1_pulses) = 0xFB06;
    ZS_U16(p_vs2_wr) = 0xF5F0;
    ZS_U16(p_vs2_rd) = 0xF5F1;
    ZS_U16(p_vs2_ring) = 0xFB4E;
    ZS_U16(p_vs2_pulses) = 0xFB4C;
    Reset_CC30IC();
    Reset_CC13IC();
    if (c_conf_vs == 0) {
        conf_vs = 0;
        vmin = c_vs_min_0;
        ZS_U8(vs_max) = c_vs_max_0;
        ZS_U16(vs_fac) = c_vs_fac_0;
        ZS_U16(vs_fac_div) = c_vs_fac_0;
        Reset_ODP7(1);
    } else {
        vmin = c_vs_min_1_2;
        ZS_U8(vs_max) = c_vs_max_1_2;
        ZS_U16(vs_fac) = c_vs_fac_1_2;
        ZS_U16(vs_fac_div) = c_vs_fac_1_2 >> 2;
        if (conf_vs != 1 && conf_vs != 2) {
            conf_vs = 3;
            ZS_U16(t_vs_min_learn) = c_t_vs_min_learn;
            Reset_ODP7(4);
            Reset_ODP2(4);
        } else if (conf_vs == 2) {
            ZS_U16(p_vs_meas) = MEAS2;
            Reset_ODP2(4);
        } else {
            Reset_ODP7(4);
        }
    }
    prod = (unsigned long)vmin * ZS_U16(vs_fac_div);
    TMP_LO = (unsigned)prod;
    TMP_HI = (unsigned)(prod >> 16);
    if (TMP_HI > 0) {
        normalise(TMP_HI, TMP_LO, 0x0005, 0x7E40);
    } else {
        NUM_LO = 0x7E40;
        NUM_HI = 0x0005;
    }
    ZS_U16(vs_scale) = Div_U32_U16_Round((unsigned long)NUM_HI << 16 | NUM_LO, TMP_LO) - 1;
}

/* a learning input's capture: moving with the speed, close to the last */
static int learns(unsigned char v, unsigned char last)
{
    return v > c_vs_min_learn
           && (unsigned char)Abs_Dif_Wrap(v, last) < c_vs_dif_max_learn;
}

#define T_LEARN ZS_U16(t_vs_min_learn)
#define DIAG_T t_vs_min_diag
#define T_LIM (CONF10 ? c_t_vs_min_diag_at : c_t_vs_min_diag)

/* the plausibility DTCs (speed sensor range and signal) */
static void plaus(int fault)
{
    result = fault ? 8 : 0;
    DTC_Update_Debounced_OBD(dtc_rec_vs_plaus__addr, DTC_DESC(DTC_ID_0x07_VS_PLAUS), 1, 1);
    PUTFLAG(TST(dtc_status_work, 6), lv_vs_err);
    if (ZS_U8(dtc_done_vs_plaus) & 0x20)
        GRP &= 0xFF7F;
    if (!fault && (FLAG(lv_mwss_err) || (GRP & 0x100)))
        return;
    result = fault ? 8 : 0;
    DTC_Update_Immediate(dtc_rec_vs__addr, DTC_DESC(DTC_ID_0x09_P0501_VS));
    _putbit(TST(dtc_status_work, 6), lv_cam_err, 9);
    if (ZS_U8(dtc_done_vs) & 0x20)
        GRP &= 0xFDFF;
}

void Calc_VS_ConfLearn(void)
{
    unsigned char old = vs;

    if (conf_vs > 2) {
        unsigned char c0 = ZS_U8(vs_cap_ctr0), c1 = ZS_U8(vs_cap_ctr1), v1;

        ZS_U8(vs_cap_ctr0) = Acq_VehicleSpeed((unsigned char *)MEAS2);
        v1 = Acq_VehicleSpeed((unsigned char *)MEAS1);
        ZS_U8(vs_cap_ctr1) = v1;
        if (!FLAG(lv_cdn_vb_min_diag)) {
            T_LEARN = c_t_vs_min_learn;
        } else if (learns(v1, c1)) {
            if (T_LEARN == 0) {
                conf_vs = 1;
                Reset_CC13IC();
            } else {
                T_LEARN--;
            }
        } else if (learns(ZS_U8(vs_cap_ctr0), c0)) {
            if (T_LEARN == 0) {
                conf_vs = 2;
                ZS_U16(p_vs_meas) = MEAS2;
                Reset_CC30IC();
            } else {
                T_LEARN--;
            }
        } else {
            T_LEARN = c_t_vs_min_learn;
        }
        vs = ZS_U8(vs_cap_ctr1) > 0 ? ZS_U8(vs_cap_ctr1) : ZS_U8(vs_cap_ctr0);
    } else {
        vs = Acq_VehicleSpeed((unsigned char *)ZS_U16(p_vs_meas));
    }
    ZS_U16(vs_rbm) = Mul_U16_Sat16(vs, 100);
    _putbit(vs >= c_vs_min_run, DET, 15);
    if (FLAG(lv_igk)) {
        if (vs == 0) {
            if (old != 0)
                DIAG_T = 0;
            if (FLAG(lv_cdn_vb_obd1) && !FLAG(lv_ct) && !TST(lv_iga_tra_knk, 13) && tco > c_tco_vs_min_diag
                && Sat_Sub_U16(n_max_thd, c_n_vs_max_hys_diag) > n_eng
                && ((CONF10 && ZS_U8(maf_word_byte_1_) >= c_maf_vs_min_diag_at && n_32 >= c_n_vs_min_diag_at)
                    || (!CONF10 && ZS_U8(maf_word_byte_1_) >= c_maf_vs_min_diag && n_32 >= c_n_vs_min_diag))) {
                PUTFLAG(1, lv_cdn_diag_vs_plaus);
                if (DIAG_T >= T_LIM)
                    plaus(1);
                else
                    DIAG_T++;
            } else {
                PUTFLAG(0, lv_cdn_diag_vs_plaus);
            }
        } else {
            PUTFLAG(0, lv_cdn_diag_vs_plaus);
            if (old == 0)
                DIAG_T = 0;
            if (!FLAG(lv_cdn_vb_obd1))
                DIAG_T = 0;
            else if (DIAG_T >= T_LIM)
                plaus(0);
            else
                DIAG_T++;
        }
    }
    if (FLAG(lv_cdn_diag_vs_plaus))
        PUTFLAG(1, lv_vs_diag_act_once);
    if (!CONF10 && !(lv_cam_err & 0x01A0) && vs != 0)
        crk_vs_n_ratio_osc = MulDiv_U16_Round_Sat((unsigned)vs << 8, 0x13EC, n_eng) >> 8;
    else
        crk_vs_n_ratio_osc = 0;
}

void Set_t_vs_min_diag(void)
{
    t_vs_min_diag = 0;
}

void NVM_Save_s641(void)
{
    nvm_write(0x641, 0xF99F, 1);
}

#define RING(p) (*(unsigned long **)((p) + 0x0A))
#define WR(p) (*(unsigned char **)((p) + 6))      /* the capture's write index */
#define RD(p) (*(unsigned char **)((p) + 8))

unsigned _near Acq_VehicleSpeed(unsigned char *p)
{
    unsigned v = p[1];

    if (*RD(p) == *WR(p)) {                     /* no new period */
        if (p[0] != 0 && --W(p + 2) == 0) {
            p[0] = 0;
            vs_word = 0;
            v = 0;
        }
    } else {
        W(p + 2) = ZS_U16(vs_scale);
        if (p[0] == 0) {
            p[0] = 1;
            *RD(p) = *WR(p);
        } else {
            unsigned k;
            unsigned long q, t;

            *RD(p) = (*WR(p) - 1) & 0x0F;
            if (p[0] == 1) {                    /* the first: fill the ring */
                p[0] = 2;
                for (k = 1; k < 4; k++)
                    RING(p)[(*RD(p) - k) & 0x0F] = RING(p)[*RD(p)];
            }
            q = 0;
            TMP_LO = 0;
            TMP_HI = 0;
            for (k = 0; k < 4; k++)
                q += RING(p)[(*RD(p) - k) & 0x0F];
            ZS_U32(tmp32_lo) = q;
            q = Div_U32_U16_Round32(q, 4);
            TMP_LO = (unsigned)q;
            TMP_HI = (unsigned)(q >> 16);
            if (TMP_HI > 0) {
                normalise(TMP_HI, TMP_LO, 0x283B, 0xAEC0);
            } else {
                NUM_LO = 0xAEC0;
                NUM_HI = 0x283B;
            }
            t = Div_U32_U16_Round32((unsigned long)NUM_HI << 16 | NUM_LO, TMP_LO);
            v = Clamp_U16(Div_U32_U16_Round(t, ZS_U16(vs_fac_div)), 0, 0x1FF);
            vs_word = v << 7;
            v = Clamp_U16(v, 0, 0xFF);
            *RD(p) = (*RD(p) + 1) & 0x0F;
        }
    }
    p[1] = v;
    return v;
}
