/*
 * A/C pressure: the sensor reading (acp), its gradient limit, the
 * three-stage state with hysteresis (state_acp 0-3; 3 also on a sensor
 * fault) and the sensor DTC (record 0D656H). Replaces acp.a66. Callers
 * read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "tables.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/dtc/dtc.h"
#include "bits.h"

#define prev ZS_U8(acp_prev)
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
    return (unsigned char)Sat_Sub_U8(cfa, hys) > acp;
}

void Calc_ACP(void)
{
    unsigned char d;

    if (conf_acp == 0)
        return;
    if (v_acp_mes > c_acp_max_diag || v_acp_mes < c_acp_min_diag)
        acp = 0;
    else
        acp = Get_IP_Byte_2D_Table_DWord_YWord(IP2D(ip2d_acp__near), v_acp_mes);

    d = prev < acp ? (unsigned char)Sat_Sub_U8(acp, prev)
                   : (unsigned char)Sat_Sub_U8(prev, acp);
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
    DTC_Update_Debounced(dtc_rec_acp__addr, DTC_DESC(DTC_ID_ACP), c_abc_inc_acp_diag, c_abc_max_acp_diag);
    _putbit(TST(dtc_status_work, 6), lv_acp_err, 5);
    if (ZS_U8(dtc_done_acp) & 0x20)
        ZS_U16(dtc_ncpl_6_) &= 0xFFDF;
    if (TST(lv_acp_err, 5))
        st = 3;
}
