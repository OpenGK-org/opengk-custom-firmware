/*
 * The fast fuel cut-off's enable (part load, warm, closed throttle, no
 * torque request, above a speed) and the start torque (from the start
 * speed difference and coolant temperature, rising at once, falling
 * through a filter).
 *
 * Split from tq_fcut.a66, which keeps Calc_FuelFlow_Add_CP (the `JMPI`
 * dispatcher of fuel_flow.a66's arms). Callers read nothing afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_Fcut_Fast(void) __asm__("CALC_FCUT_FAST");
void Calc_TQ_St(void) __asm__("CALC_TQ_ST");

#define TST(w, n) (((w) & (1U << (n))) != 0)

void Calc_Fcut_Fast(void)
{
    if (!TST(lv_pl, 0) && !TST(lv_pl, 1))
        return;
    if (tco >= c_tco_min_fcut_fast && !TST(lv_maf_puls, 15) && !TST(lv_lam_fd2c, 4) && TST(lv_ch, 6) &&
        TST(lv_ct, 0) && tqi_req_tra == 0 && n_32 >= c_n_min_fcut_fast)
        _putbit(1, lv_fcut_fast, 0);
    else
        _putbit(0, lv_fcut_fast, 0);
    _putbit(0, lv_fcut_fast, 1);
}

void Calc_TQ_St(void)
{
    if (TST(lv_ast, 5))
        return;
    tq_st_1 = Get_IP_Word_3D_Table_DWord_XByte_YWord(IP3D(0x4686), n_dif_st + 0x8000U, tco) - 0x8000U;
    if (tq_st_1 >= tq_st)
        tq_st = tq_st_1;
    else
        tq_st = Interp_S16(tq_st, tq_st_1, (unsigned)c_tq_st_crlc << 8);
}
