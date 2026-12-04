/*
 * EVAP leak diagnosis: the end of a diagnosis (its result in R12L: 0/1
 * the fault path, 2 the component check, which with conf_diagcp 2 counts
 * as the fault path), with the purge's part-load time, the state, the
 * interruption bits and the end-of-line sequence.
 *
 * And the tank pressure's dynamic watch (DiagCP_Calc_DtpDyw: the mean of
 * the pressure and its last value, the step to it, and whether that is
 * below the limit in R12, the result in RL4). It leaves the limit in R5,
 * which diagcp_st7.a66 read (RH5) much later on a path the caller check
 * couldn't rule out, so the C returns a long: the limit in R5, the result
 * in R4. Its callers are all C now (diagcp_intr.c, which reads the result
 * alone).
 *
 * Split from vap.a66 (its state arms are diagcp_intr.c since 2026-12-04).
 * Near: the state arms call these, so this sits next to diagcp_intr.c in
 * the layout. Callers read nothing else afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"

void _near DiagCP_SetFaultState(unsigned char r) __asm__("DIAGCP_SETFAULTSTATE");
unsigned long _near DiagCP_Calc_DtpDyw(unsigned lim) __asm__("DIAGCP_CALC_DTPDYW");
int Sat_Sub_S16(int a, int b) __asm__("SAT_SUB_S16");
unsigned Abs_S16(int a) __asm__("ABS_S16");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define RATIO2 lv_err_maf_tps_ratio_2
#define NOK    lv_diagcp_cdn_nok

/* the diagnosis' flags back to idle */
static void idle_flags(void)
{
    _putbit(0, RATIO2, 6);
    _putbit(0, RATIO2, 7);
    _putbit(0, RATIO2, 8);
    _putbit(0, RATIO2, 9);
    _putbit(0, lv_act_diagcps, 3);
    _putbit(0, RATIO2, 10);
}

void _near DiagCP_SetFaultState(unsigned char r)
{
    if (!TST(state_out_req, 9))
        ZS_U16(lv_maf_f9da) = (unsigned)(((unsigned long)ZS_U16(maf_pwm_base) * 0x20CU) >> 16);
    _putbit(0, RATIO2, 5);
    if (cl_mmv < c_cl_mmv_pl_diagcp && rel_flow_cps > c_rel_flow_min_cp_diagcp)
        t_pl_diagcp = c_t_1_pl_diagcp;
    else
        t_pl_diagcp = c_t_2_pl_diagcp;
    _putbit(0, lv_act_diagcps, 3);
    _putbit(0, RATIO2, 8);
    _putbit(0, RATIO2, 9);
    _putbit(0, NOK, 9);
    _putbit(0, NOK, 10);
    ZS_U16(state_diagcp_F978) = 0;
    _putbit(1, RATIO2, 6);
    _putbit(0, RATIO2, 7);
    if (r == 2) {
        if (conf_diagcp == 2) {
            r = 0;
        } else {
            state_diagcp = 13;
            idle_flags();
        }
    }
    if (r == 0 || r == 1) {
        intr_state_diagcp |= 2;
        state_diagcp = 11;
        _putbit(0, NOK, 2);
    }
    if (eol_state_diagcp == 1) {
        eol_state_diagcp = 2;
        idle_flags();
        intr_state_diagcp &= 0xFFFD;
        state_diagcp = 0;
        _putbit(0, NOK, 2);
        ZS_U16(g_f992) = c_t_dly_eol_diagcp;
        _putbit(1, NOK, 1);
    }
}

unsigned long _near DiagCP_Calc_DtpDyw(unsigned lim)
{
    unsigned char r;

    dtp_mv_dyw = (dtp_sword >> 1) + ((int)ZS_U16(g_cfba) >> 1);
    dtp_dif_dyw = Sat_Sub_S16(dtp_mv_dyw, dtp_sword);
    if (Abs_S16(dtp_dif_dyw) < lim) {
        _putbit(1, RATIO2, 15);
        r = 1;
    } else {
        _putbit(0, RATIO2, 15);
        r = 0;
    }
    return (unsigned long)lim << 16 | r;
}
