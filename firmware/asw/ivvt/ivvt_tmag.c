/*
 * The IVVT solenoid magnet temperature model: tmag_ivvt over the oil and
 * coolant temperatures, and (Calc_TMag_IVVT_Slv) the flag lv_chg_tmag_ivvt
 * when it moved to another breakpoint of its axis. Moved here from driv.c,
 * which replaced driv.a66. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "tables.h"
#include "cal.h"
#include "rt.h"
#include "asw/ivvt/ivvt.h"
#include "bits.h"

#define tmag_idx ZS_U8(tmag_ivvt_idx)

/* the descriptor in page 28H */
#define IP_TMAG_IVVT       IP3D(ip3d_tmag_ivvt__near)  /* over toil, tco */

void Calc_TMag_IVVT(void)
{
    tmag_ivvt = Get_IP_Byte_3D_Table_DWord_XByte_YByte(IP_TMAG_IVVT, toil, tco);
}

/* the same; bit 9 of lv_act_cle_slv_ivvt is set when tmag_ivvt moved to
   another breakpoint of the magnet temperature axis (kept in
   tmag_ivvt_idx), cleared otherwise */
void Calc_TMag_IVVT_Slv(void)
{
    tmag_ivvt = Get_IP_Byte_3D_Table_DWord_XByte_YByte(IP_TMAG_IVVT, toil, tco);
    if (FLAG(lv_chg_tmag_ivvt))
        PUTFLAG(0, lv_chg_tmag_ivvt);
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tmag_ivvt_1_ivvt), tmag_ivvt);
    if (ZS_U8(ip_idx) != tmag_idx) {
        PUTFLAG(1, lv_chg_tmag_ivvt);
        tmag_idx = ZS_U8(ip_idx);
    }
}
