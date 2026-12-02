/*
 * The slow diagnostic task group, component protection (iga_cop, and
 * ti_cop: extra injection to cool the catalyst when the ignition is late
 * at low speed or the coolant cold; lv_iga_dif_max_er bits 11-13), the
 * ECU self-diagnosis (the calibration's identification bytes at 90008H
 * against the program's at 0A0056H, the immobiliser-off code at 0A004CH)
 * and the configuration sequence at start. Replaces cop.a66. Callers read
 * no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"

void Sched_Diag_Tasks(void) __asm__("SCHED_DIAG_TASKS");
void Calc_COP_IGA_TI(void) __asm__("CALC_COP_IGA_TI");
void Calc_ECU_Diag_SF(void) __asm__("CALC_ECU_DIAG_SF");
void Set_Conf_VS(void) __asm__("SET_CONF_VS");
void DTC_Calc_Activation_MIL(unsigned bit) __asm__("DTC_CALC_ACTIVATION_MIL");

#define F(n, s) void n(void) __asm__(s);
F(Acq_TOIL_2, "ACQ_TOIL_2") F(Calc_Conf_CP, "CALC_CONF_CP") F(Calc_Conf_CatEff, "CALC_CONF_CATEFF")
F(Calc_Conf_Lam, "CALC_CONF_LAM") F(Calc_Conf_Mis, "CALC_CONF_MIS")
F(Calc_Evap_RBM_Cond, "CALC_EVAP_RBM_COND") F(Calc_FAC_WF_VO_Fdout, "CALC_FAC_WF_VO_FDOUT")
F(Calc_Fcut_State, "CALC_FCUT_STATE") F(Calc_LS_Up_OBD2_CycNr, "CALC_LS_UP_OBD2_CYCNR")
F(Calc_MAF_Dif_CH_Upd, "CALC_MAF_DIF_CH_UPD") F(Calc_MAF_Int_CH, "CALC_MAF_INT_CH")
F(Calc_MAF_Model_Const, "CALC_MAF_MODEL_CONST") F(Calc_MAF_Trim_EOL, "CALC_MAF_TRIM_EOL")
F(Calc_MAF_Trim_State, "CALC_MAF_TRIM_STATE") F(Calc_RBM_CPS_Mecha, "CALC_RBM_CPS_MECHA")
F(Calc_RBM_Cat_Diag, "CALC_RBM_CAT_DIAG") F(Calc_RBM_DTP_Noise, "CALC_RBM_DTP_NOISE")
F(Calc_RBM_Leak_Large, "CALC_RBM_LEAK_LARGE") F(Calc_RBM_Leak_Small, "CALC_RBM_LEAK_SMALL")
F(Calc_RBM_MAF_Dif_CH, "CALC_RBM_MAF_DIF_CH") F(Calc_RBM_TCO_Plaus, "CALC_RBM_TCO_PLAUS")
F(Calc_RBM_TCO_Stuck, "CALC_RBM_TCO_STUCK") F(Calc_RBM_TCO_Stuck_Rng, "CALC_RBM_TCO_STUCK_RNG")
F(Calc_RBM_TIA_Plaus, "CALC_RBM_TIA_PLAUS") F(Calc_RBM_TOil_Stuck, "CALC_RBM_TOIL_STUCK")
F(Calc_RBM_Th_Det, "CALC_RBM_TH_DET") F(Calc_TAst_OBD, "CALC_TAST_OBD")
F(Calc_TEG_Cor, "CALC_TEG_COR") F(Calc_TEG_Dyn_Hys, "CALC_TEG_DYN_HYS")
F(Calc_TEG_Model, "CALC_TEG_MODEL") F(Calc_TI_AS, "CALC_TI_AS") F(Calc_TOil_Model, "CALC_TOIL_MODEL")
F(Calc_VS, "CALC_VS") F(Calc_lamb_sp, "CALC_LAMB_SP") F(Calc_maf_fac_alti_mmv, "CALC_MAF_FAC_ALTI_MMV")
F(DiagCP_Set_Config, "DIAGCP_SET_CONFIG") F(Diag_Coding_MAF_TPS_Plaus, "DIAG_CODING_MAF_TPS_PLAUS")
F(Diag_DTC_dd63a, "DIAG_DTC_DD63A") F(Diag_TOIL, "DIAG_TOIL") F(IVVT_Task_Group_2, "IVVT_TASK_GROUP_2")
F(Learn_TPS_AdMmv_IS, "LEARN_TPS_ADMMV_IS") F(Lookup_Dc204_Tco, "LOOKUP_DC204_TCO")
F(Lookup_Lamb_ER_Ad_Fac, "LOOKUP_LAMB_ER_AD_FAC") F(NVM_Restore_s5aa, "NVM_RESTORE_S5AA")
F(NVM_Restore_s5ae, "NVM_RESTORE_S5AE") F(RBM_Inc_IgnCyc_Ctr, "RBM_INC_IGNCYC_CTR")
F(Set_Conf_ACP, "SET_CONF_ACP") F(Set_Conf_Ad_Rst, "SET_CONF_AD_RST") F(Set_Conf_MIL_FMY, "SET_CONF_MIL_FMY")
F(Set_Conf_MTV, "SET_CONF_MTV") F(Set_Conf_VIN_Diag, "SET_CONF_VIN_DIAG") F(Set_PL_Flags, "SET_PL_FLAGS")
F(Set_lv_conf_mis, "SET_LV_CONF_MIS") F(Set_lv_maf_trim_e2d7, "SET_LV_MAF_TRIM_E2D7")
F(Set_lv_maf_trim_e31a, "SET_LV_MAF_TRIM_E31A") F(Set_lv_pl, "SET_LV_PL")

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define er lv_iga_dif_max_er
#define maf_cyl ZS_U8(lv_iga_cc2b)

void Sched_Diag_Tasks(void)
{
    Calc_TI_AS();
    Calc_MAF_Trim_EOL();
    Calc_MAF_Model_Const();
    Calc_maf_fac_alti_mmv();
    Lookup_Dc204_Tco();
    Lookup_Lamb_ER_Ad_Fac();
    Learn_TPS_AdMmv_IS();
    Calc_FAC_WF_VO_Fdout();
    if (TST(lv_conf_mis, 4))
        Diag_Coding_MAF_TPS_Plaus();
    if (TST(lv_conf_mis, 0))
        Calc_LS_Up_OBD2_CycNr();
    Calc_TOil_Model();
    Acq_TOIL_2();
    Diag_TOIL();
    Calc_lamb_sp();
    Calc_MAF_Trim_State();
    Calc_Fcut_State();
    Set_lv_maf_trim_e31a();
    IVVT_Task_Group_2();
    Diag_DTC_dd63a();
    Calc_MAF_Int_CH();
    Calc_TEG_Cor();
    Calc_TEG_Model();
    Calc_TEG_Dyn_Hys();
    Calc_RBM_Cat_Diag();
    Calc_Evap_RBM_Cond();
    Calc_RBM_DTP_Noise();
    Calc_RBM_CPS_Mecha();
    Calc_RBM_Leak_Small();
    Calc_RBM_Leak_Large();
    Calc_RBM_TCO_Stuck();
    Calc_RBM_TCO_Stuck_Rng();
    Calc_RBM_TCO_Plaus();
    Calc_RBM_Th_Det();
    Calc_RBM_TOil_Stuck();
    Calc_RBM_MAF_Dif_CH();
    Calc_RBM_TIA_Plaus();
    RBM_Inc_IgnCyc_Ctr();
    Set_Conf_VIN_Diag();
    Calc_TAst_OBD();
}

/* the minimum air mass for iga_cop at this speed (sets up the n/iga axes
   the injection map shares) */
