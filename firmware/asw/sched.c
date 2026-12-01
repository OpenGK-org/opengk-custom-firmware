/*
 * Scheduler steps: the fuel pump output, the battery-voltage window for
 * diagnosis (sched_flags2 bit 14), the SMARTRA phase sync, saving ti_co_is.
 * Replaces sched.a66. lv_sched_diag_inh bit 0 holds diagnosis off.
 * Callers read no registers afterwards (tools/callers.py), though
 * Clr_Diag_fd62_RetStatus still returns that bit in RL4.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void FuelPump_Out_6(void) __asm__("FUELPUMP_OUT_6");
void vb_sub(void) __asm__("VB_SUB");
unsigned char Clr_Diag_fd62_RetStatus(void) __asm__("CLR_DIAG_FD62_RETSTATUS");
void SMARTRA_Phase_Sync(void) __asm__("SMARTRA_PHASE_SYNC");
void write_eeprom_ti_co_is(void) __asm__("WRITE_EEPROM_TI_CO_IS");
void BL_Set_ExecMagic_Full_2(void) __asm__("BL_SET_EXECMAGIC_FULL_2");
void Calc_Inj_Pattern(void) __asm__("CALC_INJ_PATTERN");
void Check_VIN_Programmed(void) __asm__("CHECK_VIN_PROGRAMMED");
void ClrBits_Dfd66_a1a(void) __asm__("CLRBITS_DFD66_A1A");
void ClrBits_lv_asr_act_30e(void) __asm__("CLRBITS_LV_ASR_ACT_30E");
void ClrBits_lv_er_carb_b4_c7c(void) __asm__("CLRBITS_LV_ER_CARB_B4_C7C");
void Diag_MAF_TPS_Ratio_d1be(void) __asm__("DIAG_MAF_TPS_RATIO_D1BE");
void Init_CC5_Output(void) __asm__("INIT_CC5_OUTPUT");
void Init_GearRatio(void) __asm__("INIT_GEARRATIO");
void Init_ISC_State(void) __asm__("INIT_ISC_STATE");
void Output_CC12_P2_12_Disable(void) __asm__("OUTPUT_CC12_P2_12_DISABLE");
void Output_CC5_P2_5_Enable(void) __asm__("OUTPUT_CC5_P2_5_ENABLE");
void Read_Coding_Nibble(void) __asm__("READ_CODING_NIBBLE");
void Reset_Dc5dc_b9c(void) __asm__("RESET_DC5DC_B9C");
void Reset_ISA(void) __asm__("RESET_ISA");
void Reset_TI_IS(void) __asm__("RESET_TI_IS");
void Reset_ar_red_bas_thr_ivs_522(void) __asm__("RESET_AR_RED_BAS_THR_IVS_522");
void SMARTRA_auth_begin(void) __asm__("SMARTRA_AUTH_BEGIN");
void SMARTRA_auth_post_update(void) __asm__("SMARTRA_AUTH_POST_UPDATE");
void SMARTRA_tx_begin(void) __asm__("SMARTRA_TX_BEGIN");
void Set_TCO_Stop(void) __asm__("SET_TCO_STOP");
void Set_TOIL_Stop(void) __asm__("SET_TOIL_STOP");
void Set_lv_cps_err(void) __asm__("SET_LV_CPS_ERR");

#define diag_inh (ZS_U8(lv_sched_diag_inh) & 1)

void FuelPump_Out_6(void)
{
    Output_CC5_P2_5_Enable();
    Output_CC12_P2_12_Disable();
    Read_Coding_Nibble();
    ZS_U16(sw_timer_b) = c_t_efp;
    Diag_MAF_TPS_Ratio_d1be();
    Init_CC5_Output();
    Set_TOIL_Stop();
    Set_TCO_Stop();
}

void vb_sub(void)
{
    if (diag_inh)
        return;
    _putbit(vb >= c_vb_min_diag && v_igk >= c_vb_min_diag && vb <= c_vb_max_diag &&
            v_igk <= c_vb_max_diag, sched_flags2, 14);
}

unsigned char Clr_Diag_fd62_RetStatus(void)
{
    _putbit(0, sched_flags2, 14);
    return diag_inh;
}

void SMARTRA_Phase_Sync(void)
{
    Check_VIN_Programmed();
    if (diag_inh)
        return;
    Calc_Inj_Pattern();
    SMARTRA_tx_begin();
    _putbit(0, smartra_comms_status, 13);
    _putbit(0, smartra_comms_status, 14);
    _putbit(0, smartra_comms_status, 15);
    _putbit(0, lv_err_com_resp_imob, 0);
    ZS_U16(smartra_byte_timer) = 0;
    ZS_U8(smartra_comms_phase) = 1;
    SMARTRA_auth_begin();
    if (lv_conf_mis & (1U << 2))
        ClrBits_lv_er_carb_b4_c7c();
    Reset_ISA();
    Reset_Dc5dc_b9c();
    Reset_ar_red_bas_thr_ivs_522();
    Init_GearRatio();
    Init_ISC_State();
    Reset_TI_IS();
    Set_lv_cps_err();
    ClrBits_lv_asr_act_30e();
    ClrBits_Dfd66_a1a();
}

void write_eeprom_ti_co_is(void)
{
    if (!diag_inh) {
        Calc_Inj_Pattern();
        ti_co_is = (int)ZS_U16(lv_ti_c97a);
        SMARTRA_auth_post_update();
    }
    BL_Set_ExecMagic_Full_2();
}
