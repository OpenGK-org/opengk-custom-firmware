/*
 * Knock control: the per-cylinder ignition retard and its adaptation, the
 * knock sensor's window, integrator, filter and gain commands, the noise
 * level and its threshold; the state's init, the adaptation maps' init and
 * the sensor gains' restore from the NVM block (5D2H, four bytes and their
 * sum at 5D6H). Replaces knk_iga.a66.
 *
 * Per cylinder (cyl_id_knk, 0-3): the retard at 0CBFAH (x256, 8000h
 * neutral), its step at 0CC02H, the limit at 0CC0AH, the noise level at
 * 0CBF2H, the event index at 0C309H, the threshold at 0C310H, the
 * adaptation at 0C2FDH, the adaptation maps (60 bytes each) from 0F395H.
 * The cylinder counter (ctr_cyl_knk) is read again where the assembly
 * read it again. The assembly's last switch kept whatever R8 held for a
 * cylinder id above 3; the C keeps the step there (ids above 3 aren't
 * tested). Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"

void Init_Knock_State(void) __asm__("INIT_KNOCK_STATE");
void Init_IGA_Knk_Adapt(void) __asm__("INIT_IGA_KNK_ADAPT");
void Restore_Knks_Gain_NVM(void) __asm__("RESTORE_KNKS_GAIN_NVM");
void Calc_IGA_Adj_Knk(void) __asm__("CALC_IGA_ADJ_KNK");
void Dec_IGA_Knk_Diag_Dly(void) __asm__("DEC_IGA_KNK_DIAG_DLY");

void Get_Byte_X_Axis(unsigned off, unsigned pag, unsigned x) __asm__("GET_BYTE_X_AXIS");
void Get_Byte_Y_Axis(unsigned off, unsigned pag, unsigned x) __asm__("GET_BYTE_Y_AXIS");
unsigned Read_Byte_Far(unsigned off, unsigned pag) __asm__("READ_BYTE_FAR");
unsigned Read_Byte_Far_Scaled(unsigned off, unsigned pag) __asm__("READ_BYTE_FAR_SCALED");
unsigned Add_Clamp_U8(unsigned a, unsigned b) __asm__("ADD_CLAMP_U8");
unsigned SignByBit7_fe0f(unsigned a, unsigned b) __asm__("SIGNBYBIT7_FE0F");
unsigned Interp_U16(unsigned x0, unsigned x1, unsigned frac) __asm__("INTERP_U16");
unsigned Sat_Sub_S16_v2(unsigned a, unsigned b) __asm__("SAT_SUB_S16_V2");
unsigned Abs_S16_Simple(int x) __asm__("ABS_S16_SIMPLE");
void Diag_Knks_Cond(void) __asm__("DIAG_KNKS_COND");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define U8(n)  ZS_U8(n)
#define U16(n) ZS_U16(n)
#define BA(a)  ((unsigned char *)(a))
#define WA(a)  ((unsigned *)(a))
#define AVL    lv_cam_ad_avl_nvmy_ivvt

#define NL      WA(0xCBF2)      /* noise level, x256 */
#define NL_HI   BA(0xCBF3)      /*   its high byte, at 2 * cyl */
#define RET     WA(0xCBFA)      /* retard, 8000h neutral */
#define STEP    WA(0xCC02)
#define STEP_HI BA(0xCC03)
#define LIM     WA(0xCC0A)
#define ADP     BA(0xC2FD)
#define GAIN_AD BA(0xC304)
#define EVT     BA(0xC309)
#define THD     BA(0xC310)
#define KNK     WA(0xFBB4)      /* the knock intensity, at 2 * cyl */
#define KNK_HI  BA(0xFBB5)
#define WIN_LO  BA(0xF60C)
#define WIN_HI  BA(0xF610)
#define CMD_GN  BA(0xF618)
#define CMD_IT  BA(0xF61C)
#define CMD_FL  BA(0xF620)

#define CTR_CYL (*(volatile unsigned char *)ctr_cyl_knk__addr)

