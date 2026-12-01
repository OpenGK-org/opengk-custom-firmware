/*
 * Start-up task steps: CAN init with the torque-history ring entry, and
 * the initialisations at ignition on (Set_Out_FuelReq_3). Replaces
 * hi_req.a66. Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void CAN_Init_Task(void) __asm__("CAN_INIT_TASK");
void Set_Out_FuelReq_3(void) __asm__("SET_OUT_FUELREQ_3");

#define F(name, label) void name(void) __asm__(label);
F(Acq_TIA_TCO_Inputs, "ACQ_TIA_TCO_INPUTS") F(Acq_TOIL, "ACQ_TOIL") F(CAN1_Init, "CAN1_INIT")
F(Calc_ACP_State, "CALC_ACP_STATE") F(Calc_Cat_Diag_Inhibit, "CALC_CAT_DIAG_INHIBIT")
F(Calc_Cyl_InjPhase, "CALC_CYL_INJPHASE") F(Calc_ER_Seg_Ad, "CALC_ER_SEG_AD")
F(Calc_Fac_WF_VO_Fdout_B95A, "CALC_FAC_WF_VO_FDOUT_B95A") F(Calc_IGA_Av, "CALC_IGA_AV")
F(Calc_IGA_ST_FF28, "CALC_IGA_ST_FF28") F(Calc_IGC_Dur_Fault, "CALC_IGC_DUR_FAULT")
F(Calc_MTV_Ctr, "CALC_MTV_CTR") F(Calc_TD_Dwell_Base, "CALC_TD_DWELL_BASE")
F(Calc_TPS_ErrSubst, "CALC_TPS_ERRSUBST") F(Calc_WallFilm_Seg, "CALC_WALLFILM_SEG")
F(Calc_tam_min_diagcp, "CALC_TAM_MIN_DIAGCP") F(CanPurge_Deac_State, "CANPURGE_DEAC_STATE")
F(CanPurge_Set_TState, "CANPURGE_SET_TSTATE") F(Clamp_IGC_Dur_Min, "CLAMP_IGC_DUR_MIN")
F(Clamp_IGC_Dur_Min_2, "CLAMP_IGC_DUR_MIN_2") F(ClrBits_lv_er_carb_b4_c7c, "CLRBITS_LV_ER_CARB_B4_C7C")
F(Diag_Cam_N_Max_d194, "DIAG_CAM_N_MAX_D194") F(Diag_DTC_dd108, "DIAG_DTC_DD108")
F(Diag_IVVT_Trip_d62c, "DIAG_IVVT_TRIP_D62C") F(Diag_MAF_TPS_Ratio_d1be, "DIAG_MAF_TPS_RATIO_D1BE")
F(Diag_VS_Purge_Cond, "DIAG_VS_PURGE_COND") F(IVVT_Task_Group_1, "IVVT_TASK_GROUP_1")
F(Init_Fault_Table_1, "INIT_FAULT_TABLE_1") F(Init_Fault_Table_2, "INIT_FAULT_TABLE_2")
F(Init_GearRatio, "INIT_GEARRATIO") F(Init_IGA_Dif_Min_Ext, "INIT_IGA_DIF_MIN_EXT")
F(Init_ISC_State, "INIT_ISC_STATE") F(Init_Misfire_Counters, "INIT_MISFIRE_COUNTERS")
F(Init_N_SP_IS, "INIT_N_SP_IS") F(Init_TQ_Lamb_Defaults, "INIT_TQ_LAMB_DEFAULTS")
F(KWP_Init_Resp, "KWP_INIT_RESP") F(NVM_Restore_s632, "NVM_RESTORE_S632")
F(Reset_Dc2b4_028, "RESET_DC2B4_028") F(Reset_Df380_408, "RESET_DF380_408")
F(Reset_Df7e6_57e, "RESET_DF7E6_57E") F(Reset_Dfd62_830, "RESET_DFD62_830")
F(Reset_Dfd62_8ca, "RESET_DFD62_8CA") F(Reset_Eff_Lamb, "RESET_EFF_LAMB")
F(Reset_Eff_SCC, "RESET_EFF_SCC") F(Reset_LS_State_Group_3, "RESET_LS_STATE_GROUP_3")
F(Reset_RBM_Full, "RESET_RBM_FULL") F(Reset_eff_vol_slop_540, "RESET_EFF_VOL_SLOP_540")
F(Reset_fac_ch_red_fd6, "RESET_FAC_CH_RED_FD6") F(Reset_iga_min_teg_6dc, "RESET_IGA_MIN_TEG_6DC")
F(Reset_ign_mpl_crk_max_c7e, "RESET_IGN_MPL_CRK_MAX_C7E") F(Reset_state_cfa_is_92a, "RESET_STATE_CFA_IS_92A")
F(Reset_sum_maf_tps_plaus_diag_2_9f0, "RESET_SUM_MAF_TPS_PLAUS_DIAG_2_9F0")
F(Reset_t_acc_fast_862, "RESET_T_ACC_FAST_862") F(Reset_toil_mes_max_diag_fca, "RESET_TOIL_MES_MAX_DIAG_FCA")
F(Reset_tq_conv_036, "RESET_TQ_CONV_036") F(Reset_tqi_gs_slow_dec_196, "RESET_TQI_GS_SLOW_DEC_196")
F(Reset_tqi_req_slow_2d6, "RESET_TQI_REQ_SLOW_2D6") F(Set_TQI_N_Max, "SET_TQI_N_MAX")
F(Set_eff_tot_bas_21e, "SET_EFF_TOT_BAS_21E") F(Set_iga_bas_amp_cor_73a, "SET_IGA_BAS_AMP_COR_73A")
F(Set_iga_bas_cor_a10, "SET_IGA_BAS_COR_A10") F(Set_iga_ref_cor_f66, "SET_IGA_REF_COR_F66")
F(Set_iga_sp_e36, "SET_IGA_SP_E36") F(Set_lv_cps_err, "SET_LV_CPS_ERR")
F(Set_lv_maf_puls, "SET_LV_MAF_PULS") F(Set_tqi_av_ems_7dc, "SET_TQI_AV_EMS_7DC")
F(Tail_f0b28ec_99e, "TAIL_F0B28EC_99E") F(Tail_f0c5ec6_f48, "TAIL_F0C5EC6_F48")
#undef F

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define wr ZS_U8(tq_hi_wr)
#define rd ZS_U8(tq_hi_rd)
#define HIST ((unsigned char *)0xF62EU)    /* 32 entries */

