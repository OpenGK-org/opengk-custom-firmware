/*
 * IVVT: the cam measurement's inhibit bit and the master record's pointer
 * to the bank's cam position (0F6D6H, set only for the bank's own record
 * at 0CADAH), and the cam position's adaptation by state_ivvt (0 the reference,
 * 1 and 3 the raw position with the offset and the integrator's byte,
 * 2 the reference learning request, 4 the adaptation proper: the offset
 * against the reference map's value within its hysteresis, the map
 * learnt from the raw position while it is steady, its copy and the
 * electrical DTC, the integrator, the adaptation index by the coolant).
 * The output position goes to the second cam record (+20H); then the
 * last values shift (+18H/+19H, +1AH/+1BH).
 *
 * The cam record (p_ivvt_cam_m) holds bytes and near pointers: +02 the
 * raw position, +03 the mode, +08/+0AH the reference map's word and its
 * copy, +0CH/+0EH the offset (previous, current), +10H where the
 * integrator goes (with the second record 0CBCAH), +12H the integrator
 * (its high byte +13H), +14H the output, +15H steady, +16H the start
 * position, +17H, +1DH the start counter, +1EH the last transition,
 * +1FH the steady counter, +20H/+21H flags, +22H a flag's pointer,
 * +34H the phase. The record in R12 (page 28H) holds near pointers: +0
 * the reference position, +2 the steady band, +4 the copy band.
 *
 * The assembly jumped through the table at 477EH (data_0xa0500.a66) into
 * arms that read the records in R8/R9 and the R12 it pushed, all ending in
 * its tail popping R6-R9; that kept it in assembly. Here the arms take the
 * records; the table still holds their offsets (nothing jumps through it
 * now). ivvt_cam_3.c calls it and reads nothing afterwards
 * (tools/callers.py). Replaces ivvt_cam.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/ivvt/ivvt.h"
#include "bits.h"

typedef unsigned char u8;
typedef signed char s8;

void _near IVVT_CamAd_Arm_1(const unsigned *rec, unsigned m, unsigned s) __asm__("IVVT_CAMAD_ARM_1");
void _near IVVT_CamAd_Arm_2(const unsigned *rec, unsigned m, unsigned s) __asm__("IVVT_CAMAD_ARM_2");
void _near IVVT_CamAd_Arm_3(const unsigned *rec, unsigned m, unsigned s) __asm__("IVVT_CAMAD_ARM_3");
void _near Set_lv_cam_ad_di_ivvt(const unsigned *rec, unsigned m, unsigned s) __asm__("SET_LV_CAM_AD_DI_IVVT");
void _near Calc_Cam_Ad_IVVT(const unsigned *rec, unsigned m, unsigned s) __asm__("CALC_CAM_AD_IVVT");
void SetBits_lv_cam_ad_di_ivvt_066(void) __asm__("SETBITS_LV_CAM_AD_DI_IVVT_066");

#define B(p, k) (*(u8 *)((p) + (k)))
#define W(p, k) (*(unsigned *)((p) + (k)))
#define REF(r)  (*(const u8 *)(r)[0])
#define BAND(r) (*(const u8 *)(r)[1])
#define COPY(r) (*(const u8 *)(r)[2])
#define MAP(m)  (*(unsigned *)W(m, 0x08))       /* the reference map's word */
#define MAPH(m) (*(u8 *)(W(m, 0x08) + 1))       /* its high byte */
#define TRAN    ZS_U16(state_ivvt_tran)
#define DI      lv_cam_ad_di_ivvt
#define INH     ivvt_in_1_struct_ivvt_lv_inh_ivvt
#define CTR     ivvt_in_1_struct_pos_ivvt_ctr_cam_ad_ivvt
#define IDX     idx_cam_ad_ivvt

void SetBits_lv_cam_ad_di_ivvt_066(void)
{
    _putbit(1, lv_cam_ad_di_ivvt, 0);
}

void IVVT_Set_RamPtr_3(void)
{
    unsigned m = ZS_U16(p_ivvt_cam_m);

    if (m == 0xCADA)
        *(unsigned *)(m + 0xDE) = 0xF6D6;
}

static u8 clamp(int x)
{
    return (u8)Clamp_S16(x, 0, 0xFF);
}

