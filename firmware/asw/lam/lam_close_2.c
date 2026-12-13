/*
 * Lambda closed-loop release, held on a wall-film excess.
 * Replaces lam_close_2.a66.
 *
 * p_lam_bank1 points to the bank's lambda structure: +24H the release
 * delay (cycles), +0AH a signed word (negative: the wall-film check
 * applies). state_lam_ctl bit 10: delay over, bit 0: closed loop, bit 6:
 * closed once. lv_lam_stop_intr: wall film over its maximum (the closed
 * loop held for t_lam_stop), lam_stop_t_taken: that time
 * (ip_t_lam_stop__tco) taken. Callers read no
 * registers afterwards beyond R6-R8 (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/lam/lam.h"
#include "bits.h"

#define close flags_fd40
#define t_stop ZS_U16(t_lam_stop)

/* |ti_add_wf| over the maximum at the coolant temperature (axis set) */
static unsigned wf_max(void)
{
    unsigned a = Abs_S16_Simple(ti_add_wf);

    return a > Get_IP_Word_2D_Table(CAL_AT(ip_ti_wf_max_lam__tco));
}

void Calc_Lam_Release(void)
{
    unsigned *p = (unsigned *)ZS_U16(p_lam_bank1);

    if (FLAG(lv_obd_inh_lam_1) || FLAG(lv_cop) || FLAG(lv_fl) ||
        TST(lv_iga_tra_knk, 12) || FLAG(lv_puc)) {
        p[0x24 / 2] = c_lam_cycnr;
        _putbit(0, state_lam_ctl, 10);
    } else if (p[0x24 / 2] == 0) {
        _putbit(1, state_lam_ctl, 10);
    } else {
        p[0x24 / 2]--;
    }

    Get_IP_Byte_Y_Axis(CAL_AT(ldp_tco_ti_wf_max_lam), tco);
    if ((int)p[0x0A / 2] < 0 && wf_max()) {
        PUTFLAG(1, lv_lam_stop_intr);
        if (!FLAG(lam_stop_t_taken)) {
            PUTFLAG(1, lam_stop_t_taken);
            Get_IP_Byte_Y_Axis(CAL_AT(ldp_tco_t_lam_stop), tco);
            t_stop = Get_IP_Word_2D_Table(CAL_AT(ip_t_lam_stop__tco));
        }
    } else {
        PUTFLAG(0, lam_stop_t_taken);
        if (FLAG(lv_lam_stop_intr) && t_stop != 0 && !wf_max())
            t_stop--;
        else
            PUTFLAG(0, lv_lam_stop_intr);
    }

    if (TST(state_lam_ctl, 10) && FLAG(lv_dly_ls_ready) && TST(state_lam_ctl2, 8) && n_32 > c_lam_n_min &&
        !FLAG(lv_st) &&
        (FLAG(lv_is) ? FLAG(lv_lam_tco_lscl_is) : FLAG(lv_lam_tco_lscl)) &&
        !FLAG(lv_ti_ch) && !FLAG(lv_lam_stop_intr)) {
        _putbit(1, state_lam_ctl, 0);
        _putbit(1, state_lam_ctl, 6);
    } else {
        _putbit(0, state_lam_ctl, 0);
    }
    ZS_U16(lam_mv_lpf_save) = (unsigned)lam_bank_1_lam_up_lam_mv_lpf;
    ZS_U8(lam_p_ctr_save) = lam_bank_1_lam_up_lam_p_ctr;
}

void Clr_Lam_Closed_Once(void)
{
    _putbit(0, state_lam_ctl, 6);
}
