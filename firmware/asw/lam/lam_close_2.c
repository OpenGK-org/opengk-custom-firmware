/*
 * Lambda closed-loop release and the purge close on a wall-film excess.
 * Replaces lam_close_2.a66.
 *
 * p_lam_bank1 points to the bank's lambda structure: +24H the release
 * delay (cycles), +0AH a signed word (negative: the wall-film check
 * applies). state_lam_ctl bit 10: delay over, bit 0: closed loop, bit 6:
 * closed once. lv_cp_set_close bit 9: wall film over its maximum (purge
 * closed), bit 10: its stop time lv_cp_cf94 taken. Callers read no
 * registers afterwards beyond R6-R8 (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void CanPurge_Set_Close_3(void) __asm__("CANPURGE_SET_CLOSE_3");
void ClrBits_Dfd66_a1a(void) __asm__("CLRBITS_DFD66_A1A");
unsigned Abs_S16_Simple(int x) __asm__("ABS_S16_SIMPLE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define close lv_cp_set_close
#define t_stop ZS_U16(lv_cp_cf94)

/* |ti_add_wf| over the maximum at the coolant temperature (axis set) */
static unsigned wf_max(void)
{
    unsigned a = Abs_S16_Simple(ti_add_wf);

    return a > Get_IP_Word_2D_Table(CAL_AT(ip_ti_wf_max_lam__tco));
}

void CanPurge_Set_Close_3(void)
{
    unsigned *p = (unsigned *)ZS_U16(p_lam_bank1);

    if (TST(lv_inh_int_puc_1, 1) || TST(lv_iga_dif_max_er, 11) || TST(lv_err_tps_det, 2) ||
        TST(lv_iga_tra_knk, 12) || TST(lv_pl, 2)) {
        p[0x24 / 2] = c_lam_cycnr;
        _putbit(0, state_lam_ctl, 10);
    } else if (p[0x24 / 2] == 0) {
        _putbit(1, state_lam_ctl, 10);
    } else {
        p[0x24 / 2]--;
    }

    Get_IP_Byte_Y_Axis(CAL_AT(ldp_tco_ti_wf_max_lam), tco);
    if ((int)p[0x0A / 2] < 0 && wf_max()) {
        _putbit(1, close, 9);
        if (!TST(close, 10)) {
            _putbit(1, close, 10);
            Get_IP_Byte_Y_Axis(CAL_AT(ldp_tco_t_lam_stop), tco);
            t_stop = Get_IP_Word_2D_Table(CAL_AT(ip_t_lam_stop__tco));
        }
    } else {
        _putbit(0, close, 10);
        if (TST(close, 9) && t_stop != 0 && !wf_max())
            t_stop--;
        else
            _putbit(0, close, 9);
    }

    if (TST(state_lam_ctl, 10) && TST(close, 11) && TST(state_lam_ctl2, 8) && n_32 > c_lam_n_min &&
        !TST(lv_pl, 4) &&
        (TST(lv_cdn_diag_maf_dif_ch_int, 14) ? TST(close, 3) : TST(close, 2)) &&
        !TST(lv_ch, 4) && !TST(close, 9)) {
        _putbit(1, state_lam_ctl, 0);
        _putbit(1, state_lam_ctl, 6);
    } else {
        _putbit(0, state_lam_ctl, 0);
    }
    ZS_U16(lv_cp_cf90) = (unsigned)lam_bank_1_lam_up_lam_mv_lpf;
    ZS_U8(lv_cp_cf92) = lam_bank_1_lam_up_lam_p_ctr;
}

void ClrBits_Dfd66_a1a(void)
{
    _putbit(0, state_lam_ctl, 6);
}
