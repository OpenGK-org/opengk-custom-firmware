/*
 * IVVT: the cam phaser's response measurement. While the cam is held
 * (state_ivvt 2 or 4) it integrates the position error outside the
 * hysteresis band against its limit (the cam difference DTC, 0D61EH);
 * then a sub-state machine (+0E0H in the cam record) times the cam's move
 * and settle after a toggle (0: start, 1: moving, 2: settling, 3:
 * confirmed, 4: timed out, 5: done), and in state 2 the end-stop flag
 * (+0E6H) from the end position with its hysteresis.
 *
 * The assembly was ivvt_elec.a66's dispatcher, keeping the record pointer
 * (R12) and the two cam records in R7-R9 and the DTC result in RL6 for
 * ivvt_meas.a66's arms, which jumped back into its shared tail popping
 * them; the table at 479EH (data_0xa0500.a66) still holds the arms'
 * offsets (nothing jumps through it now). Here the arms take the record
 * and the cam records and return the result. The record holds near
 * pointers: +0 the position, +2 its end, +4 the target, +6 the time
 * limit (a word), +8 the reference. state_ivvt and state_trip_ivvt are
 * words, as the assembly reads them. ivvt_cam_3.c calls it and reads
 * nothing afterwards (tools/callers.py). Replaces ivvt_elec.a66 and
 * ivvt_meas.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

typedef unsigned char u8;

void IVVT_CamMeas_Dispatch(const unsigned *rec) __asm__("IVVT_CAMMEAS_DISPATCH");
u8 _near IVVT_CamMeas_St0_Init(const unsigned *rec, unsigned m, unsigned s) __asm__("IVVT_CAMMEAS_ST0_INIT");
u8 _near IVVT_CamMeas_St1_WaitMove(const unsigned *rec, unsigned m, unsigned s) __asm__("IVVT_CAMMEAS_ST1_WAITMOVE");
u8 _near IVVT_CamMeas_St2_WaitSettle(const unsigned *rec, unsigned m, unsigned s)
    __asm__("IVVT_CAMMEAS_ST2_WAITSETTLE");
u8 _near IVVT_CamMeas_St3_Confirm(const unsigned *rec, unsigned m, unsigned s) __asm__("IVVT_CAMMEAS_ST3_CONFIRM");
u8 _near IVVT_CamMeas_St4_Timeout(const unsigned *rec, unsigned m, unsigned s) __asm__("IVVT_CAMMEAS_ST4_TIMEOUT");
u8 _near IVVT_CamMeas_St5_Done(const unsigned *rec, unsigned m, unsigned s) __asm__("IVVT_CAMMEAS_ST5_DONE");
void _near IVVT_CamMeas_Trip(void) __asm__("IVVT_CAMMEAS_TRIP");
_Bool Diag_IVVT_SetDTC_d61e(unsigned r) __asm__("DIAG_IVVT_SETDTC_D61E");
_Bool Set_IVVT_Trip_Avl(unsigned r12) __asm__("SET_IVVT_TRIP_AVL");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define B(p, k) (*(u8 *)((p) + (k)))
#define W(p, k) (*(unsigned *)((p) + (k)))
#define POS(r) (*(const u8 *)(r)[0])
#define END(r) (*(const u8 *)(r)[1])
#define TGT(r) (*(const u8 *)(r)[2])
#define TMAX(r) (*(const unsigned *)(r)[3])
#define REF(r) (*(const u8 *)(r)[4])
#define ST ZS_U16(state_ivvt)
#define TRIP ZS_U16(ivvt_in_1_struct_diag_mec_ivvt_state_trip_ivvt)
#define CAMMEAS ZS_U8(state_ivvt_cammeas)

/* the sub-state's time against the record's limit */
static _Bool timed_out(const unsigned *rec, unsigned m)
{
    return (unsigned)(t_dly_mes_ivvt - W(m, 0xDC)) >= TMAX(rec);
}

/* the next sub-state, timed from now, with the position to watch */
static void next(unsigned m, unsigned s, u8 pos, unsigned st)
{
    B(s, 0x16) = pos;
    W(m, 0xDC) = t_dly_mes_ivvt;
    W(m, 0xE0) = st;
}

u8 _near IVVT_CamMeas_St0_Init(const unsigned *rec, unsigned m, unsigned s)
{
    B(s, 0x16) = POS(rec);
    W(m, 0xDC) = t_dly_mes_ivvt;
    _putbit(1, lv_cam_ad_di_ivvt, 4);
    W(m, 0xE0) = 1;
    return 0;
}

u8 _near IVVT_CamMeas_St5_Done(const unsigned *rec, unsigned m, unsigned s)
{
    (void)rec;
    (void)m;
    (void)s;
    if (TRIP == 5) {
        _putbit(0, lv_cam_ad_di_ivvt, 4);
        _putbit(1, lv_cam_ad_di_ivvt, 5);
    }
    return 0;
}

u8 _near IVVT_CamMeas_St1_WaitMove(const unsigned *rec, unsigned m, unsigned s)
{
    if (timed_out(rec, m))
        W(m, 0xE0) = 4;
    else if (B(m, 0x14) >= (u8)sub_r12_13_ret_r4(POS(rec), c_cam_hys_ad_ivvt))
        next(m, s, TGT(rec), 2);
    return 0;
}

