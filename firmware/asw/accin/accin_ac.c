/*
 * A/C compressor input delay (state_acc_dly 4, the delay tick). Replaces
 * accin_ac.a66. Both are pointer-table targets; AccInDelay_SetIfLonger
 * (accin_aj) returns in USR0.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/accin/accin.h"
#include "bits.h"

void AcComp_AccIn_Dly5(void) __asm__("ACCOMP_ACCIN_DLY5");
void AcComp_AccIn_Tick(void) __asm__("ACCOMP_ACCIN_TICK");

void AcComp_AccIn_Dly5(void)
{
    if (!FLAG(lv_rly_accout_st)) {
        PUTFLAG(0, lv_im_rly_accout);
        if (!TST(state_out_req, 2))
            _putbit(0, state_out_diag, 14);
    }
    _putbit(0, lv_act_aj, 11);
    if (AccInDelay_SetIfLonger(c_accin_dly_5))
        state_acc_dly = 4;
}

void AcComp_AccIn_Tick(void)
{
    if (--t_accin_dly != 0) {
        ZS_U16(tmr_accin_dly) = 1;
        return;
    }
    state_acc_dly = 0;
    if (FLAG(lv_im_acin) && FLAG(lv_im_accin) && !TST(lv_act_aj, 15) &&
        !TST(lv_crk_tooth_err, 4) && !TST(lv_crk_tooth_err, 5)) {
        PUTFLAG(1, lv_rly_accout_ctrl);
        Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32__accin_dly), n_32);
        ZS_U16(tmr_accin_dly_2) = Get_IP_Word_2D_Table(CAL_AT(ip_accin_dly_2__n_32));
    }
}
