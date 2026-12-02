/*
 * Lambda adaptation in the NVM block at 1B4H..1BFH (sum at 1C0H): the
 * injection-time offset and factor (1B4H, 1B6H, kept only within their
 * calibrated limits), the catalyst diagnosis byte and lambda delay (1B8H,
 * 1BAH), the fuel-system stop counters (1BCH, 1BDH) and the cold-start
 * counter (1BEH); their restore, reset and save, and the catalyst
 * efficiency configuration. Replaces bank_s1b4.a66. The save writes the
 * catalyst byte as two bytes from its address, as the assembly did. The
 * sum is written from a word on the user stack, which the elevated write
 * only records (bl_exec_src_ptr); where the C keeps it may differ
 * (compiler issue 36). Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"

void LamAdapt_TI_NVM_Restore(void) __asm__("LAMADAPT_TI_NVM_RESTORE");
void Reset_ctr_cold_st_b96(void) __asm__("RESET_CTR_COLD_ST_B96");
void Lam_Adapt_Init_NVM(void) __asm__("LAM_ADAPT_INIT_NVM");
void NVM_Save_s1b4(void) __asm__("NVM_SAVE_S1B4");
void Calc_Conf_CatEff(void) __asm__("CALC_CONF_CATEFF");
void Calc_Ctr_Stop_FSD_2(void) __asm__("CALC_CTR_STOP_FSD_2");
void Filt_Lam_Dly_I_Ad(void) __asm__("FILT_LAM_DLY_I_AD");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define add_mmv lam_bank_1_lam_up_ti_ad_add_mmv
#define fac_mmv lam_bank_1_lam_up_ti_ad_fac_mmv
#define cat_diag lam_bank_1_cat_eff_struct_cat_diag
#define dly_ad lam_bank_1_lam_dly_t_dly_i_ad
#define dly_w lam_bank_1_lam_dly_t_dly_i_sword_1_

static void clear_cat_dly(void)
{
    cat_diag = 0;
    dly_w = 0;
    dly_ad = 0;
}

static void restore_cat_dly(void)
{
    cat_diag = NVM_U8(0x1B8);
    dly_w = NVM_U16(0x1BA);
    dly_ad = NVM_U16(0x1BA);
}

/* a word of the block within [lo, hi], else 0 */
static int within(unsigned k, int lo, int hi)
{
    int v = (int)NVM_U16(k);

    return v < lo || v > hi ? 0 : v;
}

void LamAdapt_TI_NVM_Restore(void)
{
    if (TST(can_fd58, 2) || nvm_sum(0x1B4, 12) != NVM_U16(0x1C0)) {
        Reset_ctr_cold_st_b96();
        return;
    }
    if (TST(lv_pl, 12) && conf_ad_rst != 0) {
        if (conf_ad_rst == 2)
            Lam_Adapt_Init_NVM();
        else
            Reset_ctr_cold_st_b96();
        return;
    }
    ctr_cold_st = NVM_U8(0x1BE);
    if (conf_lam == 0) {
        ctr_stop_fsd_new = 0;
        ctr_stop_fsd = 0;
        add_mmv = 0;
        fac_mmv = 0;
        cat_diag = 0;
        dly_ad = 0;
        ZS_U16(g_c79e) = 0;
        dly_w = 0;
        return;
    }
    add_mmv = within(0x1B4, c_ti_ad_add_min, c_ti_ad_add_max);
    fac_mmv = within(0x1B6, c_ti_ad_fac_min, c_ti_ad_fac_max);
    if (conf_cat_eff == 1) {
        ctr_stop_fsd = NVM_U8(0x1BC);
        ctr_stop_fsd_new = NVM_U8(0x1BD);
        restore_cat_dly();
    } else {
        ctr_stop_fsd_new = 0;
        ctr_stop_fsd = 0;
        clear_cat_dly();
    }
}

void Reset_ctr_cold_st_b96(void)
{
    ctr_cold_st = 0;
    ctr_stop_fsd_new = 0;
    ctr_stop_fsd = 0;
    add_mmv = 0;
    fac_mmv = 0;
    cat_diag = 0;
    dly_ad = 0;
    ZS_U16(g_c79e) = 0;
    dly_w = 0;
}

void Lam_Adapt_Init_NVM(void)
{
    ctr_stop_fsd_new = 0;
    ctr_stop_fsd = 0;
    add_mmv = 0;
    fac_mmv = 0;
    ctr_cold_st = NVM_U8(0x1BE);
    if (conf_lam == 0) {
        cat_diag = 0;
        dly_ad = 0;
        ZS_U16(g_c79e) = 0;
        dly_w = 0;
    } else if (conf_cat_eff == 1) {
        restore_cat_dly();
    } else {
        clear_cat_dly();
    }
}

void NVM_Save_s1b4(void)
{
    volatile unsigned sum;

    nvm_write(0x1BE, ctr_cold_st__addr, 1);
    if (conf_lam != 0) {
        nvm_write(0x1B4, lam_bank_1_lam_up_ti_ad_add_mmv__addr, 2);
        nvm_write(0x1B6, lam_bank_1_lam_up_ti_ad_fac_mmv__addr, 2);
        if (conf_cat_eff == 1) {
            Calc_Ctr_Stop_FSD_2();
            nvm_write(0x1BC, ctr_stop_fsd__addr, 1);
            nvm_write(0x1BD, ctr_stop_fsd_new__addr, 1);
            Filt_Lam_Dly_I_Ad();
            nvm_write(0x1B8, lam_bank_1_cat_eff_struct_cat_diag__addr, 2);
            nvm_write(0x1BA, lam_bank_1_lam_dly_t_dly_i_ad__addr, 2);
        }
    }
    sum = nvm_sum(0x1B4, 12);
    nvm_write(0x1C0, (unsigned)&sum, 2);
}

void Calc_Conf_CatEff(void)
{
    if (conf_lam != 0 && c_conf_cat_eff == 1) {
        _putbit(1, lv_conf_mis, 1);
        conf_cat_eff = 1;
    }
}
