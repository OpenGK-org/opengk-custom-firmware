/*
 * The upstream O2 sensor's OBD frequency diagnosis: the cycle bounds (90 %
 * and 10 % of the way from the filtered minimum to the maximum, /64)
 * while the diagnosis hasn't started, its reset, and the reset unless
 * obd_sf bit 13. Replaces comm_obd2.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "bits.h"
#include "rt.h"
#include "asw/comm/comm.h"

void Calc_LS_Up_OBD2_Freq(void) __asm__("CALC_LS_UP_OBD2_FREQ");

#define U8(n)  ZS_U8(n)
#define U16(n) ZS_U16(n)
#define O(n)   lam_bank_1_ls_up_obd2_struct_##n

void Calc_LS_Up_OBD2_CycNr(void)
{
    unsigned lo, span;

    if (U16(O(ls_up_obd2_carrier)) != 0)
        return;
    lo = U16(lam_bank_1_ls_up_vls_mmv_min);
    span = U16(lam_bank_1_ls_up_vls_mmv_max) - lo;
    U16(O(vls_cycnr_max)) = (Mul_U16_Hi(span, 0xE666) + lo) >> 6;
    span = U16(lam_bank_1_ls_up_vls_mmv_max) - lo;
    U16(O(vls_cycnr_min)) = (Mul_U16_Hi(span, 0x1999) + lo) >> 6;
}

void Calc_LS_Up_OBD2_Freq(void)
{
    _putbit(0, state_cat_diag, 1);
    PUTFLAG(0, lv_t_ls_frq_diag_1);
    U16(O(t_ls_frq_diag)) = 0;
    U8(lam_bank_1_ls_up_obd2_struct_div_t_ls_frq_diag) = 0;
    U16(O(ls_up_obd2_carrier)) = 0;
    U8(lam_bank_1_ls_up_obd2_struct_state_vls_frq) = 0;
    U16(lam_bank_1_ls_up_obd2_struct_vls_frq_prev) = 0;
    U16(O(sum_cyc)) = 0;
    U8(O(vls_cyc_afl_ratio)) = 0;
    U8(O(vls_cyc_afr_ratio)) = 0;
    U16(O(vls_cyc_afl_ratio_sum)) = 0;
    U16(O(vls_cyc_afr_ratio_sum)) = 0;
    U8(O(vls_cyc_afl_ratio_mv)) = 0;
    U8(O(vls_cyc_afr_ratio_mv)) = 0;
    U16(O(vls_cycnr_max)) = 0;
    U16(O(vls_cycnr_min)) = 0;
    U16(O(t_vls_cycnr)) = 0;
    U16(O(sum_cycnr_afl)) = 0;
    U16(O(sum_cycnr_afr)) = 0;
    U8(O(vls_cycnr_afl_ratio)) = 0;
    U8(O(vls_cycnr_afr_ratio)) = 0;
    U16(O(vls_cycnr_afl_ratio_sum)) = 0;
    U16(O(vls_cycnr_afr_ratio_sum)) = 0;
    U8(O(vls_cycnr_afl_ratio_mv)) = 0;
    U8(O(vls_cycnr_afr_ratio_mv)) = 0;
    U16(O(t_vls_afr_to_afl_sum)) = 0;
    U16(O(t_vls_afr_to_afl_sum_max)) = 0;
    U16(O(t_vls_afl_to_afr_sum)) = 0;
    U16(O(t_vls_afl_to_afr_sum_max)) = 0;
    U16(O(t_vls_cyc_afr_sum)) = 0;
    U16(O(t_vls_cyc_afr_sum_max)) = 0;
}

void LS_Up_OBD2_Freq_Gated(void)
{
    if (!(obd_sf & (1U << 13)))
        Calc_LS_Up_OBD2_Freq();
}
