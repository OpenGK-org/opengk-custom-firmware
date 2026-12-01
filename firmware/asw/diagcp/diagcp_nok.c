/*
 * Canister purge system diagnosis (DiagCP): configuration, preconditions
 * and the pressure sample window. Replaces diagcp_nok.a66.
 * Acq_DiagCP_Pressure and Delay_Dc397 (dtp_cp.a66) are near functions in
 * this segment (CALLA). Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Reset_lv_err_maf_tps_ratio_2_110(void) __asm__("RESET_LV_ERR_MAF_TPS_RATIO_2_110");
void ClrBits_lv_diagcp_cdn_nok_116(void) __asm__("CLRBITS_LV_DIAGCP_CDN_NOK_116");
void DiagCP_Set_Config(void) __asm__("DIAGCP_SET_CONFIG");
void DiagCP_Precond(void) __asm__("DIAGCP_PRECOND");
void Reset_lv_diagcp_cdn_nok_1f8(void) __asm__("RESET_LV_DIAGCP_CDN_NOK_1F8");
void DiagCP_Collect_Samples(void) __asm__("DIAGCP_COLLECT_SAMPLES");
void DiagCP_Collect_Reset(void) __asm__("DIAGCP_COLLECT_RESET");
void _near Acq_DiagCP_Pressure(void) __asm__("ACQ_DIAGCP_PRESSURE");
void _near Delay_Dc397(unsigned x) __asm__("DELAY_DC397");
void DiagCP_Acq_Dtp(void) __asm__("DIAGCP_ACQ_DTP");
void Log_Event_f94a(void) __asm__("LOG_EVENT_F94A");
void Log_Event_f97a(void) __asm__("LOG_EVENT_F97A");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define err2 lv_err_maf_tps_ratio_2
#define nok  lv_diagcp_cdn_nok
#define c_g_9014d (*(const unsigned char *)g_9014d__near)

void Reset_lv_err_maf_tps_ratio_2_110(void)
{
    _putbit(1, err2, 9);
    _putbit(1, nok, 10);
}

void ClrBits_lv_diagcp_cdn_nok_116(void)
{
    _putbit(0, nok, 1);
}

/* the coding 1 or 2 with a purge valve of type 2 or more; else off */
void DiagCP_Set_Config(void)
{
    unsigned char c;

    ZS_U8(g_c396) = c_g_9014d;
    c = c_conf_diagcp;
    if ((c == 1 || c == 2) && conf_cp != 0 && conf_cp != 1) {
        conf_diagcp = c;
        Acq_DiagCP_Pressure();
        Delay_Dc397(0);
    } else {
        conf_diagcp = 0;
    }
}

void DiagCP_Precond(void)
{
    if (conf_diagcp != 0) {
        if (!TST(state_out_req, 9))
            ZS_U16(lv_maf_f9da) = (unsigned)((unsigned long)ZS_U16(maf_pwm_base) * 0x20CU >> 16);
        _putbit(0, err2, 5);
        state_diagcp = 0x0D;
        t_diagcp = 0;
        t_pl_diagcp = 0;
        ZS_U16(state_diagcp_F978) = 0;
        _putbit(0, err2, 6);
        _putbit(0, err2, 7);
        _putbit(0, err2, 8);
        _putbit(0, err2, 9);
        _putbit(0, lv_act_diagcps, 3);
        _putbit(0, err2, 10);
        intr_state_diagcp = 0;
        Log_Event_f94a();
        Log_Event_f97a();
        dtp_ofs = 0;
        state_diagcp = 0;
        eol_state_diagcp = 0;
        t_pl_diagcp = c_t_1_pl_diagcp;
        _putbit(0, nok, 0);
        ZS_U16(g_cff4) = 0;
        dtp_mv_per_sword = 0;
        _putbit(0, nok, 2);
    }
    _putbit(0, nok, 1);
    ZS_U16(g_f992) = 0;
}

void Reset_lv_diagcp_cdn_nok_1f8(void)
{
    _putbit(1, nok, 4);
    ZS_U16(diag_f976) = 0;
}

void DiagCP_Collect_Samples(void)
{
    if (conf_diagcp == 0)
        return;
    nr_dtp_con_diag_sample = c_nr_dtp_con_diag_sample;
    v_dtp_max_diag = v_dtp;
    v_dtp_min_diag = v_dtp;
    v_dtp_dif_diag = 0;
    maf_cps_max_diag = maf_cps;
    maf_cps_min_diag = maf_cps;
    maf_cps_dif_diag = 0;
    vs_dtp_max_diag = 0;
    cdn_dtp_noise_state_diag = 0;
    DiagCP_Acq_Dtp();
}

void DiagCP_Collect_Reset(void)
{
    DiagCP_Collect_Samples();
    ZS_U8(diag_c39f) = 0;
}
