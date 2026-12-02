/*
 * IVVT task groups: the per-cam workers, run with p_ivvt_cam_m/_s set to
 * the intake cam structures (0CADAH, 0CBCAH) unless IVVT is inhibited,
 * and the revolution tick (cam adaptation NVM flag, the event ring entry
 * 42h on a trip fault). Replaces ivvt_cam_3.a66. The R12 arguments are
 * the cams' parameter records in page 28H. IVVT_OCV_Meas_1 reads its
 * caller's RL6 (see ivvt_ocv.a66); IVVT_MesStep_Start leaves R6 as it
 * arrives, as the assembly did. Two are pointer-table targets; callers
 * read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

#define F(name, label) void name(void) __asm__(label);
#define FP(name, label) void name(unsigned rec) __asm__(label);
F(IVVT_Task_Group_1, "IVVT_TASK_GROUP_1") F(IVVT_CamSp_Group, "IVVT_CAMSP_GROUP")
F(IVVT_Reset_CamSp, "IVVT_RESET_CAMSP") F(IVVT_Save_CamDif, "IVVT_SAVE_CAMDIF")
F(IVVT_Task_Group_2, "IVVT_TASK_GROUP_2") F(IVVT_MesStep_Tick, "IVVT_MESSTEP_TICK")
F(IVVT_Diag_Group, "IVVT_DIAG_GROUP") F(IVVT_Rev_Clc_Tick, "IVVT_REV_CLC_TICK")
F(IVVT_MesStep_Start, "IVVT_MESSTEP_START")
F(Calc_Cam_Dif, "CALC_CAM_DIF") F(Calc_Cam_Sp_AFL, "CALC_CAM_SP_AFL") F(Calc_Cam_Sp_Add, "CALC_CAM_SP_ADD")
F(Calc_Cam_Sp_Add_2, "CALC_CAM_SP_ADD_2") F(Calc_Cam_Sp_Clc, "CALC_CAM_SP_CLC")
F(Calc_Cam_Sp_Ctl, "CALC_CAM_SP_CTL") FP(Calc_IVVT_CamAd_Hold, "CALC_IVVT_CAMAD_HOLD")
FP(Calc_IVVT_CamAd_Pos, "CALC_IVVT_CAMAD_POS") F(Calc_IVVT_CamSp_Add, "CALC_IVVT_CAMSP_ADD")
F(Calc_IVVT_CamSp_Clc_2, "CALC_IVVT_CAMSP_CLC_2") F(Calc_IVVT_CamSp_Fac, "CALC_IVVT_CAMSP_FAC")
F(Calc_IVVT_Delay, "CALC_IVVT_DELAY") FP(Calc_IVVT_HPWM_Adapt, "CALC_IVVT_HPWM_ADAPT")
F(Calc_IVVT_HPWM_Base, "CALC_IVVT_HPWM_BASE") F(Calc_IVVT_HPWM_Freq, "CALC_IVVT_HPWM_FREQ")
FP(Calc_IVVT_PWM_Freq, "CALC_IVVT_PWM_FREQ") FP(Calc_IVVT_PWM_Freq_2, "CALC_IVVT_PWM_FREQ_2")
F(Calc_RBM_CamDif_IVVT, "CALC_RBM_CAMDIF_IVVT") F(Calc_TMag_IVVT, "CALC_TMAG_IVVT")
F(Calc_TMag_IVVT_Slv, "CALC_TMAG_IVVT_SLV") F(Calc_fac_vvt_1, "CALC_FAC_VVT_1")
FP(Ctl_IVVT_OCV_PWM, "CTL_IVVT_OCV_PWM") FP(Diag_DTC_dd610, "DIAG_DTC_DD610")
F(Diag_IVVT_CamDif_Inci, "DIAG_IVVT_CAMDIF_INCI") F(Diag_IVVT_Elec_Slv, "DIAG_IVVT_ELEC_SLV")
F(Diag_IVVT_Mec_Eval, "DIAG_IVVT_MEC_EVAL") F(Diag_IVVT_ShortTrip, "DIAG_IVVT_SHORTTRIP")
F(IVVT_CamAd_State, "IVVT_CAMAD_STATE") FP(IVVT_CamMeas_Dispatch, "IVVT_CAMMEAS_DISPATCH")
F(IVVT_MesStep_a, "IVVT_MESSTEP_A") F(IVVT_MesStep_b, "IVVT_MESSTEP_B") F(IVVT_MesStep_c, "IVVT_MESSTEP_C")
F(IVVT_MesStep_d, "IVVT_MESSTEP_D") F(IVVT_MesStep_e, "IVVT_MESSTEP_E") F(IVVT_OCV_CleanSlv, "IVVT_OCV_CLEANSLV")
FP(IVVT_OCV_Meas_1, "IVVT_OCV_MEAS_1") FP(IVVT_OCV_Meas_2, "IVVT_OCV_MEAS_2")
F(IVVT_Set_Inhibit, "IVVT_SET_INHIBIT") F(IVVT_Set_RamPtr_1, "IVVT_SET_RAMPTR_1")
F(IVVT_Set_RamPtr_2, "IVVT_SET_RAMPTR_2") F(IVVT_Set_RamPtr_3, "IVVT_SET_RAMPTR_3")
FP(IVVT_Set_RamPtrs, "IVVT_SET_RAMPTRS") F(IVVT_State_Transition, "IVVT_STATE_TRANSITION")
FP(Nop_aef6c, "NOP_AEF6C") F(Nop_b4872, "NOP_B4872") F(Nop_c1650, "NOP_C1650") F(Nop_c1652, "NOP_C1652")
F(Reset_sVar1_874, "RESET_SVAR1_874") F(Reset_state_ivvt_4c0, "RESET_STATE_IVVT_4C0")
F(Reset_uVar1_4a2, "RESET_UVAR1_4A2") F(Set_IVVT_PWM_State, "SET_IVVT_PWM_STATE")
FP(Set_Idx_Cam_Ad, "SET_IDX_CAM_AD") F(Set_cam_dif_int_save_ivvt_in_1_07e, "SET_CAM_DIF_INT_SAVE_IVVT_IN_1_07E")
F(Set_ctr_cyc_cle_slv_ivvt_f22, "SET_CTR_CYC_CLE_SLV_IVVT_F22")
F(Set_lv_cam_ad_avl_nvmy_ivvt, "SET_LV_CAM_AD_AVL_NVMY_IVVT") F(Snapshot_MAF_IVVT, "SNAPSHOT_MAF_IVVT")
#undef F
#undef FP

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define inhibited (ivvt_in_1_struct_ivvt_lv_inh_ivvt != 0)
#define cam_m ZS_U16(p_ivvt_cam_m)
#define cam_s ZS_U16(p_ivvt_cam_s)
#define rev ZS_U8(ctr_rev_clc_ivvt)
#define dly ZS_U16(t_dly_mes_ivvt)
#define wr ZS_U8(tq_mid_wr)
#define rd ZS_U8(tq_mid_rd)
#define HIST ((unsigned char *)0xF64EU)    /* 32 entries */

