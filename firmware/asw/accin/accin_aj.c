/*
 * A/C compressor delays and output latch. Replaces accin_aj.a66.
 *
 * AccInDelay_SetIfLonger returns in USR0 (_Bool) whether it took the new
 * delay; accin_ac tests it after the call. The others are pointer-table
 * targets. Callers read no registers otherwise (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "tables.h"
#include "rt.h"
#include "asw/accin/accin.h"
#include "asw/tooth/tooth.h"
#include "bits.h"

void AcComp_OffDelay_Tick(void) __asm__("ACCOMP_OFFDELAY_TICK");
void AcComp_Out_Off_Delay(void) __asm__("ACCOMP_OUT_OFF_DELAY");
void Clr_Out_AJ_2(void) __asm__("CLR_OUT_AJ_2");

void AcComp_OffDelay_Tick(void)
{
    if (--t_accin_off_dly != 0)
        ZS_U16(tmr_accin_off_dly) = 1;
}

void AcComp_Out_Off_Delay(void)
{
    if (TST(lv_cdn_diag_maf_dif_ch_int, 11)) {
        Clr_Out_AJ();
        return;
    }
    _putbit(0, lv_act_aj, 13);
    ZS_U16(tmr_accout_off) = Get_IP_Word_2D_Table_DWord_YByte(IP2D(ip2d_accin_dly_st__near), n_32);
}

/* the output's fault and diagnosis bits, unless bit 11 holds it */
static void out_off(void)
{
    if (!TST(lv_act_aj, 11)) {
        _putbit(0, state_out_fault, 14);
        if (!TST(state_out_req, 2))
            _putbit(0, state_out_diag, 14);
    }
}

void Clr_Out_AJ_2(void)
{
    _putbit(0, lv_act_aj, 14);
    out_off();
}

_Bool AccInDelay_SetIfLonger(unsigned v)
{
    if (v < t_accin_dly || v == 0)
        return 0;
    if (t_accin_dly == 0)
        ZS_U16(tmr_accin_dly) = 1;
    t_accin_dly = v;
    if (TST(lv_im_p8_p7, 15)) {
        if (!TST(lv_act_aj, 14)) {
            _putbit(0, state_out_fault, 14);
            if (!TST(state_out_req, 2))
                _putbit(0, state_out_diag, 14);
        }
        ZS_U16(tmr_accin_dly_3) = 0;
        ZS_U16(tmr_accin_dly_2) = 0;
        _putbit(0, lv_act_aj, 12);
    }
    return 1;
}
