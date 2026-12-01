/*
 * A/C compressor input delay (state_acc_dly 4, the delay tick). Replaces
 * accin_ac.a66. Both are pointer-table targets; AccInDelay_SetIfLonger
 * (accin_aj) returns in USR0.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void AcComp_AccIn_Dly5(void) __asm__("ACCOMP_ACCIN_DLY5");
void AcComp_AccIn_Tick(void) __asm__("ACCOMP_ACCIN_TICK");
_Bool AccInDelay_SetIfLonger(unsigned v) __asm__("ACCINDELAY_SETIFLONGER");

#define TST(w, n) (((w) & (1U << (n))) != 0)

void AcComp_AccIn_Dly5(void)
{
    if (!TST(lv_act_aj, 14)) {
        _putbit(0, state_out_fault, 14);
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
        ZS_U16(g_f962) = 1;
        return;
    }
    state_acc_dly = 0;
    if (TST(lv_im_acin, 4) && TST(imob_fda0, 15) && !TST(lv_act_aj, 15) &&
        !TST(lv_crk_tooth_err, 4) && !TST(lv_crk_tooth_err, 5)) {
        _putbit(1, lv_act_aj, 12);
        Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32__accin_dly), n_32);
        ZS_U16(sw_timer_a) = Get_IP_Word_2D_Table(CAL_AT(ip_accin_dly_2__n_32));
    }
}