/* the intake cam's structures for the workers */
static void cams(void)
{
    cam_s = 0xCBCA;
    cam_m = 0xCADA;
}

void IVVT_Task_Group_1(void)
{
    IVVT_Set_Inhibit();
    Calc_TMag_IVVT();
    Diag_IVVT_CamDif_Inci();
    Set_ctr_cyc_cle_slv_ivvt_f22();
    Calc_Cam_Sp_Add();
    Calc_Cam_Sp_Clc();
    if (inhibited)
        return;
    cams();
    IVVT_MesStep_d();
    IVVT_MesStep_c();
    IVVT_MesStep_a();
    Nop_aef6c(0x4574);
    Calc_IVVT_PWM_Freq(0x45B4);
    IVVT_Set_RamPtr_2();
    Set_Idx_Cam_Ad(0x4778);
    IVVT_Set_RamPtr_3();
}

void IVVT_CamSp_Group(void)
{
    Reset_uVar1_4a2();
    Nop_b4872();
    Calc_IVVT_CamSp_Add();
}

void IVVT_Reset_CamSp(void)
{
    rev = 0;
    dly = 0;
    Reset_state_ivvt_4c0();
    Calc_IVVT_CamSp_Clc_2();
    if (inhibited)
        return;
    cams();
    IVVT_MesStep_e();
    Set_IVVT_PWM_State();
    IVVT_MesStep_b();
    Reset_sVar1_874();
}

