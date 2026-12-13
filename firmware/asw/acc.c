/*
 * Available engine torque for ASR (tqi_av_ems) and the torque loss of the
 * air-conditioning compressor (tq_loss_acc) with its switch-on/off fades.
 * Replaces acc.a66.
 *
 * lv_asr_act bits: 12 the compressor request seen last call (from
 * lv_act_aj bit 12), 13 the fast fade timer t_acc_fast runs, 14 the slow
 * one (t_acc_slow, counted every 100 calls), 15 the loss ramps toward a
 * new map value. The flag bits are written with _putbit (BSET/BCLR), as
 * in the assembly. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "bits.h"

#define av_ems_prev ZS_S16(tqi_av_ems_prev)
#define slow_div ZS_U8(t_acc_slow_div)
#define loss_z ZS_S16(tq_loss_acc_z)
#define loss_ramp ZS_S16(tq_loss_acc_ramp)

/* a map value without its 8000h offset */
static inline __attribute__((always_inline)) int ofs(unsigned v)
{
    return (int)(v + 0x8000U);
}

/* While a gear-shift or ASR reduction asks for less than last time (and
   not at start, lv_pl bit 2): the EMS torque within the reachable range
   (the lambda-efficiency maximum, the minimum-angle minimum). Otherwise
   tqi_av. */
void Calc_TQI_AV_EMS(void)
{
    int hi, lo;

    if (!TST(lv_ast, 6))
        return;
    if (((FLAG(lv_gs_ena) && FLAG(lv_gs_act) && tqi_gs_req < (unsigned)av_ems_prev) ||
         (FLAG(lv_asr_act) && FLAG(lv_asr_req) && tqi_asr_req < (unsigned)av_ems_prev)) &&
        !FLAG(lv_puc)) {
        hi = Sat_Add_S16(tqi_ems, tq_dif_p_d_fast_is);
        hi = Min_S16(Mul_Q15_Sat_Signed(tqi_ref_iga, eff_lamb_av), hi);
        lo = Mul_Q15_Sat_Signed(tqi_ref, eff_iga_min);
        tqi_av_ems = Max_S16(lo, hi);
    } else {
        tqi_av_ems = tqi_av;
    }
    av_ems_prev = tqi_av_ems;
}

void Reset_t_acc_fast(void)
{
    t_acc_fast = 0xFF;
    t_acc_slow = 0xFF;
    _putbit(0, lv_asr_act, 13);
    _putbit(0, lv_asr_act, 14);
    _putbit(FLAG(lv_im_prs_acc), lv_act_aj, 0);
    slow_div = 0;
}

/* the loss scaled by a byte map factor (Q23 with the given shift) */
static int scale(int v, unsigned f, unsigned sh)
{
    return Mul_S16_Q23(v, (int)(f << sh));
}

/* The compressor on (lv_act_aj bit 12): the loss map over tia and the
   pedal (or the pressure switch, lv_im_acin bit 6, without the pedal
   configured), ramped after a switch change, plus the idle adaptation,
   scaled over n_32 and faded in by the two timers. Off: the last loss
   faded out by the fast timer. Only the negative part counts. */
void Calc_TQ_Loss_Acc(void)
{
    int v;

    if (TST(lv_asr_act, 13)) {
        if (t_acc_fast == 0xFF)
            _putbit(0, lv_asr_act, 13);
        else
            t_acc_fast++;
    }
    if (TST(lv_asr_act, 14)) {
        slow_div++;
        if (t_acc_slow == 0xFF && slow_div >= 100) {
            _putbit(0, lv_asr_act, 14);
            slow_div = 0;
        } else if (slow_div >= 100) {
            t_acc_slow++;
            slow_div = 0;
        }
    }
    if (FLAG(lv_rly_accout_ctrl) && !TST(lv_asr_act, 12)) {
        t_acc_fast = 0;
        t_acc_slow = 0;
        _putbit(1, lv_asr_act, 13);
        _putbit(1, lv_asr_act, 14);
        slow_div = 0;
    } else if (!FLAG(lv_rly_accout_ctrl) && TST(lv_asr_act, 12)) {
        loss_z = tq_loss_acc;
        t_acc_fast = 0;
        t_acc_slow = 0xFF;
        _putbit(1, lv_asr_act, 13);
        _putbit(0, lv_asr_act, 14);
        slow_div = 0;
    }
    _putbit(FLAG(lv_rly_accout_ctrl), lv_asr_act, 12);
    if (FLAG(lv_rly_accout_ctrl)) {
        if (FLAG(lv_im_prs_acc) != TST(lv_act_aj, 0)) {
            _putbit(FLAG(lv_im_prs_acc), lv_act_aj, 0);
            _putbit(1, lv_asr_act, 15);
        }
        if (conf_acp != 0) {
            Get_IP_Byte_Y_Axis(CAL_AT(ldp_tia__tq_loss_acc_1), tia);
            Get_IP_Byte_X_Axis(CAL_AT(ldp_acp__tq_loss_acc_1), acp);
            v = ofs(Get_IP_Word_3D_Table(CAL_AT(ip_tq_loss_acc_1__tia__acp)));
        } else {
            Get_IP_Byte_Y_Axis(CAL_AT(ldp_tia__tq_loss_acc), tia);
            Get_IP_Byte_X_Axis(CAL_AT(ldp_lv_prs_acc__tq_loss_acc), FLAG(lv_im_prs_acc));
            v = ofs(Get_IP_Word_3D_Table(CAL_AT(ip_tq_loss_acc_0__tia__lv_prs_acc)));
        }
        if (TST(lv_asr_act, 15)) {
            loss_ramp = Ramp_Toward_S16(v, loss_ramp, c_tq_loss_acc_lgrd);
            if (v == loss_ramp)
                _putbit(0, lv_asr_act, 15);
        } else {
            loss_ramp = v;
        }
        Get_IP_Byte_Y_Axis(CAL_AT(ldp_n_32__tq_loss_acc), n_32);
        v = scale(Sat_Add_S16(loss_ramp, tq_dif_is_ad_acc),
                  Get_IP_Byte_2D_Table(CAL_AT(ip_tq_loss_acc_fac)), 2);
        if (TST(lv_asr_act, 13)) {
            Get_IP_Byte_Y_Axis(CAL_AT(ldp_t_acc__tq_loss_acc_on_fast), t_acc_fast);
            v = scale(v, Get_IP_Byte_2D_Table(CAL_AT(ip_fac_tq_loss_acc_on_fast)), 4);
        }
        if (TST(lv_asr_act, 14)) {
            Get_IP_Byte_Y_Axis(CAL_AT(ldp_t_acc__tq_loss_acc_on_slow), t_acc_slow);
            Get_IP_Byte_X_Axis(CAL_AT(ldp_n_32__fac_tq_loss_acc_on), n_32);
            v = scale(v, Get_IP_Byte_3D_Table(CAL_AT(ip_fac_tq_loss_acc_on_slow)), 2);
        }
    } else if (TST(lv_asr_act, 13)) {
        Get_IP_Byte_Y_Axis(CAL_AT(ldp_t_acc__fac_tq_loss_acc_off), t_acc_fast);
        v = scale(loss_z, Get_IP_Byte_2D_Table(CAL_AT(ip_fac_tq_loss_acc_off)), 2);
    } else {
        v = 0;
    }
    tq_loss_acc = v < 0 ? v : 0;
    tq_add_acc = 0;
}
