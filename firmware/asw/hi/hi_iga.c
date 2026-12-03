/*
 * The scheduler's task bodies of the high, middle and segment levels
 * (calls of the routines in their order, with a few counters and flags of
 * their own: the alternating calls by lv_iga_dif_max_er bits 7-10, the
 * A/C step every fourth call, the torque converter's every other one, the
 * power-up cut's hysteresis count, the CPU load maximum, the purge
 * diagnosis' part-load timer) and the list of the tasks a segment queues
 * (Build_DAQ_SignalList: the 32-entry rings at 0F62EH (high) and 0F64EH
 * (middle); a full ring drops its oldest entry and sets sched_flags bit 1
 * or 2). Replaces hi_iga.a66. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Build_DAQ_SignalList(void) __asm__("BUILD_DAQ_SIGNALLIST");
void Task_TI_Reset(void) __asm__("TASK_TI_RESET");
void Calc_CDN_Diag_MAF_Cond(void) __asm__("CALC_CDN_DIAG_MAF_COND");
void Task_COP_IGA_TI(void) __asm__("TASK_COP_IGA_TI");
void Set_lv_iga_dif_max_er(void) __asm__("SET_LV_IGA_DIF_MAX_ER");
void Task_Idle_Gear(void) __asm__("TASK_IDLE_GEAR");
void Set_lv_iga_dif_max_er_d62d(void) __asm__("SET_LV_IGA_DIF_MAX_ER_D62D");
void Set_lv_iga_dif_max_er_d62f(void) __asm__("SET_LV_IGA_DIF_MAX_ER_D62F");
void Task_TQI_Coord(void) __asm__("TASK_TQI_COORD");
void Task_TQ_Control(void) __asm__("TASK_TQ_CONTROL");
void Task_AirPath_ISA(void) __asm__("TASK_AIRPATH_ISA");
void Task_TqConverter(void) __asm__("TASK_TQCONVERTER");
void Calc_CPU_Load(void) __asm__("CALC_CPU_LOAD");
void Task_SpeedLimit_Loss(void) __asm__("TASK_SPEEDLIMIT_LOSS");

void Check_N_Window(unsigned p) __asm__("CHECK_N_WINDOW");
#define X(n, s) void n(void) __asm__(s);
X(AcComp_AccIn_Ctl, "ACCOMP_ACCIN_CTL")
X(AcComp_PressureCutoff, "ACCOMP_PRESSURECUTOFF")
X(Acq_Cam_Raw, "ACQ_CAM_RAW")
X(Acq_MAF_Mes, "ACQ_MAF_MES")
X(Acq_TPS, "ACQ_TPS")
X(Calc_ACP, "CALC_ACP")
X(Calc_AMP_Pred, "CALC_AMP_PRED")
X(Calc_AR_Red_Avl, "CALC_AR_RED_AVL")
X(Calc_AR_Red_Bas_Thr, "CALC_AR_RED_BAS_THR")
X(Calc_Act_AJ, "CALC_ACT_AJ")
X(Calc_AirPath_Sp, "CALC_AIRPATH_SP")
X(Calc_AntiJerk_Filt, "CALC_ANTIJERK_FILT")
X(Calc_COP_IGA_TI, "CALC_COP_IGA_TI")
X(Calc_Cat_Diag_Inhibit_2, "CALC_CAT_DIAG_INHIBIT_2")
X(Calc_EFF_IGA, "CALC_EFF_IGA")
X(Calc_ER_Std, "CALC_ER_STD")
X(Calc_Eff_Lamb, "CALC_EFF_LAMB")
X(Calc_Eff_SCC_Pattern, "CALC_EFF_SCC_PATTERN")
X(Calc_Eff_SCC_Upd, "CALC_EFF_SCC_UPD")
X(Calc_FacTqReqClu_Hys, "CALC_FACTQREQCLU_HYS")
X(Calc_Fac_CH_Red, "CALC_FAC_CH_RED")
X(Calc_Fac_TQ_Req, "CALC_FAC_TQ_REQ")
X(Calc_Fac_TQ_Req_TPS, "CALC_FAC_TQ_REQ_TPS")
X(Calc_FuelFlow_Add_CP, "CALC_FUELFLOW_ADD_CP")
X(Calc_GS_Act_Delay, "CALC_GS_ACT_DELAY")
X(Calc_IGA_Tra_Knk, "CALC_IGA_TRA_KNK")
X(Calc_ISA_CatHeat, "CALC_ISA_CATHEAT")
X(Calc_ISA_Opening_Start, "CALC_ISA_OPENING_START")
X(Calc_ISA_PWL_State, "CALC_ISA_PWL_STATE")
X(Calc_Inh_IGC, "CALC_INH_IGC")
X(Calc_Inj_Pattern, "CALC_INJ_PATTERN")
X(Calc_Knk_Ad_Ast, "CALC_KNK_AD_AST")
X(Calc_MAF_Alti_Cor, "CALC_MAF_ALTI_COR")
X(Calc_MAF_Dif_CH_Cond, "CALC_MAF_DIF_CH_COND")
X(Calc_MAF_HB, "CALC_MAF_HB")
X(Calc_MAF_TQI_Ref, "CALC_MAF_TQI_REF")
X(Calc_MAF_Variables, "CALC_MAF_VARIABLES")
X(Calc_Mis_FadeOut_TPS, "CALC_MIS_FADEOUT_TPS")
X(Calc_N_DIF, "CALC_N_DIF")
X(Calc_N_PRED_MAX_LIM, "CALC_N_PRED_MAX_LIM")
X(Calc_N_SP_IS_Cor, "CALC_N_SP_IS_COR")
X(Calc_N_SP_IS_MAX, "CALC_N_SP_IS_MAX")
X(Calc_N_SP_IS_Sel, "CALC_N_SP_IS_SEL")
X(Calc_PL_State_FromVS, "CALC_PL_STATE_FROMVS")
X(Calc_RBM_State, "CALC_RBM_STATE")
X(Calc_Ratio_TQI_Bas_Stnd, "CALC_RATIO_TQI_BAS_STND")
X(Calc_Seg_Timing, "CALC_SEG_TIMING")
X(Calc_TI_ADD_DLY_VB, "CALC_TI_ADD_DLY_VB")
X(Calc_TI_CatHeat, "CALC_TI_CATHEAT")
X(Calc_TI_Cor_IVVT, "CALC_TI_COR_IVVT")
X(Calc_TI_St_Rest, "CALC_TI_ST_REST")
X(Calc_TPS_Av, "CALC_TPS_AV")
X(Calc_TPS_GRD_SAM, "CALC_TPS_GRD_SAM")
X(Calc_TPS_PWM, "CALC_TPS_PWM")
X(Calc_TPS_Seg, "CALC_TPS_SEG")
X(Calc_TQE, "CALC_TQE")
X(Calc_TQI_ASR_FAST, "CALC_TQI_ASR_FAST")
X(Calc_TQI_AV_EMS, "CALC_TQI_AV_EMS")
X(Calc_TQI_GS_FAST_DEC, "CALC_TQI_GS_FAST_DEC")
X(Calc_TQI_MSR, "CALC_TQI_MSR")
X(Calc_TQI_Max, "CALC_TQI_MAX")
X(Calc_TQI_Min_Pu, "CALC_TQI_MIN_PU")
X(Calc_TQI_Ref_Bas, "CALC_TQI_REF_BAS")
X(Calc_TQI_Req_Driv, "CALC_TQI_REQ_DRIV")
X(Calc_TQI_Req_MinMax, "CALC_TQI_REQ_MINMAX")
X(Calc_TQI_Sp, "CALC_TQI_SP")
X(Calc_TQ_ADD_CP, "CALC_TQ_ADD_CP")
X(Calc_TQ_Add_CH, "CALC_TQ_ADD_CH")
X(Calc_TQ_Add_Coord, "CALC_TQ_ADD_COORD")
X(Calc_TQ_Add_IS_Pred, "CALC_TQ_ADD_IS_PRED")
X(Calc_TQ_Add_Tra, "CALC_TQ_ADD_TRA")
X(Calc_TQ_DIF_IS_AD, "CALC_TQ_DIF_IS_AD")
X(Calc_TQ_DIF_I_IS, "CALC_TQ_DIF_I_IS")
X(Calc_TQ_DIF_P_D_IS, "CALC_TQ_DIF_P_D_IS")
X(Calc_TQ_FR_St, "CALC_TQ_FR_ST")
X(Calc_TQ_Loss, "CALC_TQ_LOSS")
X(Calc_TQ_Loss_Acc, "CALC_TQ_LOSS_ACC")
X(Calc_TQ_Loss_ECF, "CALC_TQ_LOSS_ECF")
X(Calc_TQ_Loss_Sum, "CALC_TQ_LOSS_SUM")
X(Calc_TQ_Min_Clu, "CALC_TQ_MIN_CLU")
X(Calc_TQ_Req_Clu, "CALC_TQ_REQ_CLU")
X(Calc_TQ_Req_Tra, "CALC_TQ_REQ_TRA")
X(Calc_TQ_St, "CALC_TQ_ST")
X(Calc_TqConverter, "CALC_TQCONVERTER")
X(Calc_VS_ConfLearn, "CALC_VS_CONFLEARN")
X(Calc_VS_RR, "CALC_VS_RR")
X(Calc_VS_STATE_CFA, "CALC_VS_STATE_CFA")
X(Calc_maf_sp, "CALC_MAF_SP")
X(Calc_maf_sp_hb, "CALC_MAF_SP_HB")
X(Calc_prs_ex_c47b, "CALC_PRS_EX_C47B")
X(Calc_t_pu, "CALC_T_PU")
X(CanPurge_Set_Close, "CANPURGE_SET_CLOSE")
X(CanPurge_Set_Close_2, "CANPURGE_SET_CLOSE_2")
X(Clamp_IGC_Dur_Min, "CLAMP_IGC_DUR_MIN")
X(DTC_Capture_FreezeFrame, "DTC_CAPTURE_FREEZEFRAME")
X(Dec_Dc346_SegCtr, "DEC_DC346_SEGCTR")
X(Dec_Dc3b8, "DEC_DC3B8")
X(Dec_IGA_Knk_Diag_Dly, "DEC_IGA_KNK_DIAG_DLY")
X(Diag_ACP_Sensor, "DIAG_ACP_SENSOR")
X(Diag_CAN_BusOff, "DIAG_CAN_BUSOFF")
X(Diag_DTC_dd426, "DIAG_DTC_DD426")
X(Diag_IGC_Dur, "DIAG_IGC_DUR")
X(Diag_MAF_Dif_CH, "DIAG_MAF_DIF_CH")
X(Diag_MAF_Sensor, "DIAG_MAF_SENSOR")
X(DriveTrain_Engaged, "DRIVETRAIN_ENGAGED")
X(EngSpeedLimit_Coord, "ENGSPEEDLIMIT_COORD")
X(GearRatio_Detect, "GEARRATIO_DETECT")
X(IVVT_Diag_Group, "IVVT_DIAG_GROUP")
X(IVVT_MesStep_Tick, "IVVT_MESSTEP_TICK")
X(IdleSpeedAdapt_Cond, "IDLESPEEDADAPT_COND")
X(Nop_c4080, "NOP_C4080")
X(Reset_Df748_14e, "RESET_DF748_14E")
X(Reset_lv_crk_tooth_err_ece, "RESET_LV_CRK_TOOTH_ERR_ECE")
X(Reset_pv_av_h_9d8, "RESET_PV_AV_H_9D8")
X(Reset_uVar1_89c, "RESET_UVAR1_89C")
X(SeqFuelCut_CylSel, "SEQFUELCUT_CYLSEL")
X(Set_lv_diag_trip_avl_ivvt, "SET_LV_DIAG_TRIP_AVL_IVVT")
X(Set_lv_er_carb_b4, "SET_LV_ER_CARB_B4")
X(Set_lv_inh_fsd_cp, "SET_LV_INH_FSD_CP")
X(Set_lv_n_max_isa_err_c903, "SET_LV_N_MAX_ISA_ERR_C903")
X(Set_state_iv, "SET_STATE_IV")
#undef X

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define cdn lv_cdn_diag_maf_dif_ch_int
#define er lv_iga_dif_max_er
#define B(n) ZS_U8(n)
#define W(n) ZS_U16(n)

/* a task id into the high ring (sched_flags bit 1 when full) */
static void push_hi(unsigned char id)
{
    ((unsigned char *)0xF62E)[B(tq_hi_wr)] = id;
    B(tq_hi_wr) = (B(tq_hi_wr) + 1) & 0x1F;
    if (B(tq_hi_wr) == B(tq_hi_rd)) {
        _putbit(1, sched_flags, 1);
        B(tq_hi_rd) = (B(tq_hi_rd) + 1) & 0x1F;
    }
}

