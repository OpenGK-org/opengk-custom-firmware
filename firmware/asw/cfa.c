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
#include "cal.h"
#include "rt.h"

void Set_lv_cdn_diag_maf_dif_ch_int(void) __asm__("SET_LV_CDN_DIAG_MAF_DIF_CH_INT");
void Reset_state_cfa_is_92a(void) __asm__("RESET_STATE_CFA_IS_92A");
void Calc_VS_STATE_CFA(void) __asm__("CALC_VS_STATE_CFA");
void Set_Out_Latch_Clr(void) __asm__("SET_OUT_LATCH_CLR");
void Set_Out_Latch_B2(void) __asm__("SET_OUT_LATCH_B2");
void Set_Out_Latch_B1(void) __asm__("SET_OUT_LATCH_B1");
void Set_Out_Latch_B12(void) __asm__("SET_OUT_LATCH_B12");
void Set_Out_Latch_B0(void) __asm__("SET_OUT_LATCH_B0");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define cdn lv_cdn_diag_maf_dif_ch_int
#define U8(n) ZS_U8(n)
#define MAP(a) Get_Byte_3D_Table_DWord_XByte_YByte(IP3D(a), tco, vs_state_cfa)

void Set_lv_cdn_diag_maf_dif_ch_int(void)
{
    _putbit(0, cdn, 2);
    if (pwl_dly_ctr != 0)
        pwl_dly_ctr--;
}

void Reset_state_cfa_is_92a(void)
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
    if (TST(lv_cam_err, 7) || TST(lv_cam_err, 8)) {
        vs_state_cfa = 0;
    } else if (vs > c_vs_3_cfa) {
        vs_state_cfa = 2;
    } else if (vs_state_cfa == 2) {
        if ((unsigned char)sub_r12_13_ret_r4(c_vs_3_cfa, c_vs_hys_2_cfa) > vs)
            vs_state_cfa = 1;
    } else {
        unsigned char th = TST(imob_fda0, 15) ? c_vs_1_cfa : c_vs_2_cfa;

        if (vs_state_cfa == 1) {
            if ((unsigned char)sub_r12_13_ret_r4(th, c_vs_hys_1_cfa) > vs)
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
            if (ZS_U16(cfa_pwl_flag) != 0) {
                ZS_U16(cfa_pwl_flag) = 0;
                if (pwl_dly_ctr != 0)
                    pwl_dly_ctr--;
            }
            _putbit(1, cdn, 2);
            _putbit(0, cdn, 3);
        } else if (ZS_U16(cfa_pwl_flag) == 0) {
            _putbit(0, cdn, 2);
        }
        return;
    }
    if (TST(cdn, 2) && ZS_U16(cfa_pwl_flag) == 0) {
        if (!TST(cdn, 3)) {
            _putbit(1, cdn, 3);
            if (tco < c_tco_on_cfa_es) {
                _putbit(0, cdn, 2);
            } else {
                unsigned char t = Get_Byte_3D_Table_DWord_XByte_YByte(IP3D(0x51A4), tco, tia);

                if (t != 0) {
                    ZS_U16(cfa_pwl_flag) = t;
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
    if (!TST(cdn, 4) && TST(lv_act_cle_slv_ivvt, 0)) {
        pwl_dly_ctr++;
        _putbit(1, cdn, 4);
    }
    if (TST(cdn, 4) && !TST(lv_act_cle_slv_ivvt, 0)) {
        if (pwl_dly_ctr != 0)
            pwl_dly_ctr--;
        _putbit(0, cdn, 4);
    }
}

/* the requested stage from the coolant maps by A/C state */
static unsigned char new_stage(void)
{
    if (conf_acp == 0)
        return TST(lv_im_acin, 4) ? MAP(0x51BC) : MAP(0x51B0);
    if (!TST(lv_im_acin, 4))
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
    if (TST(cdn, 0) == TST(lv_im_acin, 4) && U8(vs_state_cfa_prev) == vs_state_cfa &&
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
        tco_hys_cfa = sub_r12_13_ret_r4(tco, c_tco_hys_cfa);
    if (tco < tco_hys_cfa) {
        state_cfa_1 = state_cfa_new;
        tco_hys_cfa = 0;
        _putbit(0, cdn, 5);
        U8(t_cfa_low_hys) = 0;
    }
    if (TST(lv_im_acin, 6) && TST(lv_im_acin, 4))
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
    else if (TST(lv_cam_err, 12) || TST(lv_cam_err, 13) || TST(lv_cam_err, 14) || TST(lv_lam_lim_1_err, 0) ||
             TST(lv_lam_lim_1_err, 1) || TST(lv_acp_err, 5))
        state_cfa_is = 3;
    else
        state_cfa_is = stage();
    _putbit(TST(lv_im_acin, 4), cdn, 0);

    /* a stage change waits t_cfa_rtd calls */
    if (state_cfa_is == U8(state_cfa_is_prev)) {
        if (U8(t_cfa_rtd) == 0)
            state_cfa = state_cfa_is;
        else
            U8(t_cfa_rtd)--;
    } else if (state_cfa_is > U8(state_cfa_is_prev)) {
        if (TST(lv_im_acin, 6) && TST(lv_im_acin, 4))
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
    _putbit(b10, state_out_fault, 10);
    if (!TST(state_out_req, 1))
        _putbit(b10, state_out_diag, 10);
    _putbit(b8, state_out_fault, 8);
    if (!TST(state_out_req, 5))
        _putbit(b8, state_out_diag, 8);
    _putbit(b9, state_out_fault, 9);
    if (!TST(state_out_req, 3))
        _putbit(b9, state_out_diag, 9);
}

void Set_Out_Latch_Clr(void) { relays(0, 0, 0); }
void Set_Out_Latch_B2(void) { relays(1, 0, 0); }
void Set_Out_Latch_B1(void) { relays(0, 0, 1); }
void Set_Out_Latch_B12(void) { relays(1, 0, 1); }
void Set_Out_Latch_B0(void) { relays(0, 1, 0); }
