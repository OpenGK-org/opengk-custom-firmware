/*
 * NVM storage at shutdown: the serial number (00AH, with its sum at 00CH),
 * the run time in three copies (0, 2, 4: trt_word, +1, +2), the 32-bit
 * counter at 006H, the bytes at 56AH with their sum, and the save sequence
 * (Calc_ECU_Diag_SF_2: the block's address from the bootloader, then every
 * module's save). Also the power-latch and adaptation-reset configuration,
 * and Parse_Serial_Nibbles (near, R4: the low nibbles of the calibration
 * header's serial at 0A0050H..53H, through DPP1). Replaces diag_nvm.a66.
 * The sums are written from a word on the user stack, which the flash
 * write only records (flash_src); where the C keeps it may differ
 * from the assembly. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include "tables.h"
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"
#include "asw/asw.h"
#include "asw/bank/bank.h"
#include "asw/comm/comm.h"
#include "asw/diag/diag.h"
#include "asw/dtc/dtc.h"
#include "asw/evap/evap.h"
#include "asw/imob/imob.h"
#include "asw/is/is.h"
#include "asw/knk/knk.h"
#include "asw/maf/maf.h"
#include "asw/mem/mem.h"
#include "asw/mis/mis.h"
#include "asw/mwss/mwss.h"
#include "asw/tcu/tcu.h"
#include "asw/toil/toil.h"
#include "asw/tooth/tooth.h"
#include "asw/tps/tps.h"
#include "bits.h"

void NVM_Save_s00c(void) __asm__("NVM_SAVE_S00C");
void Store_TRT_NVM(void) __asm__("STORE_TRT_NVM");
void Inc_Ctr_NVM_Saves(void) __asm__("INC_CTR_NVM_SAVES");
void NVM_Save_s56a(void) __asm__("NVM_SAVE_S56A");
void Calc_ECU_Diag_SF_2(void) __asm__("CALC_ECU_DIAG_SF_2");

/* the sum of n bytes at k, written after them */
static void save_sum(unsigned k, unsigned n)
{
    volatile unsigned sum;

    sum = nvm_sum(k, n);
    nvm_write(k + n, (unsigned)&sum, 2);
}

void NVM_Save_s00c(void)
{
    volatile unsigned serial;

    serial = Parse_Serial_Nibbles();
    nvm_write(0x0A, (unsigned)&serial, 2);
    save_sum(0x0A, 2);
}

void Store_TRT_NVM(void)
{
    nvm_write(0, (unsigned)&trt_word, 2);
    trt_word++;
    nvm_write(2, (unsigned)&trt_word, 2);
    trt_word++;
    nvm_write(4, (unsigned)&trt_word, 2);
    trt_word -= 2;
}

void Inc_Ctr_NVM_Saves(void)
{
    ZS_U32(ctr_nvm_saves)++;
    nvm_write(6, ctr_nvm_saves__addr, 4);
}

void NVM_Save_s56a(void)
{
    nvm_write(0x56A, tco_rest__addr, 1);
    nvm_write(0x56B, tco_last__addr, 1);
    save_sum(0x56A, 2);
}

void Calc_ECU_Diag_SF_2(void)
{
    if (TST(lv_ecu_stat, 0)) {
        ZS_U16(ctr_nvm_saves) = NVM_U16(6);
        ZS_U16(ctr_nvm_saves_hi) = NVM_U16(8);
    } else {
        ZS_U32(ctr_nvm_saves) = 0;
    }
    ZS_U16(nvm_blk_off) = ZS_U16(nvm_cur_off);
    ZS_U16(nvm_blk_pag) = ZS_U16(nvm_cur_pag);
    ecu_diag_sf_word &= 0xFFBF;
    Store_TRT_NVM();
    Inc_Ctr_NVM_Saves();
    if (!(ZS_U8(lv_sched_diag_inh) & 1)) {
        NVM_Save_s1a8();
        NVM_Save_s1a4();
        Store_IGA_Knk_Ad_NVM();
        NVM_Save_s1b0();
        NVM_Save_s56a();
        NVM_Save_s56e();
        NVM_Save_s574();
        NVM_Save_s57c();
        NVM_Save_s63e();
        NVM_Save_s640();
        NVM_Save_s641();
        NVM_Save_s642();
        NVM_Save_s5b2();
        Store_Knks_Gain_NVM();
        NVM_Save_s62e();
        NVM_Save_s62eb();
        SMARTRA_Save_data_to_EEPROM();
        NVM_Save_s5aa();
        NVM_Save_s5ae();
        NVM_Save_s1b4();
        NVM_Save_s1fa();
        NVM_Save_s200();
        NVM_Save_s5ce();
        NVM_Save_s582_CamAd();
        NVM_Save_s5d8();
        NVM_Save_s5dc();
        NVM_Save_s5c6();
        NVM_Save_s643();
        NVM_Save_s578();
        NVM_Save_s4aa();
        NVM_Save_s632();
    }
    NVM_Save_s63a();
    Diag_VS_Plaus();
    NVM_Save_s3da();
    Backup_ER_Adapt();
    DTC_Calc_Activation_MIL(0x40);
    PUTFLAG(TST(dtc_status_work, 6), lv_ecu_err);
    if (ZS_U8(dtc_ecu_flags) & 0x20)
        ZS_U16(dtc_ncpl_4_) &= 0xFFF7;
    NVM_Save_s210();
    NVM_Save_s210b();
    NVM_Save_s1ce_MisCtr();
    NVM_Save_s1c2();
    NVM_Save_s00c();
}

void Set_PL_Flags(void)
{
    if (c_conf_nvmy_rst == 1)
        PUTFLAG(1, lv_conf_nvmy_rst);
}

void Set_Conf_Ad_Rst(void)
{
    conf_ad_rst = c_conf_ad_rst;
}

#define SERIAL(i) (*(const unsigned char *)((asw_id_block__near + 0x2U) + (i)))

unsigned _near Parse_Serial_Nibbles(void)
{
    return (SERIAL(0) & 15U) << 12 | (SERIAL(1) & 15U) << 8 | (SERIAL(2) & 15U) << 4 | (SERIAL(3) & 15U);
}
