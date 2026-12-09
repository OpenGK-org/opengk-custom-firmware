/*
 * The start-up restore sequence (Calc_TRT_Word: the NVM block's address
 * from the bootloader, every module's NVM restore in turn), the total run
 * time counter and the NVM restores of 00AH (the serial check) and 56AH.
 * Replaces diag_trt.a66. Parse_Serial_Nibbles (diag_nvm.a66) is near and
 * returns R4. Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"
#include "nvm.h"
#include "asw/asw.h"
#include "asw/bank/bank.h"
#include "asw/cam/cam.h"
#include "asw/comm/comm.h"
#include "asw/diag/diag.h"
#include "asw/diagcp/diagcp.h"
#include "asw/dtc/dtc.h"
#include "asw/evap/evap.h"
#include "asw/imob/imob.h"
#include "asw/is/is.h"
#include "asw/knk/knk.h"
#include "asw/mem/mem.h"
#include "asw/mis/mis.h"
#include "asw/mwss/mwss.h"
#include "asw/toil/toil.h"
#include "asw/tps/tps.h"

void Calc_TRT_Word(void) __asm__("CALC_TRT_WORD");
void NVM_Restore_s00c(void) __asm__("NVM_RESTORE_S00C");
void Calc_TRT_Upd(void) __asm__("CALC_TRT_UPD");
void NVM_Restore_s56a(void) __asm__("NVM_RESTORE_S56A");

#define TST(w, n) (((w) & (1U << (n))) != 0)

void Calc_TRT_Word(void)
{
    BL_Arm_Exec_Magic(0x5C, 0x28);
    if (TST(can_fd58, 0)) {
        ZS_U16(diag_f890) = ZS_U16(bl_cur_addr_lo);
        ZS_U16(diag_f892) = ZS_U16(bl_cur_addr_hi);
    } else {
        ZS_U16(diag_f890) = 0;
        ZS_U16(diag_f892) = 1;
    }
    NVM_Restore_s00c();
    _putbit(TST(lv_im_acin, 3), lv_pl, 13);
    NVM_Restore_s210();
    ecu_diag_sf_word = (ecu_diag_sf_word & 0xFFE0) | (ZS_U16(ccp_e79e) & 0x1F);
    NVM_Restore_s3da();
    Backup_ER_Adapt_Seg();
    Calc_ECU_Diag_SF();
    if (ZS_U8(lv_sched_diag_inh) & 1) {
        trt_word = 0;
        ZS_U8(g_c4a7) = 0;
    } else {
        Set_Conf_VS();
        if (TST(lv_pl, 14) && TST(lv_pl, 13))
            _putbit(1, lv_pl, 12);
        Calc_TI_AS();
        Calc_TRT_Upd();
        NVM_Restore_s1a8();
        NVM_Restore_s1a4();
        Calc_IGA_Ad2_Knk();
        Restore_Knks_Gain_NVM();
        Restore_TPS_AdMmv_IS();
        NVM_Restore_s56a();
        if (TST(lv_conf_mis, 2))
            Restore_ER_Adapt();
        Calc_ER_Adapt_Upd();
        NVM_Restore_s56e();
        NVM_Restore_s574();
        Restore_TQ_Dif_IS_Ad();
        LamAdapt_TI_NVM_Restore();
        CanPurge_Adapt_Flow();
        Restore_Evap_Ctrs();
        Calc_TI_CO_IS();
        Imob_Init();
        Calc_MWSS_Vdif_2();
        Restore_Cam_Ad_NVM();
        Calc_Ratio_TQI_Max_Stnd();
        NVM_Restore_s5c6();
        NVM_Restore_s63a();
        CCP_Checksum_Gate();
        NVM_Restore_s1ce_MisCtr();
        Restore_OBD_Stat();
        if (TST(lv_pl, 12))
            Reset_Adaptive_LearnedValues();
        Restore_TAM_NVM();
        Set_opg_sp_st_isa_7dc();
        NVM_Restore_s62e();
        NVM_Restore_s62eb();
        NVM_Restore_s5ce();
        Set_Dc341_CamErr();
        if (!TST(lv_conf_mis, 9))
            ecu_diag_sf_word &= 0xFFEF;
    }
    if (!TST(lv_pl, 12))
        NVM_Restore_s4c2();
    DiagCP_Collect_Samples();
    DiagCP_Precond();
    NVM_Restore_s578();
    eng_state = 0;
    _putbit(1, lv_cdn_diag_maf_dif_ch_int, 11);
    v_tco_word = (ZS_U16(g_fa80) & 0x3FF) << 6;
    DTC_Calc_Activation_MIL(0x3F);
    _putbit(TST(dtc_status_work, 6), lv_ecu_err, 3);
    if (ZS_U8(dtc_ecu_flags) & 0x20)
        ZS_U16(dtc_st_grp_ecu) &= 0xFFF7;
    crc_status |= 0x1084;
}

/* the serial number at 00AH (summed at 00CH) against the one in the
   calibration header */
void NVM_Restore_s00c(void)
{
    if (nvm_sum(0x0A, 2) != NVM_U16(0x0C) || NVM_U16(0x0A) != Parse_Serial_Nibbles())
        _putbit(1, can_fd58, 2);
}

/* the run time from the three copies at 0, 2 and 4 that agree */
void Calc_TRT_Upd(void)
{
    unsigned w0 = NVM_U16(0), w2 = NVM_U16(2), w4 = NVM_U16(4);

    if (w0 + 1 == w2 || w0 + 2 == w4)
        trt_word = w0;
    else if (w2 + 1 == w4)
        trt_word = w2 - 1;
    else
        trt_word = 0;
}

void NVM_Restore_s56a(void)
{
    if (!TST(lv_pl, 12) && !TST(can_fd58, 2) && nvm_sum(0x56A, 2) == NVM_U16(0x56C)) {
        tco_rest = NVM_U8(0x56A);
        ZS_U8(lv_ti_f4a6) = NVM_U8(0x56B);
    } else {
        tco_rest = 0xFF;
        ZS_U8(lv_ti_f4a6) = 0;
    }
}
