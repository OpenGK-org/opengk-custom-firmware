/*
 * EVAP leak diagnosis: the end of a diagnosis (its result in R12L: 0/1
 * the fault path, 2 the component check, which with conf_diagcp 2 counts
 * as the fault path), with the purge's part-load time, the state, the
 * interruption bits and the end-of-line sequence.
 *
 * Split from vap.a66, which keeps the state arms ending in its shared tail
 * L_D3586 and DiagCP_Calc_DtpDyw (diagcp_st7.a66 reads RH5 after it, the
 * R12 it left there, much later on a path the caller check can't rule
 * out). Near: the state arms call it with CALLA, so it sits next to
 * vap.a66 in the layout. Callers read nothing afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"

void _near DiagCP_SetFaultState(unsigned char r) __asm__("DIAGCP_SETFAULTSTATE");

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