/* half the raw position's step since the last call */
static u8 raw_grd(unsigned m)
{
    return (u8)((u8)subtract_r12_r13_negate_if_not_rets_r4(B(m, 0x1B), B(m, 0x02)) >> 1);
}

static void out(unsigned m, unsigned s)
{
    B(s, 0x20) = B(m, 0x14);
}

/* the raw position with the offset, and in mode 1 the integrator's byte */
static u8 raw_ofs(unsigned m)
{
    return clamp(B(m, 0x02) + (int)W(m, 0x0E));
}

static u8 raw_ofs_int(unsigned m)
{
    return clamp(B(m, 0x02) + (int)W(m, 0x0E) + (s8)B(m, 0x13));
}

/* the coolant threshold for the adaptation index (from 42h, at most 40h
   below) */
static unsigned tco_thd(int d)
{
    return Sat_Add_S16_v2(tco_st, Mul_S16_Sat16(d, c_tco_add_cam_ref_ivvt));
}

static void integrate(unsigned m, s8 d, u8 k)
{
    W(m, 0x12) = (unsigned)Sat_Add_S16((int)W(m, 0x12), (int)d * k);
}

/* state 0: the reference */
void _near IVVT_CamAd_Arm_3(const unsigned *rec, unsigned m, unsigned s)
{
    B(m, 0x14) = REF(rec);
    if (B(m, 0x03) == 0)
        B(m, 0x17) = B(m, 0x02);
    out(m, s);
}

/* state 1 */
void _near IVVT_CamAd_Arm_1(const unsigned *rec, unsigned m, unsigned s)
{
    if (B(m, 0x03) == 0) {
        B(m, 0x17) = B(m, 0x02);
        B(m, 0x14) = lv_cam_ad_avl_dc_ivvt == 0 ? REF(rec) : raw_ofs(m);
    } else {
        B(m, 0x14) = lv_cam_ad_avl_dc_ivvt == 0 ? REF(rec) : raw_ofs_int(m);
    }
    out(m, s);
}

/* state 3: the reference while the trip or the cam sensor has failed */
void _near IVVT_CamAd_Arm_2(const unsigned *rec, unsigned m, unsigned s)
{
    _Bool fail = TST(lv_diag_trip_avl_ivvt, 15) || TST(lv_cam_err, 5);

    if (B(m, 0x03) == 0) {
        if (fail) {
            B(m, 0x17) = REF(rec);
            B(m, 0x14) = REF(rec);
        } else {
            B(m, 0x17) = B(m, 0x02);
            if (lv_cam_ad_avl_dc_ivvt != 0)
                B(m, 0x14) = (u8)Sat_HiByte_ff(Sat_Add_S16_v2(B(m, 0x02), (int)W(m, 0x0E)));
            else
                B(m, 0x14) = REF(rec);
        }
    } else if (!fail && lv_cam_ad_avl_dc_ivvt != 0) {
        B(m, 0x14) = raw_ofs_int(m);
    } else {
        B(m, 0x14) = REF(rec);
    }
    out(m, s);
}

/* state 2: the output, the reference learning request (bit 2, its time),
   the integrator in mode 1 */
