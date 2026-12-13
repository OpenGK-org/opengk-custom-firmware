/*
 * The slow diagnostic task group, component protection (iga_cop, and
 * ti_cop: extra injection to cool the catalyst when the ignition is late
 * at low speed or the coolant cold; lv_iga_dif_max_er bits 11-13), the
 * ECU self-diagnosis (the calibration's identification bytes at 90008H
 * against the program's at 0A0056H, the immobiliser-off code at 0A004CH)
 * and the configuration sequence at start. Replaces cop.a66. Sched_Diag_Tasks
 * passes the R8 it arrives with on to Set_Conf_VIN_Diag (see vin.c). Callers
 * read no registers afterwards (tools/callers.py).
 */
#include "tables.h"
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"
#include "asw/asw.h"
#include "asw/bank/bank.h"
#include "asw/cat/cat.h"
#include "asw/comm/comm.h"
#include "asw/diag/diag.h"
#include "asw/diagcp/diagcp.h"
#include "asw/dtc/dtc.h"
#include "asw/evap/evap.h"
#include "asw/iga/iga.h"
#include "asw/ivvt/ivvt.h"
#include "asw/lamb/lamb.h"
#include "asw/maf/maf.h"
#include "asw/plaus/plaus.h"
#include "asw/rbm/rbm.h"
#include "asw/slv/slv.h"
#include "asw/stuck/stuck.h"
#include "asw/sys/sys.h"
#include "asw/tcu/tcu.h"
#include "asw/teg/teg.h"
#include "asw/th/th.h"
#include "asw/ti/ti.h"
#include "asw/toil/toil.h"
#include "asw/tooth/tooth.h"
#include "asw/tps/tps.h"
#include "bits.h"

void Sched_Diag_Tasks(unsigned r8 __attribute__((c166_regparam("R8")))) __asm__("SCHED_DIAG_TASKS");

#define er lv_iga_dif_max_er
#define maf_cyl ZS_U8(maf_word_byte_1_)

void Sched_Diag_Tasks(unsigned r8 __attribute__((c166_regparam("R8"))))
{
    Calc_TI_AS();
    Calc_MAF_Trim_EOL();
    Calc_MAF_Model_Const();
    Calc_maf_fac_alti_mmv();
    Lookup_IGA_ER_Ad_Fac();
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
    Calc_Dist_DTC_Clr();
    IVVT_Task_Group_2();
    Diag_DTC_VB();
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
    Set_Conf_VIN_Diag(r8);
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
        if ((unsigned char)Sat_Sub_U8(c_vs_min_cop, c_vs_hys_cop) > vs &&
            (iga_cop > c_iga_min_cop ||
             (unsigned char)Sat_Sub_U8(cop_maf_min(), c_maf_min_hys_cop) > maf_cyl)) {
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
#define ID_CAL(i) (*(const unsigned char *)(cal_epk_calib__near + (i)))
#define ID_PRG(i) (*(const unsigned char *)((asw_id_block__near + 0x8U) + (i)))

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
        if (*(const unsigned char *)asw_hdr_variant__near == 0xA8)
            ZS_U8(lv_sched_diag_inh) |= 1;
        else
            ZS_U8(lv_sched_diag_inh) &= 0xFE;
    }
    DTC_Calc_Activation_MIL(0x20);
    _putbit(TST(dtc_status_work, 6), lv_ecu_err, 3);
    if (ZS_U8(dtc_ecu_flags) & 0x20)
        ZS_U16(dtc_ncpl_4_) &= 0xFFF7;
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
    Restore_Conf_AC();
    Set_Conf_ACP();
    NVM_Restore_s5aa();
    NVM_Restore_s5ae();
    _putbit(1, lv_conf_mis, 9);
    conf_vs = TST(lv_ecu_stat, 2) ? 3 : NVM_U8(0x641);
    Calc_VS();
    Calc_Conf_Mis();
    Set_PL_Flags();
    Calc_MAF_Dif_CH_Upd();
    Set_Conf_MTV();
    Set_Conf_KWP_IO_VIN();
    Set_lv_pl();
    Set_Conf_Ad_Rst();
}