/* the knock pulse or a crank/cam fault, as the assembly tested it twice */
static _Bool degraded(void)
{
    return TST(lv_dur_igc_0_err, 8) || U8(crank_tim_6) != 0 || U8(cam_err_lih) != 0 || U8(lv_knk_c2fa) != 0;
}

void Init_Knock_State(void)
{
    unsigned i;

    U16(cycnr_ad2_inc_knk) = c_cycnr_ad2_inc_knk;
    U16(cycnr_ad2_dec_knk) = c_cycnr_ad2_dec_knk;
    U8(iga_mv_knk) = 0x80;
    U8(iga_mv_adj_knk) = 0x80;
    U8(hold_iga_knk) = 4;
    U8(dly_iga_adj_knk_diag) = 0;
    U8(t_tps_tra_knk) = 0;
    U16(ctr_ad2_inc_knk) = 0;
    U8(flags_knk_cyl_chg) = 0;
    U16(ctr_ad2_dec_knk) = 0;
    U8(lv_knk_c2fa) = 0;
    U8(ctr_knk_ad_cyc) = 0;
    for (i = 0; i < 4; i++) {
        NL[i] = (unsigned)c_knk_thd_max << 8;
        THD[i] = 0xFF;
        STEP[i] = 0x8000;
        RET[i] = 0x8000;
        LIM[i] = 0x8000;
        ADP[i] = 0x80;
        EVT[i] = 0;
        CMD_GN[i] = 0;
    }
    U8(lv_knk_f614) = 0xE0;
    U8(lv_knk_f615) = 0xE0;
    U8(lv_knk_f616) = 0xE0;
    U8(lv_knk_f617) = 0xE0;
}

void Init_IGA_Knk_Adapt(void)
{
    unsigned i;

    for (i = 0; i < 0x3C; i++) {
        BA(0xF395)[i] = 0x80;
        BA(0xF3D1)[i] = 0x80;
        BA(0xF40D)[i] = 0x80;
        BA(0xF449)[i] = 0x80;
    }
    U8(iga_ad2_knk) = 0x80;
    for (i = 0; i < 4; i++)
        GAIN_AD[i] = 0;
}

void Restore_Knks_Gain_NVM(void)
{
    unsigned i;

    if (!TST(lv_pl, 12) && !TST(can_fd58, 2) && nvm_sum(0x5D2, 4) == NVM_U16(0x5D6)) {
        for (i = 0; i < 4; i++)
            GAIN_AD[i] = NVM_U8(0x5D2 + i);
        return;
    }
    for (i = 0; i < 4; i++)
        GAIN_AD[i] = 0;
}

void Dec_IGA_Knk_Diag_Dly(void)
{
    if (U8(dly_iga_adj_knk_diag) != 0)
        U8(dly_iga_adj_knk_diag)--;
}

/* the knock window of a load zone: begin and end from the maps, base added;
   a window that isn't open gets the default */
