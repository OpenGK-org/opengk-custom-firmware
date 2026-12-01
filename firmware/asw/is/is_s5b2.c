/*
 * Idle speed: the maximum set point, and the idle torque adaptation in the
 * NVM block (5B2H-5C3H: the three values and the three 32-bit
 * integrators, their xor_routine sum at 5C4H). Replaces is_s5b2.a66.
 * NVM_Save_s5b2 writes the sum from a word on the user stack, which the
 * elevated write only records (bl_exec_src_ptr); where the C keeps it may
 * differ (compiler issue 36). Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"

void Calc_N_SP_IS_MAX(void) __asm__("CALC_N_SP_IS_MAX");
void NVM_Save_s5b2(void) __asm__("NVM_SAVE_S5B2");
void Restore_TQ_Dif_IS_Ad(void) __asm__("RESTORE_TQ_DIF_IS_AD");
void Reset_TQ_Dif_IS_Ad(void) __asm__("RESET_TQ_DIF_IS_AD");

#define TST(w, n) (((w) & (1U << (n))) != 0)

void Calc_N_SP_IS_MAX(void)
{
    n_sp_is_max = n_sp_is + c_n_dif_max_is;
    if (TST(lv_cdn_diag_maf_dif_ch_int, 14))
        n_sp_is_max = Sub_Floor0_S16(n_sp_is_max,
                                     Mul_S16_Hi(n_dif_mmv, (unsigned)c_n_dif_fac << 8));
}

void NVM_Save_s5b2(void)
{
    volatile unsigned sum;

    nvm_write(0x5B2, 0xF694, 2);
    nvm_write(0x5B4, 0xF696, 2);
    nvm_write(0x5B6, 0xF698, 2);
    nvm_write(0x5B8, 0xF69A, 4);
    nvm_write(0x5BC, 0xF69E, 4);
    nvm_write(0x5C0, 0xF6A2, 4);
    sum = nvm_sum(0x5B2, 0x12);
    nvm_write(0x5C4, (unsigned)&sum, 2);
}

void Restore_TQ_Dif_IS_Ad(void)
{
    if ((TST(lv_pl, 12) && conf_ad_rst != 0) || TST(can_fd58, 2) ||
        NVM_U16(0x5C4) != nvm_sum(0x5B2, 0x12)) {
        Reset_TQ_Dif_IS_Ad();
        return;
    }
    ZS_U16(tq_dif_is_ad) = NVM_U16(0x5B2);
    ZS_U16(tq_dif_is_ad_conv) = NVM_U16(0x5B4);
    ZS_U16(tq_dif_is_ad_acc) = NVM_U16(0x5B6);
    ZS_U16(tq_dif_is_ad_inter) = NVM_U16(0x5B8);
    ZS_U16(lv_tq_f69c) = NVM_U16(0x5BA);
    ZS_U16(tq_dif_is_ad_acc_1_inter) = NVM_U16(0x5BC);
    ZS_U16(lv_tq_f6a0) = NVM_U16(0x5BE);
    ZS_U16(tq_dif_is_ad_acc_conv_inter) = NVM_U16(0x5C0);
    ZS_U16(lv_tq_f6a4) = NVM_U16(0x5C2);
}