void IVVT_Save_CamDif(void)
{
    if (!inhibited) {
        cams();
        IVVT_Set_RamPtr_1();
        IVVT_Set_RamPtrs(0x4778);
    }
    Set_cam_dif_int_save_ivvt_in_1_07e();
}

void IVVT_Task_Group_2(void)
{
    Calc_IVVT_CamSp_Fac();
    Calc_IVVT_HPWM_Base();
    Calc_TMag_IVVT_Slv();
    Nop_c1652();
    Calc_RBM_CamDif_IVVT();
}

void IVVT_MesStep_Tick(void)
{
    dly++;
    IVVT_OCV_CleanSlv();
    if (inhibited)
        return;
    cams();
    Calc_IVVT_HPWM_Freq();
}

void IVVT_Diag_Group(void)
{
    Diag_IVVT_Mec_Eval();
    Diag_IVVT_Elec_Slv();
    Nop_c1650();
    if (inhibited)
        return;
    cam_m = 0xCADA;
    Diag_DTC_dd610(0x4794);
    cam_s = 0xCBCA;
    Calc_IVVT_PWM_Freq_2(0x45B4);
}

/* every so many revolutions (over the speed) the cam adaptation may be
   saved (lv_cam_ad_avl_nvmy_ivvt bit 4) and the set point chain runs */
void IVVT_Rev_Clc_Tick(void)
{
    rev++;
    if ((unsigned char)Get_Byte_2D_Table_DWord_YByte(IP2D(0x4A12), n_32) <= rev) {
        _putbit(1, lv_cam_ad_avl_nvmy_ivvt, 4);
        rev = 0;
    } else {
        _putbit(0, lv_cam_ad_avl_nvmy_ivvt, 4);
    }
    if (TST(lv_cam_ad_avl_nvmy_ivvt, 4))
        Snapshot_MAF_IVVT();
    IVVT_State_Transition();
    if (TST(lv_cam_ad_avl_nvmy_ivvt, 4)) {
        Calc_Cam_Sp_AFL();
        Calc_Cam_Sp_Add_2();
        Calc_Cam_Sp_Ctl();
        Calc_IVVT_Delay();
        Calc_Cam_Dif();
    }
    Diag_IVVT_ShortTrip();
    if (!inhibited) {
        cams();
        IVVT_CamMeas_Dispatch(0x4794);
    }
    if (ZS_U16(state_ivvt) == 3 && TST(lv_diag_trip_avl_ivvt, 15)) {
        HIST[wr] = 0x42;
        wr = (wr + 1) & 0x1F;
        if (wr == rd) {
            _putbit(1, sched_flags, 2);
            rd = (rd + 1) & 0x1F;
        }
    }
}

void IVVT_MesStep_Start(void)
{
    if (inhibited)
        return;
    cams();
    Calc_IVVT_CamAd_Pos(0x4778);
    Set_lv_cam_ad_avl_nvmy_ivvt();
    Ctl_IVVT_OCV_PWM(0x4588);
    Calc_IVVT_CamAd_Hold(0x454C);
    Calc_IVVT_HPWM_Adapt(0x4574);
    IVVT_CamAd_State();
    IVVT_OCV_Meas_2(0x45B4);
    Calc_fac_vvt_1();
    if (lc_ena_dly_mes_clc_ivvt != 0)
        IVVT_OCV_Meas_1(0x45B0);
}
