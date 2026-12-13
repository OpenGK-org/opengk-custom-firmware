/*
 * Cooling fan: the vehicle-speed state (vs_state_cfa, with hysteresis),
 * the after-run request through the power latch (lv_cdn_diag_maf_dif_ch_int
 * bits 2-4, pwl_dly_ctr), the fan stage from the coolant temperature maps
 * by A/C state (state_cfa_new, state_cfa_1 with its low-stage hold and
 * temperature hysteresis), the stage change delay (t_cfa_rtd) and the
 * relay outputs (state_out_fault/diag bits 8-10). Replaces cfa.a66. The
 * assembly ended Calc_VS_STATE_CFA in a jump table (JMPI through 051F8H,
 * DW SOF in data_0xa0500.a66) to the five Set_Out_Latch_* arms, whose
 * shared tail popped its R6/R7: nothing else reaches them, so here they
 * are ordinary functions called from a switch (the table still names
 * them, unused). Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "tables.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "bits.h"

void Set_lv_cdn_diag_maf_dif_ch_int(void) __asm__("SET_LV_CDN_DIAG_MAF_DIF_CH_INT");
void Set_Out_Latch_Clr(void) __asm__("SET_OUT_LATCH_CLR");
void Set_Out_Latch_B2(void) __asm__("SET_OUT_LATCH_B2");
void Set_Out_Latch_B1(void) __asm__("SET_OUT_LATCH_B1");
void Set_Out_Latch_B12(void) __asm__("SET_OUT_LATCH_B12");
void Set_Out_Latch_B0(void) __asm__("SET_OUT_LATCH_B0");

#define cdn lv_cdn_diag_maf_dif_ch_int
#define U8(n) ZS_U8(n)
#define MAP(a) Get_Byte_3D_Table_DWord_XByte_YByte(IP3D(a), tco, vs_state_cfa)

void Set_lv_cdn_diag_maf_dif_ch_int(void)
{
    _putbit(0, cdn, 2);
    if (pwl_dly_ctr != 0)
        pwl_dly_ctr--;
}

void Reset_state_cfa_is(void)
{
    state_cfa_is = 0;
    state_cfa = 0;
    U8(t_cfa_rtd) = 0;
    U8(t_cfa_low_hys) = 0;
    _putbit(1, cdn, 2);
    _putbit(0, cdn, 5);
    U8(vs_state_cfa_prev) = 0;
    vs_state_cfa = 0;
    U8(state_cfa_is_prev) = 0;
    _putbit(0, cdn, 0);
}

static void vs_state(void)
{
    U8(vs_state_cfa_prev) = vs_state_cfa;
    if (FLAG(lv_vs_err) || FLAG(lv_mwss_err)) {
        vs_state_cfa = 0;
    } else if (vs > c_vs_3_cfa) {
        vs_state_cfa = 2;
    } else if (vs_state_cfa == 2) {
        if ((unsigned char)Sat_Sub_U8(c_vs_3_cfa, c_vs_hys_2_cfa) > vs)
            vs_state_cfa = 1;
    } else {
        unsigned char th = FLAG(lv_im_accin) ? c_vs_1_cfa : c_vs_2_cfa;

        if (vs_state_cfa == 1) {
            if ((unsigned char)Sat_Sub_U8(th, c_vs_hys_1_cfa) > vs)
                vs_state_cfa = 0;
        } else if (th < vs) {
            vs_state_cfa = 1;
        }
    }
}

/* the fan's after-run through the power latch: bit 2 requested, bit 3
   decided, bit 4 the valve cleaning run; each holds pwl_dly_ctr */