void _near Set_lv_cam_ad_di_ivvt(const unsigned *rec, unsigned m, unsigned s)
{
    _Bool ok;

    (void)rec;
    if (B(m, 0x03) == 0) {
        B(m, 0x14) = raw_ofs(m);
        B(m, 0x17) = B(m, 0x02);
    } else {
        B(m, 0x14) = raw_ofs_int(m);
    }
    out(m, s);
    ok = 1;
    if (INH == 0)
        ok = (u8)sub_r12_13_ret_r4(c_cam_ini_in, c_cam_hys_ad_ivvt) < ivvt_in_struct_sp_ivvt_cam_sp_ivvt;
    if (c_t_min_ref_req_ivvt > 0 && !TST(lv_err_tps_det, 2) && ok &&
        (tco >= tco_thd(IDX - 0x40) || tco <= tco_thd(Clamp_S16_SignedLimit(IDX - 0x42, (int)0xFFC0))) &&
        !TST(DI, 1) && !TST(lv_diag_trip_avl_ivvt, 8)) {
        if (raw_grd(m) <= c_cam_raw_grd_max_ivvt) {
            if (!TST(DI, 2)) {
                _putbit(1, DI, 2);
                ZS_U16(tmr_ref_req_ivvt) = c_t_min_ref_req_ivvt;
            }
        } else {
            _putbit(0, DI, 2);
            _putbit(0, DI, 1);
            ZS_U16(tmr_ref_req_ivvt) = 0;
        }
    } else {
        _putbit(0, DI, 2);
        _putbit(0, DI, 1);
        ZS_U16(tmr_ref_req_ivvt) = 0;
    }
    if (B(m, 0x03) != 0 &&
        (TST(lv_cam_ad_avl_nvmy_ivvt, 0) ||
         ((u8)((u8)subtract_r12_r13_negate_if_not_rets_r4(B(m, 0x19), B(m, 0x14)) >> 1) <= c_cam_grd_ad_max_ivvt &&
          (W(m, 0x34) == 1 || W(m, 0x34) == 2))))
        integrate(m, (s8)Sat_Sub_S8(B(m, 0x18), B(m, 0x14)), c_crlc_cam_ad_ivvt);
    if (s == 0xCBCA)
        *(unsigned *)W(m, 0x10) = W(m, 0x12);
}

/* state 4, mode 0: the reference map learnt while the position is steady,
   the offset within the hysteresis, the map's copy and the DTC */
static void learn(const unsigned *rec, unsigned m, u8 lim)
{
    u8 was;

    if (B(m, 0x1F) == 0) {
        B(m, 0x1F) = 1;
        B(m, 0x16) = B(m, 0x02);
    }
    if (B(m, 0x1F) <= lim) {
        if ((u8)subtract_r12_r13_negate_if_not_rets_r4(B(m, 0x16), B(m, 0x02)) > BAND(rec)) {
            B(m, 0x15) = 0;
            B(m, 0x1F) = 0;
        } else {
            B(m, 0x15) = 1;
        }
        if (TST(lv_diag_trip_avl_ivvt, 8) || B(m, 0x15) == 0 || raw_grd(m) > c_cam_grd_ad_max_st_ivvt) {
            B(m, 0x20) = 0;
        } else {
            MAP(m) = Interp_U16(MAP(m), (unsigned)B(m, 0x02) << 8, (unsigned)c_crlc_ref_ivvt << 8);
            B(m, 0x20) = 1;
        }
    }
    if (B(m, 0x1F) >= lim) {
        if (MAPH(m) < (u8)sub_r12_13_ret_r4(REF(rec), c_cam_hys_ref_ivvt) ||
            MAPH(m) > (u8)Sat_Add_U8(REF(rec), c_cam_hys_ref_ivvt))
            W(m, 0x0E) = MAPH(m) > REF(rec) ? 0U - c_cam_hys_ref_ivvt : c_cam_hys_ref_ivvt;
        else
            W(m, 0x0E) = (unsigned)REF(rec) - MAPH(m);
    }
    was = B(m, 0x21);
    if (B(m, 0x1F) >= lim) {
        if (*(u8 *)W(m, 0x22) != 0) {
            if ((u8)subtract_r12_r13_negate_if_not_rets_r4(*(u8 *)(W(m, 0x0A) + 1), MAPH(m)) < COPY(rec))
                *(unsigned *)W(m, 0x0A) = MAP(m);
            B(m, 0x21) = 1;
        } else if (COPY(rec) != 0) {
            *(unsigned *)W(m, 0x0A) = MAP(m);
            *(u8 *)W(m, 0x22) = 1;
        }
    } else {
        B(m, 0x21) = 0;
    }
    if (was == 0 && B(m, 0x21) != 0)
        Diag_IVVT_Elec_SetDTC();
}

