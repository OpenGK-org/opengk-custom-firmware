/*
 * The front O2 sensor (bank 1, the structure at p_lam_bank1, 0C74CH):
 * its voltage from the ADC, its amplitude (the last six steps x 40H at
 * +84H.., their sum +90H and mean +7CH, the largest +80H), its upper and
 * lower envelopes (+76H, +78H, filtered faster outwards) and their
 * hysteresis (+7AH) giving the rich/lean thresholds (+72H, +74H), the
 * sensor's readiness (state_lam_ctl2 bits 8/11, the carrier word), the
 * lean/rich switching and its lock time (bits 7, 9, 10; the times at +6DH,
 * +6EH, the cycle count +70H), the structure's reset and the purge
 * valve's close delays. Replaces lam_ls.a66. Callers read no registers
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Init_LS_Up_Struct(void) __asm__("INIT_LS_UP_STRUCT");
void Reset_Dfd6a_070(void) __asm__("RESET_DFD6A_070");
void CanPurge_Set_Close_4(void) __asm__("CANPURGE_SET_CLOSE_4");
void Acq_LS_Up_Voltage(void) __asm__("ACQ_LS_UP_VOLTAGE");
void Calc_LS_Up_Amplitude(void) __asm__("CALC_LS_UP_AMPLITUDE");
void Calc_LS_Up_Carrier(void) __asm__("CALC_LS_UP_CARRIER");
void Log_Event_d03c8(void) __asm__("LOG_EVENT_D03C8");
void Calc_LS_Up_Switching(void) __asm__("CALC_LS_UP_SWITCHING");

unsigned Abs_S16_Simple(int a) __asm__("ABS_S16_SIMPLE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define W(k) (*(unsigned *)(bank + (k)))
#define SW(k) (*(int *)(bank + (k)))
#define B(k) (*(unsigned char *)(bank + (k)))
#define ctl2 state_lam_ctl2
#define CARRIER lam_bank_1_ls_up_ls_up_carrier
#define ADC_VLS (ZS_U16(adc_fa78) & 0x3FF)
#define STEPS ((int *)(bank + 0x84))                    /* the last six steps */

void Init_LS_Up_Struct(void)
{
    unsigned i;

    CARRIER = 0;
    lam_bank_1_ls_up_ctr_vls_afl_cyc = 0;
    lam_bank_1_ls_up_t_vls_cyc_afr = 0;
    ZS_U8(lam_bank_1_ls_up_t_vls_cyc_afl_hld) = 0;
    ZS_U8(lam_bank_1_ls_up_t_vls_cyc_afl) = 0;
    lam_bank_1_ls_up_t_afl_lock = 0xFF;
    lam_bank_1_ls_up_vls_mmv_max = c_vls_ini_max << 6;
    ZS_U16(lam_bank_1_ls_up_vls_mmv_min) = c_vls_ini_min << 6;
    lam_bank_1_ls_up_vls_bol = c_vls_ini_max;
    ZS_U16(lam_bank_1_ls_up_vls_tol) = c_vls_ini_min;
    lam_bank_1_ls_up_vls_up_mmv_hys = c_vls_up_mmv_hys_min;
    ZS_U8(g_c7de) = 0;
    ZS_U16(g_c7dc) = 0;
    lam_bank_1_ls_up_drv1_vls_up_abs_max = 0;
    ZS_U16(lam_bank_1_ls_up_drv1_vls_up_mmv_min) = 0;
    ZS_U16(lam_bank_1_ls_up_drv1_vls_up_mmv) = 0;
    for (i = 0; i <= 5; i++)
        ((unsigned *)0xC7D0)[i] = 0;
}

void Reset_Dfd6a_070(void)
{
    _putbit(0, ctl2, 8);
    _putbit(0, ctl2, 11);
    CARRIER = 0;
    ZS_U16(lv_cp_f958) = 0;
    _putbit(0, lv_cp_set_close, 11);
    ZS_U16(lv_cp_f95a) = 0;
    ZS_U16(lv_cp_f95c) = 0;
    _putbit(0, lv_cp_set_close, 12);
}