/* the middle ring (bit 2) */
static void push_mid(unsigned char id)
{
    ((unsigned char *)0xF64E)[B(tq_mid_wr)] = id;
    B(tq_mid_wr) = (B(tq_mid_wr) + 1) & 0x1F;
    if (B(tq_mid_wr) == B(tq_mid_rd)) {
        _putbit(1, sched_flags, 2);
        B(tq_mid_rd) = (B(tq_mid_rd) + 1) & 0x1F;
    }
}

void Build_DAQ_SignalList(void)
{
    if (TST(cdn, 11) && !TST(sched_flags2, 15))
        push_hi(0x1C);
    push_hi(0x00);
    push_hi(0x2F);
    if (TST(lv_conf_mis, 2))
        push_hi(0x31);
    push_hi(0x1F);
    push_hi(0x20);
    push_hi(0x21);
    if (!TST(cdn, 11))
        push_hi(0x1D);
    push_hi(0x1E);
    push_hi(0x22);
    push_hi(0x27);
    if (B(idx_knk_load_zone) == 0 || B(idx_knk_load_zone) == 2)
        push_hi(0x2B);
    if (B(idx_knk_load_zone) == 1)
        push_mid(0x01);
    if (B(idx_knk_load_zone) == 1 || B(idx_knk_load_zone) == 3) {
        Acq_Cam_Raw();
        push_mid(0x41);
        push_mid(0x42);
    }
}

