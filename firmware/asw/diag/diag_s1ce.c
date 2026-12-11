/*
 * The OBD mode 6 results and misfire counters in the NVM block at
 * 1CEH..1F7H (sum at 1F8H): restored at start (or reset), saved at
 * shutdown. Replaces diag_s1ce.a66. The save writes its sum from a word on
 * the user stack, which the elevated write only records (bl_exec_src_ptr);
 * where the C keeps it may differ from the assembly. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"
#include "nvm.h"
#include "asw/diag/diag.h"

#define MIS_DC ((unsigned *)ctr_mis_dc_cyl_0___addr)          /* 4 words at 1E8H */
#define MIS_MMV ((unsigned *)ctr_mis_dc_mmv_cyl_0___addr)     /* 4 words at 1F0H */
#define V8(n) ZS_U8(n)
#define V16(n) ZS_U16(n)

void NVM_Restore_s1ce_MisCtr(void)
{
    unsigned char i;

    if ((lv_ecu_stat & 4) || nvm_sum(0x1CE, 0x2A) != NVM_U16(0x1F8)) {
        Calc_LS_Down_OBD2_Mod6();
        return;
    }
    V8(lam_bank_1_ls_up_obd2_struct_vls_cyc_dif_mod_6) = NVM_U8(0x1CE);
    V8(lam_bank_1_ls_up_obd2_struct_vls_cycnr_afr_ratio_mv_mod_6) = NVM_U8(0x1CF);
    V8(lam_bank_1_ls_up_obd2_struct_vls_cycnr_afl_ratio_mv_mod_6) = NVM_U8(0x1D0);
    V8(lam_bank_1_ls_down_obd2_struct_cycnr_ratio_vls_down_mod_6) = NVM_U8(0x1D1);
    V16(lam_bank_1_ls_down_obd2_struct_vls_diag_pue_ls_down_mod_6) = NVM_U16(0x1D2);
    V16(dtp_mv_mod_6_sword) = NVM_U16(0x1D4);
    V8(diagcp_dia_mod_6) = NVM_U8(0x1D6);
    V16(dtp_dif_cor_mod_6_sword) = NVM_U16(0x1D8);
    V16(lam_bank_1_lsh_up_obd2_struct_frc_stc_lsh_up_obd2_mod_6) = NVM_U16(0x1DE);
    V16(lam_bank_1_lsh_down_obd2_struct_frc_stc_lsh_down_obd2_mod_6) = NVM_U16(0x1E0);
    V16(ctr_mis_tot_nvmy) = NVM_U16(0x1E2);
    V16(ctr_mis_tot_hi) = NVM_U16(0x1E4);
    V16(ctr_mis_tot_dc) = NVM_U16(0x1E6);
    for (i = 0; i < 4; i++) {
        MIS_DC[i] = NVM_U16(0x1E8 + 2 * i);
        MIS_MMV[i] = NVM_U16(0x1F0 + 2 * i);
    }
}

void NVM_Save_s1ce_MisCtr(void)
{
    volatile unsigned sum;
    unsigned char i;

    nvm_write(0x1CE, lam_bank_1_ls_up_obd2_struct_vls_cyc_dif_mod_6__addr, 1);
    nvm_write(0x1CF, lam_bank_1_ls_up_obd2_struct_vls_cycnr_afr_ratio_mv_mod_6__addr, 1);
    nvm_write(0x1D0, lam_bank_1_ls_up_obd2_struct_vls_cycnr_afl_ratio_mv_mod_6__addr, 1);
    nvm_write(0x1D1, lam_bank_1_ls_down_obd2_struct_cycnr_ratio_vls_down_mod_6__addr, 1);
    nvm_write(0x1D2, lam_bank_1_ls_down_obd2_struct_vls_diag_pue_ls_down_mod_6__addr, 2);
    nvm_write(0x1D4, dtp_mv_mod_6_sword__addr, 2);
    nvm_write(0x1D6, diagcp_dia_mod_6__addr, 1);
    nvm_write(0x1D8, dtp_dif_cor_mod_6_sword__addr, 2);
    nvm_write(0x1DE, lam_bank_1_lsh_up_obd2_struct_frc_stc_lsh_up_obd2_mod_6__addr, 2);
    nvm_write(0x1E0, lam_bank_1_lsh_down_obd2_struct_frc_stc_lsh_down_obd2_mod_6__addr, 2);
    nvm_write(0x1E2, ctr_mis_tot_nvmy__addr, 4);
    nvm_write(0x1E6, ctr_mis_tot_dc__addr, 2);
    for (i = 0; i < 4; i++) {
        nvm_write(0x1E8 + 2 * i, (unsigned)&MIS_DC[i], 2);
        nvm_write(0x1F0 + 2 * i, (unsigned)&MIS_MMV[i], 2);
    }
    sum = nvm_sum(0x1CE, 0x2A);
    nvm_write(0x1F8, (unsigned)&sum, 2);
}

void Calc_LS_Down_OBD2_Mod6(void)
{
    unsigned char i;

    V8(lam_bank_1_ls_up_obd2_struct_vls_cyc_dif_mod_6) = 0;
    V8(lam_bank_1_ls_up_obd2_struct_vls_cycnr_afr_ratio_mv_mod_6) = 0;
    V8(lam_bank_1_ls_up_obd2_struct_vls_cycnr_afl_ratio_mv_mod_6) = 0;
    V8(lam_bank_1_ls_down_obd2_struct_cycnr_ratio_vls_down_mod_6) = 0;
    V16(lam_bank_1_ls_down_obd2_struct_vls_diag_pue_ls_down_mod_6) = 0x3FF;
    lam_bank_1_cat_eff_struct_cat_diag = 0;
    V16(dtp_mv_mod_6_sword) = 0x8000;
    V8(diagcp_dia_mod_6) = 0;
    V16(dtp_dif_cor_mod_6_sword) = 0;
    V16(lam_bank_1_lsh_up_obd2_struct_frc_stc_lsh_up_obd2_mod_6) = 0;
    V16(lam_bank_1_lsh_down_obd2_struct_frc_stc_lsh_down_obd2_mod_6) = 0;
    V16(ctr_mis_tot_nvmy) = 0;
    V16(ctr_mis_tot_hi) = 0;
    V16(ctr_mis_tot_dc) = 0;
    for (i = 0; i < 4; i++) {
        MIS_DC[i] = 0;
        MIS_MMV[i] = 0;
    }
}