static void after_run(void)
{
    if (!TST(cdn, 11)) {
        if (t_ast > c_t_off_cfa_st) {
            if (ZS_U16(tmr_cfa_after_run) != 0) {
                ZS_U16(tmr_cfa_after_run) = 0;
                if (pwl_dly_ctr != 0)
                    pwl_dly_ctr--;
            }
            _putbit(1, cdn, 2);
            _putbit(0, cdn, 3);
        } else if (ZS_U16(tmr_cfa_after_run) == 0) {
            _putbit(0, cdn, 2);
        }
        return;
    }
    if (TST(cdn, 2) && ZS_U16(tmr_cfa_after_run) == 0) {
        if (!TST(cdn, 3)) {
            _putbit(1, cdn, 3);
            if (tco < c_tco_on_cfa_es) {
                _putbit(0, cdn, 2);
            } else {
                unsigned char t = Get_Byte_3D_Table_DWord_XByte_YByte(IP3D(ip3d_on_cfa_es__near), tco, tia);

                if (t != 0) {
                    ZS_U16(tmr_cfa_after_run) = t;
                    pwl_dly_ctr++;
                } else {
                    _putbit(0, cdn, 2);
                }
            }
        } else {
            _putbit(0, cdn, 2);
            if (pwl_dly_ctr != 0)
                pwl_dly_ctr--;
        }
    }
    if (!TST(cdn, 4) && FLAG(lv_act_cle_slv_ivvt)) {
        pwl_dly_ctr++;
        _putbit(1, cdn, 4);
    }
    if (TST(cdn, 4) && !FLAG(lv_act_cle_slv_ivvt)) {
        if (pwl_dly_ctr != 0)
            pwl_dly_ctr--;
        _putbit(0, cdn, 4);
    }
}

/* the requested stage from the coolant maps by A/C state */
static unsigned char new_stage(void)
{
    if (conf_acp == 0)
        return FLAG(lv_im_acin) ? MAP(0x51BC) : MAP(0x51B0);
    if (!FLAG(lv_im_acin))
        return MAP(0x51B0);
    switch (state_acp) {
    case 3: return MAP(0x51EC);
    case 2: return MAP(0x51E0);
    case 1: return MAP(0x51D4);
    default: return MAP(0x51C8);
    }
}

static unsigned char stage(void)
{
    state_cfa_new = new_stage();
    if (TST(cdn, 0) == FLAG(lv_im_acin) && U8(vs_state_cfa_prev) == vs_state_cfa &&
        state_cfa_new <= state_cfa_1) {
        _putbit(0, cdn, 5);
        U8(t_cfa_low_hys) = 0;
    } else if (state_cfa_1 == 0 && state_cfa_new == 3 && !TST(cdn, 5)) {
        /* from off straight to the top stage: through stage 1 first */
        _putbit(1, cdn, 5);
        U8(t_cfa_low_hys) = 0;
    } else {
        tco_hys_cfa = 0;
        if (TST(cdn, 5) && state_cfa_new == 3) {
            if (U8(t_cfa_low_hys) >= c_t_dur_low_hys) {
                _putbit(0, cdn, 5);
                state_cfa_1 = 3;
            } else {
                U8(t_cfa_low_hys)++;
                state_cfa_1 = 1;
            }
        } else {
            state_cfa_1 = state_cfa_new;
            _putbit(0, cdn, 5);
            U8(t_cfa_low_hys) = 0;
        }
    }
    /* a lower stage only once the coolant has fallen by c_tco_hys_cfa */
    if (state_cfa_new < state_cfa_1 && tco_hys_cfa == 0)
        tco_hys_cfa = Sat_Sub_U8(tco, c_tco_hys_cfa);
    if (tco < tco_hys_cfa) {
        state_cfa_1 = state_cfa_new;
        tco_hys_cfa = 0;
        _putbit(0, cdn, 5);
        U8(t_cfa_low_hys) = 0;
    }
    if (FLAG(lv_im_prs_acc) && FLAG(lv_im_acin))
        return tco < c_tco_max_rly_fan_m ? 4 : 3;
    return state_cfa_1;
}

