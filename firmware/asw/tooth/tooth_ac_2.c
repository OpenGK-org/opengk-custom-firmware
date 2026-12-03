/*
 * A/C compressor: the refrigerant pressure cut-offs (lv_crk_tooth_err bit
 * 4 high, bit 5 low, each with hysteresis; bit 1 a cut-off held while the
 * traction control asks or the gear-shift delay runs), the start
 * conditions (ambient and battery), the request delay reset and the
 * gear-shift delay (bit 2 when it has run out); the A/C output latch
 * (state_out_fault/diag bit 14). Replaces tooth_ac_2.a66. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void AcComp_PressureCutoff(void) __asm__("ACCOMP_PRESSURECUTOFF");
void AcComp_AccIn_Reset(void) __asm__("ACCOMP_ACCIN_RESET");
void Calc_GS_Act_Delay(void) __asm__("CALC_GS_ACT_DELAY");
void AcComp_StartCond(void) __asm__("ACCOMP_STARTCOND");
void Clr_Out_AJ(void) __asm__("CLR_OUT_AJ");
void Set_Out_AJ(void) __asm__("SET_OUT_AJ");
_Bool AccInDelay_SetIfLonger(unsigned v) __asm__("ACCINDELAY_SETIFLONGER");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define err lv_crk_tooth_err

/* a cut-off is deferred (bit 1) while traction control asks, or while
   one is pending and the gear-shift delay hasn't run out */
static int deferred(void)
{
    return TST(lv_asr_req, 5) || (TST(err, 1) && !TST(err, 2));
}

static void cut(int bit)
{
    if (deferred()) {
        _putbit(1, err, 1);
    } else {
        if (bit == 4)
            _putbit(1, err, 4);
        else
            _putbit(1, err, 5);
        _putbit(0, err, 1);
        AccInDelay_SetIfLonger(1);
    }
}

void AcComp_PressureCutoff(void)
{
    if (conf_acp == 0)
        return;
    if (!TST(err, 4)) {
        if (acp > c_acp_max_rly_accout_off)
            cut(4);
    } else if ((unsigned char)sub_r12_13_ret_r4(c_acp_max_rly_accout_off, c_acp_max_hys) < acp) {
        AccInDelay_SetIfLonger(1);
    } else {
        _putbit(0, err, 4);
    }
    if (!TST(err, 5)) {
        if (acp < c_acp_min_rly_accout_off)
            cut(5);
    } else if ((unsigned char)Sat_Add_U8(c_acp_min_rly_accout_off, c_acp_min_hys) > acp) {
        AccInDelay_SetIfLonger(1);
    } else {
        _putbit(0, err, 5);
    }
}

void AcComp_AccIn_Reset(void)
{
    if (!TST(lv_conf_mis, 13))
        return;
    if (!TST(lv_act_aj, 14)) {
        _putbit(0, state_out_fault, 14);
        if (!TST(state_out_req, 2))
            _putbit(0, state_out_diag, 14);
    }
    ZS_U16(sw_timer_a) = 0;
    ZS_U16(lv_isc_f940) = 0;
    ZS_U16(g_f962) = 0;
    t_accin_dly = 0;
    state_acc_dly = 0;
    _putbit(0, lv_act_aj, 12);
    _putbit(0, lv_act_aj, 11);
}

/* the delay counts down from c_t_gs_act_dly, restarted while the shift
   request (lv_asr_req bit 5) was on last time */
void Calc_GS_Act_Delay(void)
{
    if (!TST(abs_def, 4)) {
        _putbit(1, err, 2);
        return;
    }
    if (TST(lv_asr_req, 5)) {
        _putbit(0, err, 2);
    } else {
        if (TST(err, 3))
            t_gs_act_dly = c_t_gs_act_dly;
        if (t_gs_act_dly != 0) {
            _putbit(0, err, 2);
            t_gs_act_dly--;
        } else {
            _putbit(1, err, 2);
        }
    }
    _putbit(TST(lv_asr_req, 5), err, 3);
}

static void out_on(void)
{
    _putbit(1, state_out_fault, 14);
    if (!TST(state_out_req, 2))
        _putbit(1, state_out_diag, 14);
}

void AcComp_StartCond(void)
{
    if (TST(lv_conf_mis, 13) && tam > c_tam_min_acc_st && vb > c_vb_min_acc_st &&
        (unsigned char)sub_r12_13_ret_r4(tco, tam) < c_hys_tam_acc_st && c_t_accout_st_act != 0) {
        _putbit(1, lv_act_aj, 13);
        _putbit(1, lv_act_aj, 14);
        out_on();
        ZS_U16(lv_tco_f942) = c_t_accout_st_act;
    }
}

void Clr_Out_AJ(void)
{
    if (!TST(lv_conf_mis, 13))
        return;
    _putbit(0, state_out_fault, 14);
    if (!TST(state_out_req, 2))
        _putbit(0, state_out_diag, 14);
    ZS_U16(lv_tco_f942) = 0;
    ZS_U16(g_f944) = 0;
    _putbit(0, lv_act_aj, 13);
    _putbit(0, lv_act_aj, 14);
}

void Set_Out_AJ(void)
{
    if (TST(lv_cdn_diag_maf_dif_ch_int, 11) || TST(lv_pl, 4)) {
        AcComp_AccIn_Reset();
        return;
    }
    out_on();
    _putbit(1, lv_act_aj, 11);
}