/* the torque-history entry 0EH; a full ring drops its oldest (sched_flags
   bit 1 says so) */
void CAN_Init_Task(void)
{
    if (TST(lv_conf_mis, 9))
        CAN1_Init();
    KWP_Init_Resp();
    if (ZS_U8(lv_sched_diag_inh) & 1)
        return;
    HIST[wr] = 0x0E;
    wr = (wr + 1) & 0x1F;
    if (wr == rd) {
        _putbit(1, sched_flags, 1);
        rd = (rd + 1) & 0x1F;
    }
}

void Set_Out_FuelReq_3(void)
{
    Reset_Df7e6_57e();
    Acq_TIA_TCO_Inputs();
    Diag_Cam_N_Max_d194();
    Init_N_SP_IS();
    Calc_tam_min_diagcp();
    Set_lv_maf_puls();
    Reset_eff_vol_slop_540();
    NVM_Restore_s632();
    Diag_VS_Purge_Cond();
    Reset_LS_State_Group_3();
    Set_lv_cps_err();
    CanPurge_Deac_State();
    CanPurge_Set_TState();
    Tail_f0b28ec_99e();
    Calc_Cat_Diag_Inhibit();
    Reset_ign_mpl_crk_max_c7e();
    Calc_IGA_ST_FF28();
    Calc_IGA_Av();
    Set_iga_sp_e36();
    Set_iga_bas_amp_cor_73a();
    Set_iga_ref_cor_f66();
    Set_iga_bas_cor_a10();
    Calc_TD_Dwell_Base();
    Reset_iga_min_teg_6dc();
    Init_IGA_Dif_Min_Ext();
    Set_TQI_N_Max();
    Init_ISC_State();
    Calc_Cyl_InjPhase();
    Init_TQ_Lamb_Defaults();
    Reset_Eff_SCC();
    Set_eff_tot_bas_21e();
    Reset_Eff_Lamb();
    Reset_tqi_gs_slow_dec_196();
    Reset_tqi_req_slow_2d6();
    Reset_t_acc_fast_862();
    Reset_fac_ch_red_fd6();
    Set_tqi_av_ems_7dc();
    Reset_tq_conv_036();
    if (TST(lv_conf_mis, 2)) {
        Calc_ER_Seg_Ad();
        Init_Misfire_Counters();
        ClrBits_lv_er_carb_b4_c7c();
    }
    ZS_U8(lv_iga_c2e5) = 0x14;
    Tail_f0c5ec6_f48();
    Calc_TPS_ErrSubst();
    Calc_Fac_WF_VO_Fdout_B95A();
    Calc_WallFilm_Seg();
    ZS_U16(crank_tim_13) = 0x168;
    ZS_U16(g_f968) = 1;
    Reset_state_cfa_is_92a();
    Reset_Df380_408();
    Reset_Dfd62_8ca();
    Reset_Dfd62_830();
    Init_Fault_Table_1();
    Init_Fault_Table_2();
    Clamp_IGC_Dur_Min();
    Clamp_IGC_Dur_Min_2();
    if (ZS_U8(dbc_rly_efp) <= 2)
        ZS_U8(dbc_rly_efp) = 2;
    Reset_Dc2b4_028();
    Calc_IGC_Dur_Fault();
    Calc_MTV_Ctr();
    Acq_TOIL();
    Reset_toil_mes_max_diag_fca();
    IVVT_Task_Group_1();
    Diag_IVVT_Trip_d62c();
    Reset_sum_maf_tps_plaus_diag_2_9f0();
    Init_GearRatio();
    Calc_ACP_State();
    Reset_RBM_Full();
    Diag_DTC_dd108();
    ZS_U8(state_fuel_req) &= 0xFE;
    if (ZS_U8(state_fuel_req) == 0) {
        _putbit(1, state_out_fault, 13);
        if (!TST(state_out_req, 4))
            _putbit(1, state_out_diag, 13);
    } else {
        _putbit(0, state_out_fault, 13);
        if (!TST(state_out_req, 4))
            _putbit(0, state_out_diag, 13);
    }
    ZS_U16(sw_timer_b) = c_t_efp_igk;
    Diag_MAF_TPS_Ratio_d1be();
}
