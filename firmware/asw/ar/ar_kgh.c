/*
 * MAF: the pulsation release of the purge close, the measured-MAF factor,
 * the high byte and the torque reference maf_tqi_ref (ramped by
 * c_maf_tqi_ref_lgrd toward the MAF). Replaces ar_kgh.a66. The assembly's
 * Div_S32_Signed by 10000h is a signed division truncating toward zero,
 * of which the low byte is used. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Set_lv_cp_set_close_d074(void) __asm__("SET_LV_CP_SET_CLOSE_D074");
void Calc_MAF_Kgh_Fac(void) __asm__("CALC_MAF_KGH_FAC");
void Calc_MAF_HB(void) __asm__("CALC_MAF_HB");
void Calc_MAF_TQI_Ref(void) __asm__("CALC_MAF_TQI_REF");
void Detect_MAF_Puls(void) __asm__("DETECT_MAF_PULS");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define amp lv_amp_ad_rst
#define maf_ref ZS_U16(lv_maf_f7ec)

void Set_lv_cp_set_close_d074(void)
{
    Detect_MAF_Puls();
    _putbit(!TST(amp, 11) && !TST(lv_maf_puls, 0) && !TST(lv_cam_err, 3), lv_cp_set_close, 14);
}

void Calc_MAF_Kgh_Fac(void)
{
    unsigned char f = Get_IP_Byte_3D_Table_DWord_XWord_YWord(IP3D(0x4FF6), n_C93C, tps_seg);
    unsigned g = Get_IP_Byte_2D_Table_DWord_YWord(IP2D(0x5002), maf_bas);
    unsigned d = Sat_Sub_S16_v2(0x80, fac_maf_trim);
    long m = MulDiv_S16_PSW(Mul_S16_S32((int)d, g), f);
    unsigned long u = m < 0 ? 0UL - (unsigned long)m : (unsigned long)m;
    unsigned q = (unsigned)(u >> 16);

    if (m < 0)
        q = 0U - q;
    maf_kgh_mes_fac = (unsigned char)Add_Clamp_U8(f, (unsigned)(int)(signed char)q);
}

void Calc_MAF_HB(void)
{
    maf_hb = ZS_U8(lv_iga_cc2b);
}

/* lv_amp_ad_rst bits: 7 lv_pl bit 0 last call, 8 ramping, 9 down, 10 the
   direction taken */
void Calc_MAF_TQI_Ref(void)
{
    if (TST(lv_pl, 0) && lc_maf_tqi_ref != 0)
        maf_ref = maf_word < maf_sp ? maf_word : maf_sp;
    else
        maf_ref = maf_word;

    if (TST(lv_pl, 0)) {
        _putbit(0, amp, 8);
        _putbit(0, amp, 10);
    } else if (TST(amp, 7) && maf_ref == maf_sp) {
        _putbit(1, amp, 8);
    }

    if (!TST(amp, 8)) {
        maf_tqi_ref = maf_ref;
    } else {
        if (!TST(amp, 10)) {
            _putbit(maf_tqi_ref > maf_ref, amp, 9);
            _putbit(1, amp, 10);
        }
        if (TST(amp, 9) ? sub_r12_r13_rets_r4(maf_tqi_ref, maf_ref) > c_maf_tqi_ref_lgrd
                        : sub_r12_r13_rets_r4(maf_ref, maf_tqi_ref) > c_maf_tqi_ref_lgrd) {
            maf_tqi_ref = TST(amp, 9) ? sub_r12_r13_rets_r4(maf_tqi_ref, c_maf_tqi_ref_lgrd)
                                      : Add_r12_r13_Return_r4(maf_tqi_ref, c_maf_tqi_ref_lgrd);
        } else {
            maf_tqi_ref = maf_ref;
            _putbit(0, amp, 10);
            _putbit(0, amp, 8);
        }
    }
    _putbit(TST(lv_pl, 0), amp, 7);
}