void Task_TI_Reset(void)
{
    Nop_c4080();
    Calc_TI_St_Rest();
    Reset_lv_crk_tooth_err_ece();
}

void Calc_CDN_Diag_MAF_Cond(void)
{
    if (!TST(cdn, 11)) {
        Calc_Inh_IGC();
        Calc_Seg_Timing();
        eng_state_marker = 0;
        _putbit(TST(lv_iga_tra_knk, 1), lv_pl, 3);
        Calc_TPS_Seg();
        if (TST(lv_err_tps_det, 1)) {           /* a new throttle segment value */
            Calc_TPS_GRD_SAM();
            _putbit(n_32 < c_n_max_inf && c_n_grd_min > n_grd && TST(lv_ct, 0), cdn, 15);
            Calc_MAF_Dif_CH_Cond();
            _putbit(0, lv_err_tps_det, 1);
        }
        Acq_MAF_Mes();
        Diag_MAF_Sensor();
        Calc_MAF_Variables();
        Calc_MAF_HB();
        if (!TST(lv_pl, 2) && W(cycnr_hys_pu) != 0 && --W(cycnr_hys_pu) == 0)
            B(n_hys_pu) = c_n_hys_min_puc;
        Check_N_Window(0xD672);
        Calc_IGA_Tra_Knk();
        SeqFuelCut_CylSel();
        Calc_Inj_Pattern();
        Set_state_iv();
        Calc_Eff_SCC_Upd();
        Calc_TI_CatHeat();
        Calc_TI_Cor_IVVT();
        Calc_ER_Std();
    }
    Dec_Dc346_SegCtr();
    Diag_MAF_Dif_CH();
}