static unsigned char cop_maf_min(void)
{
    return Get_IP_Byte_3D_Table(CAL_AT(ip_maf_min_cop__n__iga_cop));
}

static void axes_n_iga(void)
{
    Get_IP_Byte_Y_Axis(CAL_AT(sstm_n_1_8), n_32);
    Get_IP_Byte_X_Axis(CAL_AT(sst_zw_mw_kr_kf_lm_min_ks), iga_cop);
}

/* bit 13: protection wanted; 12: ramping ti_cop up; 11: ti_cop active */
static void decide(void)
{
    if (!TST(lv_pl, 0)) {
        if (TST(lv_cdn_diag_maf_dif_ch_int, 11) || TST(lv_pl, 4) || TST(lv_pl, 2)) {
            ti_cop = 0;
            _putbit(0, er, 11);
            _putbit(0, er, 13);
            _putbit(0, er, 12);
        } else {
            _putbit(0, er, 13);
            _putbit(1, er, 12);
        }
        return;
    }
    if (TST(er, 13)) {
        /* on: off again above the speed less hysteresis, or with the
           ignition early or the air mass above the minimum less hysteresis */
        axes_n_iga();
        if ((unsigned char)sub_r12_13_ret_r4(c_vs_min_cop, c_vs_hys_cop) > vs &&
            (iga_cop > c_iga_min_cop ||
             (unsigned char)sub_r12_13_ret_r4(cop_maf_min(), c_maf_min_hys_cop) > maf_cyl)) {
            _putbit(0, er, 13);
            _putbit(1, er, 12);
        }
        return;
    }
    {
        unsigned char tco_min;

        Get_IP_Byte_Y_Axis(CAL_AT(sstm_tkw_1_8), tco_st);
        tco_min = Get_IP_Byte_2D_Table(CAL_AT(ip_tco_lam_min__tco_st));
        axes_n_iga();
        if (tco_min >= tco)
            return;
        if (iga_cop > c_iga_min_cop || cop_maf_min() > maf_cyl) {
            if (vs <= c_vs_min_cop)
                return;
        }
        _putbit(1, er, 11);
        _putbit(1, er, 13);
        _putbit(1, er, 12);
    }
}