/* state 4, mode 1: the integrator while steady, the adaptation index */
static void adapt(unsigned m, u8 lim)
{
    _Bool ok;

    if (B(m, 0x1F) > 0 && B(m, 0x1F) <= lim && B(m, 0x20) != 0) {
        s8 d;

        if (B(m, 0x13) == 0x80)
            B(m, 0x13) = 0x81;
        d = (s8)Sat_Sub_S8(B(m, 0x1A), B(m, 0x02));
        d = (s8)Sat_Add_S8((unsigned)(int)d, (unsigned)(int)(s8)(0U - B(m, 0x13)));
        integrate(m, d, c_crlc_cam_ad_st_ivvt);
        if (B(m, 0x1F) < 0xFF)
            B(m, 0x1F)++;
    }
    if (TST(DI, 3))
        return;
    ok = 1;
    if (INH == 0)
        ok = (int)CTR >= (int)lim + 1;
    if (!ok)
        return;
    if (INH == 0)
        CTR = 0;
    if (IDX < 0xFF)
        IDX++;
    if (TRAN == 12) {
        lv_cam_ad_avl_dc_ivvt = 1;
        _putbit(1, lv_dc_rbm, 15);
    } else if (TRAN == 5) {
        _putbit(0, DI, 0);
        if (tco <= tco_thd(Clamp_S16_SignedLimit(IDX - 0x42, (int)0xFFC0)))
            IDX = (u8)sub_r12_13_ret_r4(IDX, 2);
    }
}

/* state 4 */
void _near Calc_Cam_Ad_IVVT(const unsigned *rec, unsigned m, unsigned s)
{
    u8 lim, lo;

    if (B(m, 0x1D) < 2) {
        B(m, 0x1D)++;
    } else {
        lim = (u8)Get_Byte_2D_Table_DWord_YByte(IP2D(0x4770), toil);
        if (B(m, 0x03) == 0)
            learn(rec, m, lim);
        else
            adapt(m, lim);
        if (B(m, 0x03) == 0) {
            B(m, 0x17) = B(m, 0x02);
            B(m, 0x14) = lv_cam_ad_avl_dc_ivvt != 0 ? clamp(B(m, 0x02) + REF(rec) - MAPH(m)) : REF(rec);
        } else if (TRAN == 5) {
            B(m, 0x14) = clamp(B(m, 0x02) + REF(rec) - MAPH(m) + (s8)B(m, 0x13));
        }
        out(m, s);
        if (TRAN == 5) {
            lo = (u8)sub_r12_13_ret_r4(REF(rec), c_cam_hys_ad_ivvt);
            if (B(s, 0x04) < lo || (B(m, 0x15) == 0 && B(m, 0x03) == 0) || raw_grd(m) >= c_cam_raw_grd_max_ivvt) {
                _putbit(1, DI, 1);
                _putbit(0, DI, 0);
                if (INH == 0)
                    CTR = 0;
            }
        }
    }
    if (s == 0xCBCA) {
        W(m, 0x0C) = W(m, 0x0E);
        *(unsigned *)W(m, 0x10) = W(m, 0x12);
    }
}

void Calc_IVVT_CamAd_Pos(const unsigned *rec)
{
    unsigned m = ZS_U16(p_ivvt_cam_m), s = ZS_U16(p_ivvt_cam_s);

    _putbit(m != 0xCADA, DI, 3);
    if (B(m, 0x1E) != ZS_U8(state_ivvt_tran)) {
        if (TRAN == 3) {
            _putbit(0, DI, 2);
        } else if (TRAN == 1 || TRAN == 7 || TRAN == 14) {
            _putbit(0, DI, 2);
            ZS_U16(tmr_ref_req_ivvt) = 0;
            _putbit(0, DI, 0);
            _putbit(0, lv_dc_rbm, 15);
            B(m, 0x1F) = 0;
            IDX = 0x40;
        }
    }
    B(m, 0x1E) = ZS_U8(state_ivvt_tran);
    switch (ZS_U16(state_ivvt)) {
    case 0: IVVT_CamAd_Arm_3(rec, m, s); break;
    case 1: IVVT_CamAd_Arm_1(rec, m, s); break;
    case 2: Set_lv_cam_ad_di_ivvt(rec, m, s); break;
    case 3: IVVT_CamAd_Arm_2(rec, m, s); break;
    case 4: Calc_Cam_Ad_IVVT(rec, m, s); break;
    default: break;
    }
    B(m, 0x19) = B(m, 0x18);
    B(m, 0x18) = B(m, 0x14);
    B(m, 0x1B) = B(m, 0x1A);
    B(m, 0x1A) = B(m, 0x02);
}