void Task_COP_IGA_TI(void)
{
    if (!TST(cdn, 11))
        Calc_COP_IGA_TI();
}

void Set_lv_iga_dif_max_er(void)
{
    _putbit(!TST(er, 7), er, 7);
    Calc_TI_ADD_DLY_VB();
    if (!TST(can_fd58, 11))
        Clamp_IGC_Dur_Min();
    if (vb < c_vb_min_obd1 && B(dbc_rly_efp) <= 2)
        B(dbc_rly_efp) = 2;
    Acq_TPS();
    Calc_TPS_Av();
    if (TST(er, 7))
        Calc_AR_Red_Bas_Thr();
    Calc_VS_ConfLearn();
    Calc_AMP_Pred();
    Calc_Cat_Diag_Inhibit_2();
    if (TST(lv_conf_mis, 2) && (conf_vs == 1 || conf_vs == 2))
        Calc_VS_RR();
    if (B(lv_iga_f4c8) == 0) {                  /* every fourth call */
        AcComp_AccIn_Ctl();
        AcComp_PressureCutoff();
        Calc_VS_STATE_CFA();
        B(lv_iga_f4c8) = 3;
    } else {
        B(lv_iga_f4c8)--;
    }
    Calc_GS_Act_Delay();
    IVVT_MesStep_Tick();
    Calc_TPS_PWM();
    Diag_CAN_BusOff();
    Calc_t_pu();
    if (TST(lv_conf_mis, 2))
        Calc_Mis_FadeOut_TPS();
}

void Task_Idle_Gear(void)
{
    Calc_N_SP_IS_Sel();
    Calc_N_SP_IS_Cor();
    Calc_N_DIF();
    Reset_pv_av_h_9d8();
    GearRatio_Detect();
    DriveTrain_Engaged();
    Calc_TQ_Min_Clu();
}

