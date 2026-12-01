/*
 * MAF measurement (hot-film sample average), pulsation detection and the
 * air-path reduction bases over the throttle and the idle actuator.
 * Replaces maf_thr.a66.
 *
 * 2048kg/h: the sensor table stores half the original counts, so the two
 * averaging paths divide by the sample count only (the assembly kept the
 * OEM's shift as SHL #0), and the pulsation scaling is unchanged. The
 * average is one DIVLU (_divu32), as in the assembly, so a zero count or
 * an overflow gives what the hardware gives. Callers read no registers
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Reset_ar_red_bas_thr_ivs_522(void) __asm__("RESET_AR_RED_BAS_THR_IVS_522");
void Reset_ar_red_bas_thr_530(void) __asm__("RESET_AR_RED_BAS_THR_530");
void Calc_AR_Red_Bas_Thr(void) __asm__("CALC_AR_RED_BAS_THR");
void Reset_Df7e6_57e(void) __asm__("RESET_DF7E6_57E");
void Acq_MAF_Mes(void) __asm__("ACQ_MAF_MES");
void Detect_MAF_Puls(void) __asm__("DETECT_MAF_PULS");
void Calc_MAF_Kgh_Fac(void) __asm__("CALC_MAF_KGH_FAC");
unsigned Abs_S16_Simple(int x) __asm__("ABS_S16_SIMPLE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define ctr ZS_U8(lv_maf_c31f)
#define IP_AR_RED_THR IP3D(0x4A26)
#define IP_AR_RED_ISA IP3D(0x4A1A)

void Reset_ar_red_bas_thr_ivs_522(void)
{
    ar_red_bas_thr_ivs = 0;
    ar_red_bas_thr = 0;
    ar_red_bas = 0;
}

void Reset_ar_red_bas_thr_530(void)
{
    ar_red_bas_thr = Get_IP_Word_3D_Table_DWord_XWord_YWord(IP_AR_RED_THR, tps_seg, n_C93C);
    ar_red_bas_isa = Get_IP_Word_3D_Table_DWord_XWord_YWord(IP_AR_RED_ISA, opg_av_isa, n_C93C);
    ar_red_bas = Add_r12_r13_Return_r4(ar_red_bas_thr, ar_red_bas_isa);
}

void Calc_AR_Red_Bas_Thr(void)
{
    ar_red_bas_thr_ivs = Get_IP_Word_3D_Table_DWord_XWord_YWord(IP_AR_RED_THR, tps_av, n_C93C);
}

void Reset_Df7e6_57e(void)
{
    ZS_U16(g_f7e6) = 0x1B8A;
    maf_min = 0xFFFF;
    maf_max = 0;
    ctr = 0;
}

/* the accumulator's average (sum / count), the accumulator cleared */
#define AVERAGE(lo, hi, cnt) do { \
        maf_kgh_mes_bas = _divu32((unsigned long)ZS_U16(hi) << 16 | ZS_U16(lo), ZS_U16(cnt)); \
        ZS_U16(lo) = 0; ZS_U16(hi) = 0; ZS_U16(cnt) = 0; } while (0)

void Acq_MAF_Mes(void)
{
    if (TST(lv_err_com_resp_imob, 8))
        AVERAGE(maf_acc_lo, maf_acc_hi, maf_acc_cnt);
    else
        AVERAGE(maf_acc2_lo, maf_acc2_hi, maf_acc2_cnt);
    Calc_MAF_Kgh_Fac();
    ZS_U16(lv_maf_cc26) = maf_kgh_mes;
    maf_kgh_mes = Mul_Frac_Sat_x2(maf_kgh_mes_bas, maf_kgh_mes_fac);
    maf_mes = multipied_r12_r13_UGT_r14_rets_r4(maf_kgh_mes, 0xC000, n_C93C << 2);
    maf_puls = multipied_r12_r13_UGT_r14_rets_r4(maf_max - maf_min, 0xC000, n_C93C << 2);
    maf_min = 0xFFFF;
    maf_max = 0;
}

/* lv_maf_puls bit 0 (pulsation) sets and clears after c_ctr_maf_puls calls
   over (under, less the hysteresis) the maximum over the speed */
void Detect_MAF_Puls(void)
{
    if (n_32 >= c_n_max_puls || tps <= c_tps_min_puls || TST(lv_cam_err, 2)) {
        ctr = 0;
        _putbit(0, lv_maf_puls, 0);
        return;
    }
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32_ar_red), n_32);
    if (TST(lv_maf_puls, 0)) {
        if (sub_r12_r13_rets_r4(Get_IP_Word_2D_Table(CAL_AT(ip_maf_puls_max__n)), c_maf_puls_hys) <=
            maf_puls) {
            ctr = 0;
        } else if (ctr >= c_ctr_maf_puls) {
            _putbit(0, lv_maf_puls, 0);
            ctr = 0;
        } else {
            ctr++;
        }
    } else {
        if (Abs_S16_Simple(maf_dif) >= c_maf_dif_max ||
            Get_IP_Word_2D_Table(CAL_AT(ip_maf_puls_max__n)) >= maf_puls) {
            ctr = 0;
        } else if (ctr >= c_ctr_maf_puls) {
            _putbit(1, lv_maf_puls, 0);
            ctr = 0;
        } else {
            ctr++;
        }
    }
}
