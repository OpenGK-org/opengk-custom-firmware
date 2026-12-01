/*
 * A/C pressure: the sensor reading (acp), its gradient limit, the
 * three-stage state with hysteresis (state_acp 0-3; 3 also on a sensor
 * fault) and the sensor DTC (record 0D656H). Replaces acp.a66. Callers
 * read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Set_Conf_ACP(void) __asm__("SET_CONF_ACP");
void Calc_ACP_State(void) __asm__("CALC_ACP_STATE");
void Calc_ACP(void) __asm__("CALC_ACP");
void Diag_ACP_Sensor(void) __asm__("DIAG_ACP_SENSOR");
void DTC_Update_Debounced(unsigned rec, unsigned dtc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define prev ZS_U8(g_c21f)
#define st   state_acp

void Set_Conf_ACP(void)
{
    conf_acp = c_conf_acp == 1;
}

void Calc_ACP_State(void)
{
    if (conf_acp != 0) {
        st = 0;
        _putbit(1, lv_fcut_fast, 5);
    }
}

/* the stage's lower switch point less its hysteresis is above acp */
static int below(unsigned char cfa, unsigned char hys)
{
    return (unsigned char)sub_r12_13_ret_r4(cfa, hys) > acp;
}

void Calc_ACP(void)
{
    unsigned char d;

    if (conf_acp == 0)
        return;
    if (v_acp_mes > c_acp_max_diag || v_acp_mes < c_acp_min_diag)
        acp = 0;
    else
        acp = Get_IP_Byte_2D_Table_DWord_YWord(IP2D(0x469E), v_acp_mes);

    d = prev < acp ? (unsigned char)sub_r12_13_ret_r4(acp, prev)
                   : (unsigned char)sub_r12_13_ret_r4(prev, acp);
    if (!TST(lv_fcut_fast, 5) && d > c_acp_grd_max) {
        acp = prev;
        _putbit(1, lv_fcut_fast, 5);
    } else {
        _putbit(0, lv_fcut_fast, 5);
    }

    if (TST(lv_acp_err, 5)) {
        st = 3;
    } else if (acp <= c_acp_2_cfa) {
        if (st == 3) {
            if (below(c_acp_3_cfa, c_acp_hys_3))
                st = 2;
        } else if (st == 1) {
            if (below(c_acp_1_cfa, c_acp_hys_1))
                st = 0;
        } else if (st == 2) {
            if (below(c_acp_2_cfa, c_acp_hys_2))
                st = 1;
        } else if (acp > c_acp_1_cfa) {
            st = 1;
        }
    } else {
        if (st == 1) {
            st = 2;
        } else if (st == 2) {
            if (acp > c_acp_3_cfa)
                st = 3;
        } else if (st == 3) {
            if (below(c_acp_3_cfa, c_acp_hys_3))
                st = 2;
        } else if (acp > c_acp_1_cfa) {
            st = 1;
        }
    }
    prev = acp;
}

/* out of range low: result 2, high: 1, else as it was */
void Diag_ACP_Sensor(void)
{
    if (conf_acp == 0)
        return;
    if (v_acp_mes < c_acp_min_diag)
        ZS_U8(dtc_test_result) = 2;
    else if (v_acp_mes > c_acp_max_diag)
        ZS_U8(dtc_test_result) = 1;
    DTC_Update_Debounced(0xD656, 0x5ADC, c_abc_inc_acp_diag, c_abc_max_acp_diag);
    _putbit(TST(dtc_status_work, 6), lv_acp_err, 5);
    if (ZS_U8(diag_d660) & 0x20)
        ZS_U16(diag_f86e) &= 0xFFDF;
    if (TST(lv_acp_err, 5))
        st = 3;
}