void CanPurge_Set_Close_4(void)
{
    if (conf_lam == 0)
        return;
    ZS_U16(lv_cp_f958) = c_t_dly_ls_ready;
    _putbit(0, lv_cp_set_close, 11);
    ZS_U16(lv_cp_f98c) = 1;
    _putbit(0, lv_cp_set_close, 13);
    ZS_U16(lv_cp_f95c) = Get_IP_Word_2D_Table_DWord_YByte(IP2D(0x4FEE), tco_st);
    _putbit(0, lv_cp_set_close, 12);
}

void Acq_LS_Up_Voltage(void)
{
    if (!TST(lv_err_com_resp_imob, 5))
        lam_bank_1_ls_up_vls_up = ADC_VLS;
}

void Calc_LS_Up_Amplitude(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);
    unsigned i, a, crlc, d;
    int step;

    if (!TST(lv_err_com_resp_imob, 5))
        W(0x6A) = ADC_VLS;
    B(0x6C) = W(0x6A) >> 2;
    if (TST(lv_cdn_diag_maf_dif_ch_int, 11) || !TST(lv_pl, 9)) {
        W(0x7E) = 0;
        return;
    }

    /* the amplitude: the last six steps, their sum, mean and largest */
    step = (int)(Sat_Sub_S16_v2(W(0x6A), W(0x82)) << 6);
    W(0x82) = W(0x6A);
    if (B(0x92) > 5) {
        _putbit(1, ctl2, 15);
        B(0x92) = 0;
    }
    if (TST(ctl2, 15))
        W(0x90) -= STEPS[B(0x92)];
    STEPS[B(0x92)] = step;
    W(0x90) += step;
    if (TST(ctl2, 15))
        SW(0x7C) = SW(0x90) / 6;
    B(0x92)++;
    W(0x80) = 0;
    for (i = 0; i <= 5; i++) {
        a = Abs_S16_Simple(STEPS[i]);
        if (a > W(0x80))
            W(0x80) = a;
    }

    if (TST(lv_pl, 2)) {
        W(0x7E) = 0;
    } else {
        /* the envelopes, each filtered fast towards the signal */
        crlc = W(0x6A) < W(0x72) ? c_vls_crlc : c_vls_crlc_off;
        W(0x78) = Interp_U16(W(0x78), W(0x6A) << 6, crlc);
        if (W(0x6A) > W(0x74)) {
            W(0x7E) = 0;
            crlc = c_vls_crlc;
        } else {
            if (SW(0x7C) < SW(0x7E))
                SW(0x7E) = SW(0x7C);
            crlc = c_vls_crlc_off;
        }
        W(0x76) = Interp_U16(W(0x76), W(0x6A) << 6, crlc);
        W(0x7A) = Read_MulDiv_MD(Abs_Diff_U16(W(0x76), W(0x78)), c_fac_vls_up_mmv_hys);
        W(0x7A) = Clamp_U16(W(0x7A), c_vls_up_mmv_hys_min, 0x3333);
        d = Sat_Sub_U16(W(0x76), W(0x78));
        if (d <= W(0x7A) << 1) {
            /* too close together: both thresholds on the middle, the
               envelopes the hysteresis either side of it */
            _putbit(1, ctl2, 12);
            W(0x72) = W(0x74) = (Sat_Add_U16_FFFF(W(0x76), W(0x78)) >> 1) >> 6;
            W(0x76) = Sat_Add_U16_FFFF(W(0x74) << 6, W(0x7A));
            W(0x78) = Sat_Sub_U16(W(0x72) << 6, W(0x7A));
        } else {
            _putbit(0, ctl2, 12);
            W(0x74) = Sat_Sub_U16(W(0x76), W(0x7A)) >> 6;
            W(0x72) = Sat_Add_U16_FFFF(W(0x78), W(0x7A)) >> 6;
        }
    }
    _putbit(TST(state_lam_ctl, 0) && W(0x78) < W(0x76) && W(0x70) >= c_ctr_vls_up_afl_cyc_min, ctl2, 13);
}