void Calc_VS_STATE_CFA(void)
{
    vs_state();
    after_run();
    U8(state_cfa_is_prev) = state_cfa_is;
    if (!TST(cdn, 2))
        state_cfa_is = 0;
    else if (FLAG(lv_tco_err) || FLAG(lv_tco_stuck_err) || FLAG(lv_tco_stuck_rng_err) || FLAG(lv_tco_grd_err) ||
             FLAG(lv_tco_plaus_err) || FLAG(lv_acp_err))
        state_cfa_is = 3;
    else
        state_cfa_is = stage();
    _putbit(FLAG(lv_im_acin), cdn, 0);

    /* a stage change waits t_cfa_rtd calls */
    if (state_cfa_is == U8(state_cfa_is_prev)) {
        if (U8(t_cfa_rtd) == 0)
            state_cfa = state_cfa_is;
        else
            U8(t_cfa_rtd)--;
    } else if (state_cfa_is > U8(state_cfa_is_prev)) {
        if (FLAG(lv_im_prs_acc) && FLAG(lv_im_acin))
            U8(t_cfa_rtd) = TST(cdn, 1) ? CAL_U8(c_t_rtd_inc_2_1_cfa) : CAL_U8(t_rtd_cfa_inc_a);
        else
            U8(t_cfa_rtd) = TST(cdn, 1) ? CAL_U8(c_t_rtd_inc_2_0_cfa) : CAL_U8(t_rtd_cfa_inc_m);
    } else {
        U8(t_cfa_rtd) = TST(cdn, 1) ? CAL_U8(c_t_rtd_dec_2_cfa) : CAL_U8(t_rtd_cfa_dec);
    }

    switch (state_cfa) {
    case 0: Set_Out_Latch_Clr(); break;
    case 1: Set_Out_Latch_B2(); break;
    case 2: Set_Out_Latch_B1(); break;
    case 3: Set_Out_Latch_B12(); break;
    case 4: Set_Out_Latch_B0(); break;
    }
}

/* the relay outputs: bit 10 (request bit 1), 8 (5), 9 (3) */
static void relays(int b10, int b8, int b9)
{
    PUTFLAG(b10, lv_im_rly_fan_l);
    if (!TST(state_out_req, 1))
        _putbit(b10, state_out_diag, 10);
    PUTFLAG(b8, lv_im_rly_fan_m);
    if (!TST(state_out_req, 5))
        _putbit(b8, state_out_diag, 8);
    PUTFLAG(b9, lv_im_rly_fan_h);
    if (!TST(state_out_req, 3))
        _putbit(b9, state_out_diag, 9);
}

void Set_Out_Latch_Clr(void) { relays(0, 0, 0); }
void Set_Out_Latch_B2(void) { relays(1, 0, 0); }
void Set_Out_Latch_B1(void) { relays(0, 0, 1); }
void Set_Out_Latch_B12(void) { relays(1, 0, 1); }
void Set_Out_Latch_B0(void) { relays(0, 1, 0); }

/* the torque loss of the cooling fan (tq_loss_ecf), ramped (moved here from
   maf/maf_dif.c) */
void Calc_TQ_Loss_ECF(void)
{
    unsigned m;
    int t;

    if (n_32 <= c_n_min_tq_loss_ecf) {
        tq_loss_ecf = 0;
        return;
    }
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_state_cfa), state_cfa);
    m = MulDiv_U16_Round_Sat((unsigned char)Read_Byte_Far(CAL_AT(id_pow_loss_ecf)), 0x17DF, n_eng);
    if (m > 0x7FFF)
        m = 0x7FFF;
    t = -(int)m;
    /* towards it by at most c_lgrd_tq_loss_ecf a call */
    if (t < tq_loss_ecf) {
        if ((int)((unsigned)tq_loss_ecf - (unsigned)t) > c_lgrd_tq_loss_ecf)
            tq_loss_ecf -= c_lgrd_tq_loss_ecf;
        else
            tq_loss_ecf = t;
    } else if ((int)((unsigned)t - (unsigned)tq_loss_ecf) > c_lgrd_tq_loss_ecf) {
        tq_loss_ecf += c_lgrd_tq_loss_ecf;
    } else {
        tq_loss_ecf = t;
    }
}
