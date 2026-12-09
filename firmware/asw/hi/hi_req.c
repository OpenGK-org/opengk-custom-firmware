/*
 * Start-up task steps: CAN init with the torque-history ring entry, and
 * the initialisations at ignition on (Set_Out_FuelReq_3). Replaces
 * hi_req.a66. Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/comm/comm.h"
#include "asw/conf/conf.h"
#include "asw/cp/cp.h"
#include "asw/diag/diag.h"
#include "asw/iga/iga.h"
#include "asw/is/is.h"
#include "asw/ivvt/ivvt.h"
#include "asw/lamb/lamb.h"
#include "asw/maf/maf.h"
#include "asw/mis/mis.h"
#include "asw/mwss/mwss.h"
#include "asw/rbm/rbm.h"
#include "asw/scc/scc.h"
#include "asw/seg/seg.h"
#include "asw/slv/slv.h"
#include "asw/sys/sys.h"
#include "asw/teg/teg.h"
#include "asw/ti/ti.h"
#include "asw/tipr/tipr.h"
#include "asw/toil/toil.h"
#include "asw/tps/tps.h"
#include "asw/tq/tq.h"
#include "asw/tqi/tqi.h"
#include "asw/vls/vls.h"
#include "asw/vs/vs.h"

void CAN_Init_Task(void) __asm__("CAN_INIT_TASK");
void Set_Out_FuelReq_3(void) __asm__("SET_OUT_FUELREQ_3");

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