#define WINDOW(z, base)                                                                     \
    do {                                                                                    \
        WIN_LO[z] = (unsigned char)(Read_Byte_Far_Scaled(CAL_AT(id_knkwb_##z##__n__maf)) + (base)); \
        WIN_HI[z] = (unsigned char)(Read_Byte_Far_Scaled(CAL_AT(id_knkwe_##z##__n__maf)) + (base)); \
        if (WIN_HI[z] <= WIN_LO[z]) {                                                       \
            WIN_LO[z] = (base) + 2;                                                         \
            WIN_HI[z] = (base) + 9;                                                         \
        }                                                                                   \
    } while (0)

/* the sensor commands of a cylinder: integrator, filter and gain (the map
   plus the adaptation, 3Fh and above the maximum, BFh) */
#define COMMANDS(c)                                                                          \
    do {                                                                                     \
        unsigned char g;                                                                     \
        CMD_IT[c] = (unsigned char)Read_Byte_Far_Scaled(CAL_AT(id_itc_knk_##c##__n__maf)) | 0xC0; \
        Get_Byte_Y_Axis(CAL_AT(ldpm_n_fil_frq_knk), U8(n_knk));                              \
        CMD_FL[c] = (unsigned char)Read_Byte_Far(CAL_AT(id_fil_frq_knk_##c##__n));            \
        g = (unsigned char)Add_Clamp_U8(Get_IP_Byte_3D_Table(CAL_AT(ip_gain_knk_##c##__n__maf)), \
                                        (unsigned)(int)(signed char)GAIN_AD[c]);             \
        CMD_GN[c] = g >= 0x3F ? 0xBF : (unsigned char)(0x80 | g);                            \
    } while (0)

void Calc_IGA_Adj_Knk(void)
{
    unsigned d, max, acc, r7, r8, r9;
    unsigned char cyl, *p;
    _Bool bad;

    /* the operating point, with hysteresis */
    d = U8(n_32) > U8(n_knk) ? U8(n_32) - U8(n_knk) : U8(n_knk) - U8(n_32);
    if (d >= c_n_iga_hys_knk)
        U8(n_knk) = U8(n_32);
    d = U8(lv_iga_cc2b) > U8(maf_knk) ? U8(lv_iga_cc2b) - U8(maf_knk) : U8(maf_knk) - U8(lv_iga_cc2b);
    if (d >= c_maf_iga_hys_knk)
        U8(maf_knk) = U8(lv_iga_cc2b);

    /* the control's enable: the load above its minimum by speed and coolant */
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_3_9), U8(n_32));
    Get_IP_Byte_X_Axis(CAL_AT(ldp_tco__maf_min_knk), U8(tco));
    _putbit(!TST(lv_cdn_diag_maf_dif_ch_int, 11) && !TST(lv_pl, 4) && TST(can_fd58, 9) &&
                Get_IP_Byte_3D_Table(CAL_AT(ip_maf_min_knk__n__tco)) <= U8(maf_knk),
            AVL, 5);

    U8(cyl_id_knk) = CTR_CYL;
    cyl = U8(cyl_id_knk);

    Get_Byte_Y_Axis(CAL_AT(ldpm_n_knkwb), U8(n_knk));
    Get_Byte_X_Axis(CAL_AT(ldpm_maf_knkwb), U8(maf_knk));
    switch (U8(idx_knk_load_zone)) {
    case 0: WINDOW(0, 0x14); break;
    case 1: WINDOW(1, 0x32); break;
    case 2: WINDOW(2, 0x50); break;
    case 3: WINDOW(3, 0x6E); break;
    }

    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_2_9), U8(n_knk));
    Get_IP_Byte_X_Axis(CAL_AT(ldpm_maf_1_9), U8(maf_knk));
    switch (CTR_CYL) {
    case 0: COMMANDS(0); break;
    case 1: COMMANDS(1); break;
    case 2: COMMANDS(2); break;
    case 3: COMMANDS(3); break;
    }

    /* the adaptation map cell of this cylinder and event */
    Get_Byte_Y_Axis(CAL_AT(ldpm_n_iga_ad), U8(n_knk));
    Get_Byte_X_Axis(CAL_AT(ldpm_maf_iga_ad), U8(maf_knk));
    U8(idx_knk_event) = (unsigned char)(U8(ip_idx) * 6U + U8(knk_idx_base));
    p = BA(0xF395U + cyl * 60U + U8(idx_knk_event));
    if (EVT[cyl] != U8(idx_knk_event)) {
        U8(flags_knk_cyl_chg) |= (unsigned char)(1U << (cyl & 15));
        EVT[cyl] = U8(idx_knk_event);
    }
    _putbit(0, AVL, 11);
    U16(ctr_ad2_inc_knk) &= ~(3U << ((cyl * 2U) & 15));

    if (!TST(AVL, 5)) {
        U8(hold_iga_knk) = 4;
        r8 = 0x8000;
        acc = (unsigned)ADP[cyl] << 8;
        if (!TST(lv_iga_tra_knk, 2)) {
            acc += c_iga_lgrd_3;
            if (acc > 0x8000)
                acc = 0x8000;
        }
        goto store;
    }

    Get_Byte_Y_Axis(CAL_AT(ldpm_n_4_9), U8(n_knk));
    U8(step_iga_dec_knk) = (unsigned char)Read_Byte_Far(CAL_AT(id_iga_dec_knk_1__n));
    U8(iga_dec_knk_2) = (unsigned char)Read_Byte_Far(CAL_AT(id_iga_dec_knk_2__n));
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_fil_frq_knk), U8(n_32));
    Get_IP_Byte_X_Axis(CAL_AT(ldpm_maf_1_9), U8(lv_iga_cc2b));
    U8(iga_adj_knk_max_diag) = Get_IP_Byte_3D_Table(CAL_AT(ip_iga_max_knk__n__maf));

    /* the retard's limit */
    bad = degraded();
    _putbit(bad, AVL, 13);
    if (bad)
        max = (unsigned)(int)(signed char)SignByBit7_fe0f((unsigned)(int)ZS_S8(iga_adj_knk_max_diag),
                                                          U8(fac_iga_max_knk)) << 8;
    else
        max = (unsigned)(int)ZS_S8(iga_adj_knk_max_diag) << 8;
    if (TST(lv_ch, 3) && !TST(lv_err_tps_det, 2))
        max = max - ((unsigned)(int)ZS_S8(lv_lam_c32b) << 8) + 0x8000;
    else
        max += 0x8000;
    if (max > 0x8000)
        max = 0x8000;
    U8(iga_adj_max_knk) = (unsigned char)(max >> 8);

    if (TST(AVL, 14))
        acc = RET[cyl] + ((U8(iga_ad2_knk) + 0x80U) << 8);
    else
        acc = 0x8000;
    LIM[cyl] = acc;
    if (acc <= max) {
        r8 = 0x8000;
        acc = max;
        U8(hold_iga_knk) = 0;
        goto store;
    }

    bad = degraded();
    _putbit(bad, AVL, 13);
    if (bad) {
        U8(dly_iga_adj_knk_diag) = 3;
        r8 = (STEP_HI[cyl * 2] - (unsigned)U8(step_iga_dec_knk)) << 8;
        if ((unsigned)(acc + r8 + 0x8000) > max) {
            acc += 0x8000 + r8;
        } else {
            r8 = 0x8000 + max - acc;
            acc = max;
        }
        U8(hold_iga_knk) = 0;
        goto store;
    }

    if (U8(hold_iga_knk) != 0) {
        U8(hold_iga_knk)--;
        r8 = 0x8000;
    } else {
        unsigned k = KNK_HI[cyl * 2];

        r8 = THD[cyl];
        if (k >= r8) {
            _putbit(1, AVL, 11);
            if (k > r8 * 2) {
                r8 = (unsigned)U8(iga_dec_knk_2) << 8;
                U16(ctr_ad2_inc_knk) |= 2U << ((cyl * 2U) & 15);
            } else {
                r8 = (unsigned)U8(step_iga_dec_knk) << 8;
                U16(ctr_ad2_inc_knk) |= 1U << ((cyl * 2U) & 15);
            }
            r8 = STEP[cyl] - r8;
        } else {
            r8 = STEP[cyl];
            if (!TST(lv_iga_tra_knk, 2)) {
                Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_fil_frq_knk), U8(n_32));
                r8 += Get_IP_Word_2D_Table(CAL_AT(ip_iga_inc_knk__n));
                if (r8 > 0x8000)
                    r8 = 0x8000;
            }
        }
        /* the step within its band around the mean */
        {
            unsigned mv = (unsigned)U8(iga_mv_knk) << 8, band = (unsigned)c_iga_dif_min_max_knk << 8;

            if (r8 > mv) {
                if (r8 - mv > band) {
                    r8 = (U8(iga_mv_knk) + (unsigned)c_iga_dif_min_max_knk) << 8;
                    if (U8(dly_iga_adj_knk_diag) < 0xC8)
                        U8(dly_iga_adj_knk_diag) = 0xC8;
                }
            } else if (mv - r8 > band) {
                r8 = (U8(iga_mv_knk) - (unsigned)c_iga_dif_min_max_knk) << 8;
                if (U8(dly_iga_adj_knk_diag) < 0xC8)
                    U8(dly_iga_adj_knk_diag) = 0xC8;
            }
        }
    }
    {
        unsigned t = acc + r8 - 0x8000;

        if (t < max) {
            r8 = 0x8000 - acc + max;
            acc = max;
        } else {
            acc = t;
        }
    }

store:
    STEP[cyl] = r8;
    ADP[cyl] = (unsigned char)(acc >> 8);
    acc = RET[cyl];

    /* the adaptation map */
    Get_Byte_Y_Axis(CAL_AT(ldpm_n_iga_ad), U8(n_knk));
    bad = (lv_dur_igc_0_err & 0x1FF) != 0 || (lv_cam_err & 0x7C0F) != 0 || (lv_lam_lim_1_err & 0x2083) != 0 ||
          U8(crank_tim_6) != 0 || U8(cam_err_lih) != 0 || (lv_diag_trip_avl_ivvt & 0x38) != 0;
    _putbit(bad, AVL, 15);
    if (!bad && c_swi_ad_knk == 0 && TST(AVL, 5) && !TST(AVL, 6) && !TST(AVL, 7) &&
        U8(dly_iga_adj_knk_diag) == 0 &&
        (unsigned char)Read_Byte_Far(CAL_AT(id_maf_min_ad_knk__n)) <= U8(lv_iga_cc2b)) {
        unsigned char bit = (unsigned char)(1U << (cyl & 15));
        unsigned k = (unsigned)c_iga_ad1_lgrd_knk << 6;

        _putbit(1, AVL, 8);
        if (U8(hold_iga_knk) != 0) {
            acc = (unsigned)*p << 8;
            U8(flags_knk_cyl_chg) &= (unsigned char)~bit;
        } else if (U8(flags_knk_cyl_chg) & bit) {
            /* the cell changed: towards it */
            r8 = (unsigned)*p << 8;
            if (acc > r8) {
                acc = Sat_Sub_U16(acc, k);
                if (acc < r8) {
                    acc = r8;
                    U8(flags_knk_cyl_chg) &= (unsigned char)~bit;
                }
            } else {
                acc += k;
                if (acc > r8) {
                    acc = r8;
                    U8(flags_knk_cyl_chg) &= (unsigned char)~bit;
                }
            }
        } else {
            Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_fil_frq_knk), U8(n_32));
            r7 = Get_IP_Word_2D_Table(CAL_AT(ip_iga_inc_knk__n));
            if ((r8 >> 8) > c_iga_ad1_thd_inc_knk) {
                r7 = Read_MulDiv_MD(r7, c_iga_ad1_fac_inc_knk);
                if (r7 == 0)
                    r7 = 1;
                acc += r7;
                if (acc >= 0x8000)
                    acc = 0x8000;
                *p = (unsigned char)(acc >> 8);
            } else {
                r9 = (c_iga_ad1_thd_dec_knk + 0x80U - U8(step_iga_dec_knk)) << 8;
                if (r8 < r9 && r9 < (unsigned)c_iga_ad1_thd_inc_knk << 8) {
                    if (r8 < r9 - ((unsigned)c_iga_ad1_thd_fast_knk << 8))
                        r7 = Mul_Frac_U16_Sat(r7, (unsigned)c_iga_ad1_fac_fast_knk << 2);
                    else
                        r7 = Read_MulDiv_MD(r7, c_iga_ad1_fac_dec_knk);
                    if (r7 == 0)
                        r7 = 1;
                    acc -= r7;
                    r7 += STEP[cyl];
                    if (r7 > 0x8000)
                        r7 = 0x8000;
                    STEP[cyl] = r7;
                }
                *p = (unsigned char)(acc >> 8);
            }
        }
    } else {
        unsigned k = (unsigned)c_iga_ad1_lgrd_knk << 6;

        _putbit(0, AVL, 8);
        r8 = (unsigned)*p << 8;
        if (acc > r8) {
            acc -= k;
            if (acc < r8)
                acc = r8;
        } else {
            acc += k;
            if (acc > r8)
                acc = r8;
        }
    }
    RET[cyl] = acc;

    /* the means over the cylinders, the second adaptation */
    if (U8(cyl_id_knk) == 0) {
        unsigned i;

        acc = r7 = r9 = 0;
        for (i = 0; i < 4; i++) {
            acc += RET[i] >> 2;
            r7 += STEP[i] >> 2;
            r9 += ADP[i];
        }
        r8 = 4;
        U8(iga_mv_knk) = (unsigned char)(r7 >> 8);
        U8(iga_mv_adj_knk) = (unsigned char)(r9 >> 2);
        if (TST(AVL, 8) && TST(AVL, 12)) {
            _putbit(1, AVL, 9);
            if (acc >= (unsigned)c_iga_ad2_thd_inc_knk << 8) {
                U16(cycnr_ad2_dec_knk) = c_cycnr_ad2_dec_knk;
                if (U16(cycnr_ad2_inc_knk) != 0) {
                    U16(cycnr_ad2_inc_knk)--;
                } else {
                    U16(cycnr_ad2_inc_knk) = c_cycnr_ad2_inc_knk;
                    if (U8(iga_ad2_knk) < 0x80)
                        U8(iga_ad2_knk)++;
                }
            } else if (acc <= (unsigned)c_iga_ad2_thd_dec_knk << 8) {
                U16(cycnr_ad2_inc_knk) = c_cycnr_ad2_inc_knk;
                if (U16(cycnr_ad2_dec_knk) != 0) {
                    U16(cycnr_ad2_dec_knk)--;
                } else {
                    U16(cycnr_ad2_dec_knk) = c_cycnr_ad2_dec_knk;
                    if (U8(iga_ad2_knk) > c_iga_ad2_max_knk)
                        U8(iga_ad2_knk)--;
                }
            }
        } else {
            _putbit(0, AVL, 9);
        }
    }

    /* speed and throttle transients */
    Get_Byte_Y_Axis(CAL_AT(ldpm_n_iga_ad), U8(n_knk));
    d = (unsigned char)Read_Byte_Far(CAL_AT(id_n_grd_max_knk__n));
    _putbit(Abs_S16_Simple(ZS_S8(n_grd)) >= d, AVL, 6);
    Get_Byte_Y_Axis(CAL_AT(sstm_n_6_4), U8(n_knk));
    if ((unsigned char)Read_Byte_Far(CAL_AT(id_tps_grd_tra_knk__n)) < U8(lv_tps_f4b6) && TST(lv_err_tps_det, 3)) {
        Get_Byte_Y_Axis(CAL_AT(sstm_n_6_4), U8(n_knk));
        U8(t_tps_tra_knk) = (unsigned char)Read_Byte_Far(CAL_AT(id_cycnr_fac_tra_knk__n));
    }
    if (U8(t_tps_tra_knk) != 0) {
        U8(t_tps_tra_knk)--;
        _putbit(1, AVL, 7);
    } else {
        _putbit(0, AVL, 7);
    }

    /* the noise level: towards the knock intensity, held after knock */
    {
        unsigned sh = (cyl * 2U) & 15, m = 3U << sh;

        r7 = KNK[cyl];
        if (TST(AVL, 11)) {
            if ((U16(ctr_ad2_dec_knk) & m) != m) {
                r7 = NL[cyl];
                if (U16(ctr_ad2_dec_knk) & (1U << sh))
                    U16(ctr_ad2_dec_knk) |= 1U << ((cyl * 2U + 1U) & 15);
                else
                    U16(ctr_ad2_dec_knk) |= 1U << sh;
            }
        } else {
            U16(ctr_ad2_dec_knk) &= ~m;
        }
    }
    if (TST(AVL, 6) || TST(AVL, 7))
        NL[cyl] = Interp_U16(NL[cyl], r7, (unsigned)c_nl_crlc_tra << 8);
    else
        NL[cyl] = Interp_U16(NL[cyl], r7, (unsigned)c_nl_crlc << 8);

    /* the sensor gains' adaptation to the reference noise level */
    _putbit(TST(AVL, 5) && !TST(AVL, 7) && !TST(AVL, 6) && NL_HI[cyl * 2] > c_nl_min_diag &&
                U8(n_32) > c_knk_ad_n_min && U8(n_32) < c_knk_ad_n_max && !TST(lv_dur_igc_0_err, 8),
            AVL, 10);
    if (TST(AVL, 10)) {
        if (U8(ctr_knk_ad_cyc) >= c_knk_ad_ctr) {
            Get_IP_Byte_Y_Axis(CAL_AT(ldp_n_32_nl_knk_ad), U8(n_32));
            U16(nl_knk_ad_ref) = Get_IP_Word_2D_Table(CAL_AT(ip_nl_knk_ad));
            U8(idx_knk_nl_ad) = 0;
            do {
                unsigned char i = U8(idx_knk_nl_ad);

                if (Abs_S16_Simple((int)Sat_Sub_S16_v2(NL[i], U16(nl_knk_ad_ref))) > c_nl_knk_ad_thd) {
                    if (NL[i] > U16(nl_knk_ad_ref)) {
                        if ((signed char)GAIN_AD[i] < (signed char)c_knk_cmd_gain_ad_max)
                            GAIN_AD[i]++;
                    } else if ((signed char)GAIN_AD[i] > (signed char)c_knk_cmd_gain_ad_min) {
                        GAIN_AD[i]--;
                    }
                }
                U8(idx_knk_nl_ad)++;
            } while (U8(idx_knk_nl_ad) < 4);
            U8(ctr_knk_ad_cyc) = 0;
        } else {
            U8(ctr_knk_ad_cyc)++;
        }
    }

    /* the knock threshold */
    Get_Byte_Y_Axis(CAL_AT(ldpm_n_2_9), U8(n_knk));
    if (NL_HI[cyl * 2] < c_nl_min) {
        d = Read_Byte_Far(CAL_AT(id_knk_thd_add__n));
        r7 = (unsigned char)Add_Clamp_U8(c_nl_min, (unsigned)(int)(signed char)d);
    } else {
        d = Read_Byte_Far(CAL_AT(id_knk_thd_add__n));
        r7 = (unsigned char)Add_Clamp_U8(NL_HI[cyl * 2], (unsigned)(int)(signed char)d);
    }
    Get_Byte_Y_Axis(CAL_AT(ldpm_n_2_9), U8(n_knk));
    Get_Byte_X_Axis(CAL_AT(ldpm_maf_1_9), U8(maf_knk));
    switch (U8(cyl_id_knk)) {
    case 0: r8 = (unsigned char)Read_Byte_Far_Scaled(CAL_AT(id_fac_thd_knk_0__n__maf)); break;
    case 1: r8 = (unsigned char)Read_Byte_Far_Scaled(CAL_AT(id_fac_thd_knk_1__n__maf)); break;
    case 2: r8 = (unsigned char)Read_Byte_Far_Scaled(CAL_AT(id_fac_thd_knk_2__n__maf)); break;
    case 3: r8 = (unsigned char)Read_Byte_Far_Scaled(CAL_AT(id_fac_thd_knk_3__n__maf)); break;
    }
    r7 = (unsigned)(r7 * r8) >> 5;
    if (TST(AVL, 6))
        r7 = (unsigned)(c_fac_tra_knk * r7) >> 5;
    if (r7 > c_knk_thd_max)
        r7 = c_knk_thd_max;
    THD[cyl] = (unsigned char)r7;
    Diag_Knks_Cond();
}