void Calc_LS_Up_Carrier(void)
{
    unsigned bank = 0xC74C;

    if ((CARRIER & 0x0800) || (ZS_U8(dtc_st_lsh_up) & 0x10) || (ZS_U8(dtc_done_vls_up_stk) & 0x10)) {
        /* the heater on: ready once warm, or the signal off its middle */
        _putbit(1, ctl2, 11);
        CARRIER |= 0x0800;
        if (teg_dyn <= c_temp_min_ls_up) {
            _putbit(0, ctl2, 8);
            CARRIER &= 0xFEFF;
        } else if (W(0x6A) >= c_vls_afr_min_diag || W(0x6A) < c_vls_afl_max_diag) {
            _putbit(1, ctl2, 8);
            CARRIER |= 0x0100;
        }
    } else if (!(CARRIER & 0x0100) &&
               (W(0x6A) < c_vls_afl_ready || W(0x6A) > c_vls_afr_ready || W(0xC6) < c_r_min_ls_ready)) {
        _putbit(1, ctl2, 8);
        CARRIER |= 0x0100;
    }
    if (CARRIER & 0x0100)
        ZS_U16(lv_cp_f95c) = 0;
}

void Log_Event_d03c8(void)
{
    ((unsigned char *)0xF66E)[ZS_U8(tq_lo_wr)] = 0x14;
    ZS_U8(tq_lo_wr) = (ZS_U8(tq_lo_wr) + 1) & 0x1F;
    if (ZS_U8(tq_lo_wr) == ZS_U8(tq_lo_rd)) {      /* full: the oldest one goes */
        _putbit(1, sched_flags, 3);
        ZS_U8(tq_lo_rd) = (ZS_U8(tq_lo_rd) + 1) & 0x1F;
    }
    ZS_U16(lv_cp_f95a) = 1;
}

void Calc_LS_Up_Switching(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);

    if (!TST(state_lam_ctl, 0) && !TST(ctl2, 8))
        return;
    if (TST(ctl2, 10)) {                        /* switched: the new phase's time from 0 */
        _putbit(0, ctl2, 10);
        if (TST(ctl2, 9))
            B(0x6E) = 0;
        else
            B(0x6D) = 0;
    }
    if (TST(state_lam_ctl, 0)) {
        if (TST(ctl2, 9)) {
            if (B(0x6E) < 0xFF)
                B(0x6E)++;
        } else if (B(0x6D) < 0xFF) {
            B(0x6D)++;
        }
    } else {
        W(0x70) = 0;
    }
    if (TST(ctl2, 7)) {                         /* locked after a switch */
        unsigned char t;

        Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32__ti_lam), n_32);
        Get_IP_Byte_X_Axis(CAL_AT(ldpm_maf__ti_lam), ZS_U8(lv_iga_cc2b));
        t = Get_IP_Byte_3D_Table(CAL_AT(ip_t_afl_lock__n_32__maf));
        if (B(0x93) >= t)
            _putbit(0, ctl2, 7);
        else
            B(0x93)++;
    }
    if (TST(ctl2, 7))
        return;
    if (TST(ctl2, 9)) {                         /* rich, until above c_vls_afr */
        if (W(0x6A) > c_vls_afr) {
            _putbit(0, ctl2, 9);
            _putbit(1, ctl2, 10);
            if (W(0x70) < 0xFFFF)
                W(0x70)++;
            B(0x6F) = B(0x6E);
        }
    } else if (W(0x6A) < c_vls_afl) {
        _putbit(1, ctl2, 9);
        _putbit(1, ctl2, 10);
    }
    if (TST(ctl2, 10)) {
        _putbit(1, ctl2, 7);
        B(0x93) = 0;
    }
}
