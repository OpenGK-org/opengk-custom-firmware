/*
 * Torque request min/max selection, the ASR fast torque, the MSR (engine
 * drag) torque and the trailing-throttle minimum torque. Replaces
 * tqi_msr.a66.
 *
 * The selection mixes unsigned and signed comparisons as the assembly
 * does; the helpers say which. lv_asr_act bits: 2/3 the set point below
 * the base at minimum ignition (hysteresis), 4 the fast request rises,
 * 5/6 fast torque/ignition intervention enabled, 7 ASR fast active,
 * 8/9 MSR requested/active, 10 its integral at the limit, 11 its time at
 * the limit. The flag bits are written with _putbit (BSET/BCLR):
 * compiler issue 33. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_TQI_Min_Pu(void) __asm__("CALC_TQI_MIN_PU");
void Reset_tqi_req_slow_2d6(void) __asm__("RESET_TQI_REQ_SLOW_2D6");
void Reset_tq_msr_int_306(void) __asm__("RESET_TQ_MSR_INT_306");
void ClrBits_lv_asr_act_30e(void) __asm__("CLRBITS_LV_ASR_ACT_30E");
void Calc_TQI_ASR_FAST(void) __asm__("CALC_TQI_ASR_FAST");
void Calc_TQI_MSR(void) __asm__("CALC_TQI_MSR");
void Calc_TQI_Req_MinMax(void) __asm__("CALC_TQI_REQ_MINMAX");

#define BIT(n) (1U << (n))
#define TST(w, n) (((w) & BIT(n)) != 0)
#define asr lv_asr_act
#define IP_TQI_MIN_PU  IP3D(0x4BA2)     /* over n_32, tco */
#define IP_TQI_ADD_PUC IP2D(0x4BAE)     /* over n_32 */
#define IP_TQI_MIN_AMP IP2D(0x4BB6)     /* over amp */
#define IP_MSR_CAN_THD IP2D(0x4BBE)     /* over n_32 */

static inline __attribute__((always_inline)) int ofs(unsigned v)
{
    return (int)(v + 0x8000U);
}

static unsigned min_u(unsigned a, unsigned b)
{
    return a < b ? a : b;
}

static unsigned max_u(unsigned a, unsigned b)
{
    return a > b ? a : b;
}

static int min_s(int a, int b)
{
    return a < b ? a : b;
}

static int max_s(int a, int b)
{
    return a > b ? a : b;
}

/* the minimum torque at trailing throttle (over n_32/tco and the ambient
   pressure, plus the post-start add-on during start); bits 2/3 of
   lv_asr_act: the set point below the base at minimum ignition */
void Calc_TQI_Min_Pu(void)
{
    tqi_min_pu_1 = (int)Get_IP_Word_3D_Table_DWord_XByte_YByte(IP_TQI_MIN_PU, n_32, tco);
    tqi_min_pu_1 = Sat_Add_S16(tqi_min_pu_1, ofs(Get_IP_Word_2D_Table_DWord_YWord(IP_TQI_MIN_AMP,
                                                                                  amp)));
    if (TST(lv_pl, 2)) {
        tqi_add_puc = ofs(Get_IP_Word_2D_Table_DWord_YByte(IP_TQI_ADD_PUC, n_32));
        tqi_min_pu = max_s(Sat_Add_S16(tqi_min_pu_1, tqi_add_puc), 0);
    } else {
        tqi_min_pu = tqi_min_pu_1;
    }
    tqi_bol = Mul_Q15_Sat_Signed(tqi_ref_lamb_scc, eff_iga_min);
    if (tqi_sp < tqi_bol) {
        _putbit(1, asr, 2);
        _putbit(1, asr, 3);
    } else if (Sat_Add_S16(tqi_bol, c_tqi_bol_set_hys) < tqi_sp) {
        _putbit(0, asr, 2);
        _putbit(0, asr, 3);
    }
}

void Reset_tqi_req_slow_2d6(void)
{
    tqi_req_slow = 0;
    tqi_req_fast = 0;
    _putbit(0, asr, 4);
    _putbit(1, asr, 5);
    _putbit(1, asr, 6);
    _putbit(0, asr, 7);
    tqi_asr_fast = 0x7FFF;
    tqi_asr_slow = 0x7FFF;
    _putbit(0, asr, 8);
    _putbit(0, asr, 9);
    _putbit(0, asr, 10);
    tqi_msr = 0;
    tq_msr_int = 0;
}

void Reset_tq_msr_int_306(void)
{
    tq_msr_int = 0;
    _putbit(0, asr, 10);
}

void ClrBits_lv_asr_act_30e(void)
{
    _putbit(0, asr, 11);
}