void Set_lv_iga_dif_max_er_d62d(void)
{
    _putbit(!TST(er, 8), er, 8);
    if (TST(er, 8)) {                           /* every other call */
        Calc_AR_Red_Avl();
        Reset_uVar1_89c();
        Calc_TQI_Max();
        Calc_Fac_TQ_Req_TPS();
        Calc_Fac_TQ_Req();
        Calc_TQ_Loss();
    }
    Calc_N_SP_IS_MAX();
    Calc_TQ_Add_IS_Pred();
    Calc_TQ_ADD_CP();
}

void Set_lv_iga_dif_max_er_d62f(void)
{
    _putbit(!TST(er, 9), er, 9);
    Reset_Df748_14e();
    Calc_TQ_St();
    Calc_N_PRED_MAX_LIM();
    Calc_TQ_Loss_Acc();
    Calc_TQ_Loss_Sum();
    Calc_TQ_Req_Clu();
    if (TST(er, 9)) {                           /* every fourth call */
        _putbit(!TST(er, 10), er, 10);
        if (TST(er, 10))
            Calc_FacTqReqClu_Hys();
    }
    Calc_TQ_Req_Tra();
    Calc_TQI_Req_Driv();
    Calc_TQ_Add_Tra();
}

void Task_TQI_Coord(void)
{
    Calc_TQI_Ref_Bas();
    Calc_TQ_Add_Coord();
    Calc_TQI_GS_FAST_DEC();
    Calc_TQI_ASR_FAST();
    Calc_TQI_MSR();
    Calc_TQI_Req_MinMax();
}

void Task_TQ_Control(void)
{
    Calc_TQ_DIF_P_D_IS();
    Calc_Act_AJ();
    Calc_AntiJerk_Filt();
    Calc_TQI_Sp();
    Calc_Eff_Lamb();
    Calc_Eff_SCC_Pattern();
    Calc_maf_sp();
    Calc_MAF_TQI_Ref();
    Calc_EFF_IGA();
    Calc_TQE();
    Calc_TQI_AV_EMS();
    Calc_maf_sp_hb();
}

void Task_AirPath_ISA(void)
{
    Calc_AirPath_Sp();
    Calc_ISA_Opening_Start();
    Diag_DTC_dd426();
    Calc_ISA_PWL_State();
    Calc_ISA_CatHeat();
}

void Task_TqConverter(void)
{
    if (B(g_f4c9) & 1) {                        /* every other call */
        Calc_TqConverter();
        Calc_TQ_DIF_I_IS();
        Calc_FuelFlow_Add_CP();
        if ((B(g_f4c9) & 3) == 3)
            Calc_TQI_Min_Pu();
    }
    B(g_f4c9)++;
}

void Calc_CPU_Load(void)
{
    if (crc_status & 0x0842) {                  /* the checksum running: start again */
        cpu_load_max_word = 0;
        B(g_f4ca) = 0x1E;
    } else if (B(g_f4ca) != 0) {
        B(g_f4ca)--;
    } else if (cpu_load > cpu_load_max_word) {
        cpu_load_max_word = cpu_load;
    }
    Set_lv_diag_trip_avl_ivvt();
    Calc_MAF_Alti_Cor();
    Diag_IGC_Dur();
    CanPurge_Set_Close_2();
    Set_lv_inh_fsd_cp();
    if (conf_diagcp != 0 && TST(lv_pl, 0) && !TST(lv_err_tps_det, 2) && (cp_state == 4 || cp_state == 5) &&
        t_pl_diagcp > 0)
        t_pl_diagcp--;
    Dec_IGA_Knk_Diag_Dly();
    Calc_Knk_Ad_Ast();
    DTC_Capture_FreezeFrame();
    if (TST(lv_conf_mis, 2)) {
        Dec_Dc3b8();
        Set_lv_er_carb_b4();
    }
    CanPurge_Set_Close();
    IdleSpeedAdapt_Cond();
    Calc_TQ_DIF_IS_AD();
    IVVT_Diag_Group();
    Calc_Ratio_TQI_Bas_Stnd();
    Calc_PL_State_FromVS();
}

void Task_SpeedLimit_Loss(void)
{
    EngSpeedLimit_Coord();
    Calc_TQ_FR_St();
    Calc_prs_ex_c47b();
    Calc_Fac_CH_Red();
    Calc_TQ_Add_CH();
    Calc_TQ_Loss_ECF();
    Calc_RBM_State();
    Diag_ACP_Sensor();
    Calc_ACP();
    Set_lv_n_max_isa_err_c903();
}
