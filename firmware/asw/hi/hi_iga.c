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
#include "asw/aj/aj.h"
#include "asw/ar/ar.h"
#include "asw/asw.h"
#include "asw/comm/comm.h"
#include "asw/cp/cp.h"
#include "asw/diag/diag.h"
#include "asw/fuel/fuel.h"
#include "asw/iga/iga.h"
#include "asw/is/is.h"
#include "asw/ivvt/ivvt.h"
#include "asw/knk/knk.h"
#include "asw/lam/lam.h"
#include "asw/lamb/lamb.h"
#include "asw/maf/maf.h"
#include "asw/mis/mis.h"
#include "asw/rbm/rbm.h"
#include "asw/scc/scc.h"
#include "asw/seg/seg.h"
#include "asw/slv/slv.h"
#include "asw/stuck/stuck.h"
#include "asw/sys/sys.h"
#include "asw/ti/ti.h"
#include "asw/tipr/tipr.h"
#include "asw/tooth/tooth.h"
#include "asw/tps/tps.h"
#include "asw/tq/tq.h"
#include "asw/tqi/tqi.h"
#include "asw/vs/vs.h"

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
        Check_N_Window(&ZS_U8(obd_d672));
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
