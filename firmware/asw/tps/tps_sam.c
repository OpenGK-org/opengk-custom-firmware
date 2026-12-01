/*
 * Throttle position: the measured value against the idle adaptation, the
 * substitute after a fault, the averaged and segment values, the gradient
 * over four samples (lv_tps_f4b9-f4bc) and the full-load and pedal flags
 * in lv_err_tps_det. Replaces tps_sam.a66. lv_tps_f78f is the high byte
 * of tps_ad_mmv_is (both volatile here, see tps_mmv.c). Callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_TPS_ErrSubst(void) __asm__("CALC_TPS_ERRSUBST");
void Acq_TPS(void) __asm__("ACQ_TPS");
void Calc_TPS_Av(void) __asm__("CALC_TPS_AV");
void Calc_TPS_Seg(void) __asm__("CALC_TPS_SEG");
void Calc_TPS_GRD_SAM(void) __asm__("CALC_TPS_GRD_SAM");
void AcComp_AccIn_OffDelay(void) __asm__("ACCOMP_ACCIN_OFFDELAY");
void AcComp_AccIn_VS(void) __asm__("ACCOMP_ACCIN_VS");
void Acq_TPS_Mes_Mon(void) __asm__("ACQ_TPS_MES_MON");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define det lv_err_tps_det
#define ad    (*(volatile unsigned *)tps_ad_mmv_is__addr)
#define ad_hi (*(volatile unsigned char *)lv_tps_f78f__addr)
#define s1 ZS_U8(lv_tps_f4b9)
#define s2 ZS_U8(lv_tps_f4ba)
#define s3 ZS_U8(lv_tps_f4bb)
#define s4 ZS_U8(lv_tps_f4bc)
#define grd ZS_U8(lv_tps_f4b6)

/* the measured position over the idle adaptation */
static unsigned char measured(void)
{
    return (unsigned char)sub_r12_13_ret_r4(tps_mes_diag, ad_hi);
}

/* the raw value over the adaptation, 10 bits << 4 */
static unsigned raw(void)
{
    return sub_r12_r13_rets_r4((ZS_U16(lv_tps_fa7e) & 0x03FF) << 4, ad >> 2);
}

void Calc_TPS_ErrSubst(void)
{
    tps_mes_10_diag = (unsigned)c_tps_max_is << 2;
    tps_mes_diag = c_tps_max_is;
    _putbit(1, det, 11);
    _putbit(0, det, 10);
    _putbit(0, det, 13);
    _putbit(0, det, 12);
    ctr_tps_noise = 0;
    ZS_U16(lv_tps_cdd4) = 0;
    ZS_U16(lv_tps_cdd2) = 0;
    t_tps_noise_1 = 0;
    ZS_U8(lv_tps_c359) = (unsigned char)((ZS_U16(lv_tps_fa7e) & 0x03FF) >> 2);
    Acq_TPS_Mes_Mon();
    tps = measured();
    s4 = tps;
    s3 = tps;
    s2 = tps;
    s1 = tps;
    ZS_U16(lv_tps_f798) = ad;
}

void Acq_TPS(void)
{
    _putbit(1, det, 1);
    s4 = s3;
    s3 = s2;
    s2 = s1;
    s1 = tps;
    Acq_TPS_Mes_Mon();
    tps = TST(det, 5) ? tps_sub_diag : measured();
}

void Calc_TPS_Av(void)
{
    unsigned r;

    if (!TST(det, 5))
        tps_av_raw = raw();
    else if (tps_sub_diag < c_tps_sub_is)
        tps_av_raw = 0;
    else
        tps_av_raw = (unsigned)tps_sub_diag << 6;
    r = sub_r12_r13_rets_r4(tps_av_raw, c_tps_av_hys_pos);
    if (r > tps_av) {
        tps_av = r;
        return;
    }
    r = Add_r12_r13_Return_r4(tps_av_raw, c_tps_av_hys_neg);
    if (r < tps_av)
        tps_av = r;
}

void Calc_TPS_Seg(void)
{
    tps_seg = raw();
}

void Calc_TPS_GRD_SAM(void)
{
    unsigned char d;

    _putbit(0, det, 7);
    _putbit(0, det, 8);
    if (tps >= c_tps_is)
        ZS_U16(lv_tps_f798) = ad;
    if (TST(lv_ct, 0)) {
        _putbit(0, det, 6);
        _putbit(0, det, 2);
    } else {
        unsigned char fl;

        /* full load (bit 6, with hysteresis) and its release (bit 2) */
        Get_Word_Y_Axis(CAL_AT(sstm_n_2_3), n_C93C);
        fl = (unsigned char)Read_Byte_Far(CAL_AT(id_tps_fl__n));
        if (fl <= tps) {
            if (!TST(det, 6)) {
                AcComp_AccIn_VS();
                _putbit(1, det, 6);
            }
        } else if ((unsigned char)sub_r12_13_ret_r4(fl, c_tps_hys_fl) > tps) {
            _putbit(0, det, 6);
        }
        _putbit(TST(det, 6) && n_32 >= c_n_min_fl && TST(det, 0) &&
                !(lam_bank_1_lam_up_lam_up_carrier & 4) && !(lam_bank_1_lam_up_lam_up_carrier & 8),
                det, 2);
    }

    if (tps < s4) {
        _putbit(1, det, 9);
        d = (unsigned char)(s4 - tps);
        grd = d;
        tps_grd_sam = -(int)d;
        if (d > c_tps_grd_min_pu)
            _putbit(1, det, 7);
        _putbit(0, det, 3);
    } else {
        unsigned char lim;

        d = (unsigned char)(tps - s4);
        grd = d;
        tps_grd_sam = d;
        Get_Byte_Y_Axis(CAL_AT(sstm_n_4_4), n_32);
        lim = TST(lv_conf_mis, 10) ? Get_IP_Byte_2D_Table(CAL_AT(id_iga_tps_grd_tra_at__n))
                                   : Get_IP_Byte_2D_Table(CAL_AT(id_iga_tps_grd_tra__n));
        if (lim <= grd)
            _putbit(1, det, 8);
        _putbit(grd < c_tps_grd_bol_rpl, det, 9);
        AcComp_AccIn_OffDelay();
        _putbit(1, det, 3);
    }
}
