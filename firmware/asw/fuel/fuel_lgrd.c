/*
 * Canister purge: the fuel flow's rate limit (towards the target by at
 * most the rising or falling step for the air mass).
 *
 * Split from fuel_flow.a66, whose `JMPI` arms (ending in the shared tail
 * L_B19C6) call it with CALLA, so it is near and sits next to
 * fuel_flow.a66 in the layout. Callers read R4 afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

unsigned _near Calc_FuelFlow_Lgrd(unsigned tgt, unsigned cur) __asm__("CALC_FUELFLOW_LGRD");

unsigned _near Calc_FuelFlow_Lgrd(unsigned tgt, unsigned cur)
{
    unsigned step;

    Get_IP_Word_Y_Axis(CAL_AT(ldpm_maf_cyl_ip_rel_flow_inc_cp), maf_cyl);
    step = Get_IP_Word_2D_Table(CAL_AT(ip_fuel_flow_lgrd_pos_cp__maf_cyl));
    if (Sat_Sub_U16(tgt, cur) > step)
        return Sat_Add_U16_FFFF(cur, step);
    step = Get_IP_Word_2D_Table(CAL_AT(ip_fuel_flow_lgrd_neg_cp__maf_cyl));
    if (Sat_Sub_U16(cur, tgt) > step)
        return Sat_Sub_U16(cur, step);
    return tgt;
}
