/*
 * Scheduler steps: the fuel pump output, the battery-voltage window for
 * diagnosis (sched_flags2 bit 14), what the ignition's edges start
 * (Ign_On_Init: the injection pattern, the SMARTRA exchange, the
 * immobilizer's key-on step and the controllers' resets; Ign_Off_Save:
 * ti_co_is kept, the immobilizer's key-off step, the bootloader's magic).
 * Replaces sched.a66. lv_sched_diag_inh bit 0 holds diagnosis off.
 * Callers read no registers afterwards (tools/callers.py), though
 * Clr_Diag_fd62_RetStatus still returns that bit in RL4.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/diag/diag.h"
#include "asw/imob/imob.h"
#include "asw/is/is.h"
#include "asw/lam/lam.h"
#include "asw/maf/maf.h"
#include "asw/mis/mis.h"
#include "asw/slv/slv.h"
#include "asw/sys/sys.h"
#include "asw/toil/toil.h"
#include "asw/tq/tq.h"
#include "asw/tqi/tqi.h"
#include "asw/vls/vls.h"

#define diag_inh (ZS_U8(lv_sched_diag_inh) & 1)

void FuelPump_Out_6(void)
{
    Output_CC5_P2_5_Enable();
    Output_CC12_P2_12_Disable();
    Init_Msk_Cyl_Tipr();
    ZS_U16(tmr_efp) = c_t_efp;
    Diag_MAF_TPS_Ratio_d1be();
    Init_CC5_Output();
    Set_TOIL_Stop();
    Set_TCO_Stop();
}

void Calc_Diag_Vb_Window(void)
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

void Ign_On_Init(void)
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
    Imob_Ign_On();
    if (lv_conf_mis & (1U << 2))
        ClrBits_lv_er_carb_b4_c7c();
    Reset_ISA();
    Reset_IVS_Mdl();
    Reset_ar_red_bas_thr_ivs_522();
    Init_GearRatio();
    Init_ISC_State();
    Reset_TI_IS();
    Set_lv_cps_err();
    ClrBits_lv_asr_act_30e();
    Clr_Lam_Closed_Once();
}

void Ign_Off_Save(void)
{
    if (!diag_inh) {
        Calc_Inj_Pattern();
        ti_co_is = (int)ZS_U16(ti_co_is_save);
        Imob_Ign_Off();
    }
    BL_Set_ExecMagic_Full_2();
}
