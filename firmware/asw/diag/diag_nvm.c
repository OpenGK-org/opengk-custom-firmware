/*
 * NVM storage at shutdown: the serial number (00AH, with its sum at 00CH),
 * the run time in three copies (0, 2, 4: trt_word, +1, +2), the 32-bit
 * counter at 006H, the bytes at 56AH with their sum, and the save
 * sequence (Calc_ECU_Diag_SF_2: the block's address from the bootloader,
 * then every module's save). Also the power-latch and adaptation-reset
 * configuration, and Parse_Serial_Nibbles (near, R4: the low nibbles of
 * the calibration header's serial at 0A0050H..53H, through DPP1).
 * Replaces diag_nvm.a66. The sums are written from a word on the user
 * stack, which the elevated write only records (bl_exec_src_ptr); where
 * the C keeps it may differ (compiler issue 36). Callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"

void NVM_Save_s00c(void) __asm__("NVM_SAVE_S00C");
void Store_TRT_NVM(void) __asm__("STORE_TRT_NVM");
void Inc_Ctr_f896_NVM(void) __asm__("INC_CTR_F896_NVM");
void NVM_Save_s56a(void) __asm__("NVM_SAVE_S56A");
void Calc_ECU_Diag_SF_2(void) __asm__("CALC_ECU_DIAG_SF_2");
void Set_PL_Flags(void) __asm__("SET_PL_FLAGS");
void Set_Conf_Ad_Rst(void) __asm__("SET_CONF_AD_RST");
unsigned _near Parse_Serial_Nibbles(void) __asm__("PARSE_SERIAL_NIBBLES");
void DTC_Calc_Activation_MIL(unsigned bit) __asm__("DTC_CALC_ACTIVATION_MIL");

#define F(n, s) void n(void) __asm__(s);
F(Backup_ER_Adapt, "BACKUP_ER_ADAPT") F(Diag_VS_Plaus, "DIAG_VS_PLAUS")
F(NVM_Save_s1a4, "NVM_SAVE_S1A4") F(NVM_Save_s1a8, "NVM_SAVE_S1A8") F(NVM_Save_s1b0, "NVM_SAVE_S1B0")
F(NVM_Save_s1b4, "NVM_SAVE_S1B4") F(NVM_Save_s1c2, "NVM_SAVE_S1C2")
F(NVM_Save_s1ce_MisCtr, "NVM_SAVE_S1CE_MISCTR") F(NVM_Save_s1fa, "NVM_SAVE_S1FA")
F(NVM_Save_s200, "NVM_SAVE_S200") F(NVM_Save_s210, "NVM_SAVE_S210") F(NVM_Save_s210b, "NVM_SAVE_S210B")
F(NVM_Save_s3da, "NVM_SAVE_S3DA") F(NVM_Save_s4aa, "NVM_SAVE_S4AA") F(NVM_Save_s56e, "NVM_SAVE_S56E")
F(NVM_Save_s574, "NVM_SAVE_S574") F(NVM_Save_s578, "NVM_SAVE_S578") F(NVM_Save_s57c, "NVM_SAVE_S57C")
F(NVM_Save_s582_CamAd, "NVM_SAVE_S582_CAMAD") F(NVM_Save_s5aa, "NVM_SAVE_S5AA")
F(NVM_Save_s5ae, "NVM_SAVE_S5AE") F(NVM_Save_s5b2, "NVM_SAVE_S5B2") F(NVM_Save_s5c6, "NVM_SAVE_S5C6")
F(NVM_Save_s5ce, "NVM_SAVE_S5CE") F(NVM_Save_s5d8, "NVM_SAVE_S5D8") F(NVM_Save_s5dc, "NVM_SAVE_S5DC")
F(NVM_Save_s62e, "NVM_SAVE_S62E") F(NVM_Save_s62eb, "NVM_SAVE_S62EB") F(NVM_Save_s632, "NVM_SAVE_S632")
F(NVM_Save_s63a, "NVM_SAVE_S63A") F(NVM_Save_s63e, "NVM_SAVE_S63E") F(NVM_Save_s640, "NVM_SAVE_S640")
F(NVM_Save_s641, "NVM_SAVE_S641") F(NVM_Save_s642, "NVM_SAVE_S642") F(NVM_Save_s643, "NVM_SAVE_S643")
F(SMARTRA_Save_data_to_EEPROM, "SMARTRA_SAVE_DATA_TO_EEPROM")
F(Store_IGA_Knk_Ad_NVM, "STORE_IGA_KNK_AD_NVM") F(Store_Knks_Gain_NVM, "STORE_KNKS_GAIN_NVM")

#define TST(w, n) (((w) & (1U << (n))) != 0)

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

void Inc_Ctr_f896_NVM(void)
{
    ZS_U32(diag_f896)++;
    nvm_write(6, diag_f896__addr, 4);
}

void NVM_Save_s56a(void)
{
    nvm_write(0x56A, tco_rest__addr, 1);
    nvm_write(0x56B, lv_ti_f4a6__addr, 1);
    save_sum(0x56A, 2);
}

void Calc_ECU_Diag_SF_2(void)
{
    if (TST(can_fd58, 0)) {
        ZS_U16(diag_f896) = NVM_U16(6);
        ZS_U16(diag_f898) = NVM_U16(8);
    } else {
        ZS_U32(diag_f896) = 0;
    }
    ZS_U16(diag_f890) = ZS_U16(bl_cur_addr_lo);
    ZS_U16(diag_f892) = ZS_U16(bl_cur_addr_hi);
    ecu_diag_sf_word &= 0xFFBF;
    Store_TRT_NVM();
    Inc_Ctr_f896_NVM();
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
    _putbit(TST(dtc_status_work, 6), lv_ecu_err, 3);
    if (ZS_U8(dtc_ecu_flags) & 0x20)
        ZS_U16(dtc_st_grp_ecu) &= 0xFFF7;
    NVM_Save_s210();
    NVM_Save_s210b();
    NVM_Save_s1ce_MisCtr();
    NVM_Save_s1c2();
    NVM_Save_s00c();
}

void Set_PL_Flags(void)
{
    if (c_conf_nvmy_rst == 1)
        _putbit(1, lv_pl, 14);
}

void Set_Conf_Ad_Rst(void)
{
    conf_ad_rst = c_conf_ad_rst;
}

#define SERIAL(i) (*(const unsigned char *)(0x4050 + (i)))

unsigned _near Parse_Serial_Nibbles(void)
{
    return (SERIAL(0) & 15U) << 12 | (SERIAL(1) & 15U) << 8 | (SERIAL(2) & 15U) << 4 | (SERIAL(3) & 15U);
}