/* the ASR's fast torque request, when the traction control asks for it
   (lv_asr_req bit 4, a valid CAN value) above the idle speed and without
   ignition, cam or crank faults; 7FFFh (none) otherwise */
void Calc_TQI_ASR_FAST(void)
{
    if (!TST(can_fd58, 9))
        return;
    if (TST(lv_pl, 0) && !TST(lv_asr_req, 10) && !TST(lv_dur_igc_0_err, 0) &&
        !TST(lv_dur_igc_0_err, 1) && !TST(lv_dur_igc_0_err, 2) && !TST(lv_dur_igc_0_err, 3) &&
        !TST(lv_cam_err, 2) && !TST(lv_cam_err, 3) && !TST(lv_cps_err, 5) &&
        Add_r12_r13_Return_r4(n_sp_is, c_n_add_asr) < n_C93C && tqi_tcs_can < 0xFF &&
        TST(lv_asr_req, 4)) {
        _putbit(1, asr, 7);
        tqi_asr_fast = tqi_asr_req;
        return;
    }
    _putbit(0, asr, 7);
    tqi_asr_fast = 0x7FFF;
}

/* The drag torque control's request (lv_asr_req bit 7) is taken when its
   CAN value is below the map over n_32, above c_vs_min_msr and without
   faults or its limits (bits 10/11); its integral (of the request plus the
   losses / 32) and time count while it asks. */
void Calc_TQI_MSR(void)
{
    if (!TST(can_fd58, 9))
        return;
    _putbit(TST(lv_asr_req, 7) && !TST(lv_cdn_diag_maf_dif_ch_int, 11) && !TST(lv_pl, 4) &&
            !TST(lv_asr_req, 4) && !TST(asr, 11) && !TST(asr, 10) &&
            Get_IP_Byte_2D_Table_DWord_YByte(IP_MSR_CAN_THD, n_32) > tqi_msr_can &&
            lc_inh_msr == 0 && !TST(lv_cam_err, 0) && !TST(lv_asr_req, 10) &&
            vs > c_vs_min_msr && !TST(lv_dur_igc_0_err, 13) && !TST(lv_dur_igc_0_err, 14),
            asr, 8);
    if (TST(lv_asr_req, 7) && TST(asr, 8) &&
        Add_r12_r13_Return_r4(tqi_tcs_can, tqi_msr_can) == 0xFF) {
        _putbit(1, asr, 9);
        tqi_msr = tqi_msr_req;
    } else {
        _putbit(0, asr, 9);
        tqi_msr = 0;
    }
    if (!TST(lv_cdn_diag_maf_dif_ch_int, 11)) {
        if (!TST(lv_asr_req, 7))
            tq_msr_int = 0;
        else
            tq_msr_int = Sat_Add_S16_v2(tq_msr_int,
                                        Sat_Add_S16((int)tqi_msr_req, tq_loss) >> 5);
        if (tq_msr_int == 0)
            _putbit(0, asr, 10);
        else if (tq_msr_int >= c_tq_msr_int_max)
            _putbit(1, asr, 10);
    }
    if (!TST(lv_asr_req, 7))
        t_msr = 0;
    else
        t_msr = Add_r12_r13_Return_r4(t_msr, 1);
    if (t_msr == 0)
        _putbit(0, asr, 11);
    else if (t_msr >= c_t_max_msr)
        _putbit(1, asr, 11);
}

/* the slow and fast indicated torque requests: the reductions (reserve,
   gear shift, speed limiter, ASR) as minima, the increases (minimum
   request, gear shift, MSR) as maxima */
void Calc_TQI_Req_MinMax(void)
{
    unsigned r;
    int s;

    _putbit(lc_tq_fast_ena != 0, asr, 5);
    _putbit(lc_tq_iga_ena != 0, asr, 6);
    r = min_u((unsigned)tqi_add_act, tqi_gs_slow_dec);
    r = (unsigned)min_s((int)r, tqi_n_max);
    tqi_inter_slow = (int)min_u(r, tqi_asr_slow);
    s = (int)max_u(tqi_min_req, tqi_gs_slow_inc);
    tqi_req_slow = max_s((int)tqi_msr, max_s(s, tqi_inter_slow));
    tqi_ems = min_s(tqi_n_max, (int)tqi_req_tra);
    r = min_u((unsigned)tqi_ems, tqi_gs_fast_dec);
    tqi_inter_fast = (int)min_u(r, tqi_asr_fast);
    tqi_req_fast_dec = max_s((int)tqi_msr, max_s((int)tqi_min_req, tqi_inter_fast));
    tqi_req_fast_inc = (int)tqi_gs_fast_inc;
    tqi_req_fast = max_s(tqi_req_fast_dec, tqi_req_fast_inc);
    _putbit(tqi_req_fast_inc > tqi_req_fast_dec, asr, 4);
}