void Calc_COP_IGA_TI(void)
{
    iga_cop = Sat_Add_S8((int)(signed char)(iga_mv_adj_knk + 0x80), iga_bas_temp_cor) + 0x80;
    decide();
    if (!TST(er, 11))
        return;
    if (TST(er, 13)) {
        unsigned char vs_add;
        unsigned ti, lim;

        vs_add = Get_IP_Byte_2D_Table_DWord_YByte(IP2D(TST(abs_def, 4) ? 0x50AC : 0x50A4), vs);
        Get_IP_Byte_Y_Axis(CAL_AT(sstm_n_1_8), n_32);
        Get_IP_Byte_X_Axis(CAL_AT(sst_lm_kf_ti_ks), maf_cyl);
        ti = Get_IP_Byte_3D_Table(CAL_AT(ip_ti_cop__n__maf));
        ti = (unsigned char)Sat_Add_U8(ti, vs_add);
        Get_IP_Byte_Y_Axis(CAL_AT(sst_zw_mw_kr_kf_ti_ks_zw), iga_cop);
        ti = (unsigned char)Add_Clamp_U8(ti, (int)(signed char)(Get_IP_Byte_2D_Table(
                                              CAL_AT(ip_ti_cop_iga__iga_cop)) + 0x80));
        lim = ti << 4;
        if (lim > 0x800)
            lim = 0x800;
        if (TST(er, 12)) {
            ti_cop += c_ti_cop_inc;
            if (ti_cop >= lim) {
                ti_cop = lim;
                _putbit(0, er, 12);
            }
        } else {
            ti_cop = lim;
        }
    } else {
        ti_cop = Sat_Sub_U16(ti_cop, c_ti_cop_inc);
        if (ti_cop == 0) {
            _putbit(0, er, 11);
            _putbit(0, er, 12);
        }
    }
}

/* the calibration's identification (90008H..9000DH) against the
   program's (0A0056H..0A005BH, through DPP1) */
#define ID_CAL(i) (*(const unsigned char *)(0x0008 + (i)))
#define ID_PRG(i) (*(const unsigned char *)(0x4056 + (i)))

void Calc_ECU_Diag_SF(void)
{
    unsigned char i;

    for (i = 0; i < 6 && ID_CAL(i) == ID_PRG(i); i++)
        ;
    if (i == 6) {
        ZS_U8(lv_sched_diag_inh) &= 0xFE;
        ecu_diag_sf_word &= 0xFFDF;
    } else {
        ecu_diag_sf_word |= 0x20;
        if (*(const unsigned char *)0x404C == 0xA8)
            ZS_U8(lv_sched_diag_inh) |= 1;
        else
            ZS_U8(lv_sched_diag_inh) &= 0xFE;
    }
    DTC_Calc_Activation_MIL(0x20);
    _putbit(TST(dtc_status_work, 6), lv_ecu_err, 3);
    if (ZS_U8(dtc_ecu_flags) & 0x20)
        ZS_U16(dtc_st_grp_ecu) &= 0xFFF7;
}

void Set_Conf_VS(void)
{
    Calc_Conf_Lam();
    Calc_Conf_CatEff();
    Set_Conf_MIL_FMY();
    if (c_conf_mis == 1)
        _putbit(1, lv_conf_mis, 2);
    Calc_Conf_CP();
    DiagCP_Set_Config();
    Set_lv_conf_mis();
    Set_Conf_ACP();
    NVM_Restore_s5aa();
    NVM_Restore_s5ae();
    _putbit(1, lv_conf_mis, 9);
    conf_vs = TST(can_fd58, 2) ? 3 : NVM_U8(0x641);
    Calc_VS();
    Calc_Conf_Mis();
    Set_PL_Flags();
    Calc_MAF_Dif_CH_Upd();
    Set_Conf_MTV();
    Set_lv_maf_trim_e2d7();
    Set_lv_pl();
    Set_Conf_Ad_Rst();
}