u8 _near IVVT_CamMeas_St2_WaitSettle(const unsigned *rec, unsigned m, unsigned s)
{
    if (timed_out(rec, m))
        W(m, 0xE0) = 4;
    else if (B(m, 0x14) <= (u8)Sat_Add_U8(TGT(rec), c_cam_hys_ad_ivvt))
        next(m, s, POS(rec), 3);
    return 0;
}

u8 _near IVVT_CamMeas_St3_Confirm(const unsigned *rec, unsigned m, unsigned s)
{
    (void)s;
    if (timed_out(rec, m)) {
        W(m, 0xE0) = 4;
    } else if (B(m, 0x14) >= (u8)sub_r12_13_ret_r4(POS(rec), c_cam_hys_ad_ivvt)) {
        W(m, 0xE0) = 5;
        return 0x30;
    }
    return 0;
}

u8 _near IVVT_CamMeas_St4_Timeout(const unsigned *rec, unsigned m, unsigned s)
{
    (void)rec;
    (void)s;
    W(m, 0xE0) = 5;
    return 0x31;
}

void _near IVVT_CamMeas_Trip(void)
{
    if (TST(lv_cam_ad_di_ivvt, 4)) {
        _putbit(0, lv_cam_ad_di_ivvt, 4);
        TRIP = 0;
    }
}

/* the position error integrated outside the band: its DTC result */
static u8 cam_dif(unsigned m, unsigned s)
{
    u8 band = B(s, 4);

    if (B(m, 0x14) > (u8)Sat_Add_U8(band, c_cam_hys_int_rst_diag_ivvt) ||
        B(m, 0x14) < (u8)sub_r12_13_ret_r4(band, c_cam_hys_int_rst_diag_ivvt)) {
        W(m, 0xD8) = Sat_Add_U16_FFFF(W(m, 0xD8), Abs_S16(MulDiv_S16_Sat((int)W(m, 0x3A), t_seg_av, 0x400)));
    } else {
        W(m, 0xD8) = 0;
        W(m, 0xDA) = Sat_Add_U16_FFFF(W(m, 0xDA), Mul_Shift_U16_Sat32(t_seg_av, c_cam_hys_int_rst_diag_ivvt, 10));
    }
    if (W(m, 0xD8) >= c_cam_dif_int_max_diag_ivvt || W(m, 0xDA) >= c_cam_dif_int_max_diag_ivvt) {
        u8 r = W(m, 0xD8) >= c_cam_dif_int_max_diag_ivvt ? 0x11 : 0x10;

        *(unsigned *)W(m, 0xDE) = W(m, 0xD8);
        W(m, 0xD8) = 0;
        W(m, 0xDA) = 0;
        return r;
    }
    return 0;
}

void IVVT_CamMeas_Dispatch(const unsigned *rec)
{
    unsigned m = ZS_U16(p_ivvt_cam_m);
    unsigned s = ZS_U16(p_ivvt_cam_s);
    u8 r = 0;

    if ((ST == 2 || ST == 4) && B(m, 0xE8) == 0 && !TST(lv_cam_ad_di_ivvt, 4)) {
        if (B(m, 0xE4) == 0) {
            W(s, 0x14) = 0;
            B(m, 0xE4) = 1;
        }
        /* the time spent inside the band (to 1770h) */
        CAMMEAS = (u8)sub_r12_13_ret_r4(POS(rec), REF(rec));
        if (B(s, 4) > CAMMEAS) {
            if (W(s, 0x14) < 0x1770)
                W(s, 0x14)++;
        } else {
            W(s, 0x14) = 0;
        }
        if (B(s, 0x0C) != 0 &&
            (B(s, 4) <= CAMMEAS ||
             W(s, 0x14) >= Get_IP_Word_3D_Table_DWord_XByte_YByte((const struct ip3d *)0x4788, n_32, toil)))
            r = cam_dif(m, s);
    } else {
        B(m, 0xE4) = 0;
    }
    B(m, 0xE3) = Diag_IVVT_SetDTC_d61e(r);
    r = 0;
    if (!TST(lv_diag_trip_avl_ivvt, 7)) {
        IVVT_CamMeas_Trip();
    } else {
        switch (W(m, 0xE0)) {
        case 0: r = IVVT_CamMeas_St0_Init(rec, m, s); break;
        case 1: r = IVVT_CamMeas_St1_WaitMove(rec, m, s); break;
        case 2: r = IVVT_CamMeas_St2_WaitSettle(rec, m, s); break;
        case 3: r = IVVT_CamMeas_St3_Confirm(rec, m, s); break;
        case 4: r = IVVT_CamMeas_St4_Timeout(rec, m, s); break;
        case 5: r = IVVT_CamMeas_St5_Done(rec, m, s); break;
        }
    }
    B(m, 0xE5) = Set_IVVT_Trip_Avl(r);
    if (ST == 2) {
        /* the end stop: at the end position within its hysteresis */
        u8 e = (u8)sub_r12_13_ret_r4(POS(rec), END(rec));

        CAMMEAS = e;
        if (B(s, 4) < e || B(m, 0x14) < e) {
            B(m, 0xE6) = 0;
        } else {
            CAMMEAS = (u8)Sat_Add_U8(e, c_cam_hys_end_act_ivvt);
            B(m, 0xE6) = B(s, 4) < CAMMEAS && B(m, 0x14) < CAMMEAS;
        }
    }
}
