/*
 * The homogeneous injection: the per-segment injection time ti_mv (tib
 * with the lambda adaptation, scaled by the correction factor ti_fac_cor
 * from warm-up, after-start, catalyst heating, idle or full load and the
 * roughness adaptation, less the purge adaptations, plus the wall film,
 * no less than c_ti_min and, after the start, than ti_as_min), its start
 * and end angles (soi, eoi), the per-cylinder start enrichments, the
 * battery dead time, and the scaled copies the injection outputs use
 * (x 3/4, x 4/3: the assembly's 32-bit multiply, with a range check that
 * no 16-bit value fails). Calc_TI_Inj_SOI_EOI ends by raising trap 67H
 * (EngOut_Scheduler, which runs on its own register bank). Replaces
 * ti_hom.a66. Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_TI_Hom_Base(void) __asm__("CALC_TI_HOM_BASE");
void Calc_AST_Enrich(void) __asm__("CALC_AST_ENRICH");
void Calc_TI_Inj_SOI_EOI(void) __asm__("CALC_TI_INJ_SOI_EOI");
void Calc_TI_Pos_WallFilm(void) __asm__("CALC_TI_POS_WALLFILM");
void Calc_TI_ADD_DLY_VB(void) __asm__("CALC_TI_ADD_DLY_VB");

void Calc_AST_Enrich_2(void) __asm__("CALC_AST_ENRICH_2");
void Calc_TI_ADD_WF(void) __asm__("CALC_TI_ADD_WF");
unsigned Calc_TI_Base_Map(void) __asm__("CALC_TI_BASE_MAP");
void Calc_TI_CAST(void) __asm__("CALC_TI_CAST");
void Calc_TI_FL(void) __asm__("CALC_TI_FL");
void Calc_TI_IS(void) __asm__("CALC_TI_IS");
void Calc_TI_RFU(void) __asm__("CALC_TI_RFU");
void Calc_TI_WUP(void) __asm__("CALC_TI_WUP");
void WallFilm_VO_Comp(void) __asm__("WALLFILM_VO_COMP");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define cdn lv_cdn_diag_maf_dif_ch_int
#define W(n) ZS_U16(n)
#define B(n) ZS_U8(n)

/* x 3/4 (bits 15..30 of x * 6000H) */
static unsigned x3_4(unsigned x)
{
    return (unsigned)(((unsigned long)x * 0x6000) >> 15);
}

void Calc_TI_Hom_Base(void)
{
    W(ti_inj_min_pw) = x3_4(0x32);
    B(lv_ti_f588) = tco <= c_tco_max_tipr_seq;
    B(lv_ti_f589) = c_tipr_end != 0;
    if (W(t_max_rest) != 0) {
        W(t_max_rest) = 0;
        tco_rest = tco;
    }
    B(lv_ti_f4a6) = tco;
    ti_cyl_sam = 0;
    ti1 = 0;
    ti_hom_bas_1 = 0;
    W(lv_ti_f8bc) = 0;
    soi = 0;
    eoi = 0x28;
    ti_fac_cor = 0x1000;
    cycnr_st_ast = 0;
    ti_cast = 0;
    _putbit(0, lv_ast, 1);
    _putbit(0, lv_ast, 2);
    _putbit(0, lv_ast, 3);
    _putbit(0, lv_ast, 4);
    _putbit(0, lv_ast, 0);
    ti_wup = 0x1000;
    tib = 0;
    ti_fl = 0;
    ti_cop = 0;
    _putbit(0, lv_iga_dif_max_er, 11);
    _putbit(0, lv_iga_dif_max_er, 13);
    _putbit(0, lv_iga_dif_max_er, 12);
    iga_cop = iga_bas_temp_cor + 0x80;
    fco_nr = 0;
    W(lv_ti_f89c) = 0;
    fco_word_1_ = 0;
    W(lv_ti_f8b6) = 0;
    W(lv_ti_f8b8) = 0;
}

void Calc_AST_Enrich(void)
{
    _putbit(1, lv_ast, 0);
    Get_IP_Byte_Y_Axis(CAL_AT(sstm_tkw_4_4), tco);
    Get_IP_Byte_X_Axis(CAL_AT(sst_tkw_st_ti_tkw_wl), tco_st);
    if (TST(lv_conf_mis, 10))
        B(lv_ti_f490) = Get_IP_Byte_3D_Table(CAL_AT(ip_ti_tco_wup_at__tco__tco_st));
    else
        B(lv_ti_f490) = Get_IP_Byte_3D_Table(CAL_AT(ip_ti_tco_wup__tco__tco_st));
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_tco_ip_ti_tco_wup_asr), tco);
    Get_IP_Byte_X_Axis(CAL_AT(ldp_tco_st_ip_ti_tco_wup_asr), tco_st);
    B(lv_ti_f491) = Get_IP_Byte_3D_Table(CAL_AT(ip_ti_tco_wup_asr__tco__tco_st));
    if (!TST(lv_maf_trim, 2)) {
        W(maf_wf_init) = 0;
        return;
    }
    W(lv_ti_f94e) = 0;
    _putbit(0, lv_maf_trim, 2);
    if (pwl_dly_ctr != 0)
        pwl_dly_ctr--;
}

/* the wall film's synchronous part: tib x factor (Q14), at most 7FFFH */
static unsigned sync(unsigned fac)
{
    unsigned r = Mul_Shift_U16_Sat32(tib, fac, 14);

    return x3_4(r > 0x7FFF ? 0x7FFF : r);
}

/* warm-up, after-start and (when idle) the idle or full-load part */
static void fac_wup_cast(void)
{
    if (TST(lv_ast, 0)) {
        Calc_TI_WUP();
        ti_fac_cor = ti_wup;
    } else {
        ti_fac_cor = 0x1000;
    }
    if (TST(lv_ast, 1)) {
        Calc_TI_CAST();
        ti_fac_cor += ti_cast;
    }
}

static void fac_ch_er(void)
{
    if (TST(lv_ch, 4))
        ti_fac_cor = Mul_Q15_Sat(ti_fac_cor, ti_ch);
    if (TST(lv_carb_err, 14))
        ti_fac_cor = Mul_Q15_Sat(ti_fac_cor, ti_er_ad);
}

static int clamp(int x, int hi)
{
    return x < 0 ? 0 : x > hi ? hi : x;
}

static void ti_fac(void)
{
    int pattern = B(msk_inj_cyl_ok) != 0 || W(lv_inj_pattern) != 0;

    if (TST(lv_act_aj, 9)) {
        fac_wup_cast();
        fac_ch_er();
    } else if (TST(lv_iga_dif_max_er, 11) && pattern) {
        if (TST(lv_n_max_isa_err, 1) && c_ti_cop_cor <= c_ti_vs_max_cor)
            ti_fac_cor = 0x1000 - c_ti_vs_max_cor;
        else
            ti_fac_cor = 0x1000 - c_ti_cop_cor;
    } else if (TST(lv_n_max_isa_err, 1)) {
        ti_fac_cor = 0x1000 - c_ti_vs_max_cor;
    } else if (pattern) {
        ti_fac_cor = 0x1000;
    } else {
        fac_wup_cast();
        if (TST(lv_dc_rbm, 10)) {
            Calc_TI_IS();
            ti_fac_cor = Sat_Add_S16_v2(ti_fac_cor, (int)((unsigned)ti_is_mmv << 4));
        } else {
            Calc_TI_FL();
            ti_fac_cor = Sat_Add_U16_FFFF(ti_fac_cor, ti_fl > ti_cop ? ti_fl : ti_cop);
        }
        fac_ch_er();
    }
}

void Calc_TI_Inj_SOI_EOI(void)
{
    unsigned ti, v;
    int s, e;

    Calc_TI_ADD_WF();
    WallFilm_VO_Comp();
    if (TST(cdn, 11))
        return;
    if (TST(lv_pl, 4)) {                        /* the start: the base map */
        ti_fl = 0;
        ti_fac_cor = 0x1000;
        ti = Calc_TI_Base_Map();
        ti_mv = ti;
        ti1 = ti;
    } else {
        Get_Byte_Y_Axis(CAL_AT(ldp_n_32_ti_dec_wf), n_32);
        W(ti_wf_inc) = x3_4(Read_Word_Far(CAL_AT(id_ti_inc_wf__n_32)));
        W(ti_wf_dec) = x3_4(Read_Word_Far(CAL_AT(id_ti_dec_wf__n_32)));
        W(ti_n_pos_rg) = x3_4(Read_Word_Far(CAL_AT(id_ti_n_pos_rg__n_32)));
        W(ti_wf_sync0) = sync(W(wf_sync_fac0));
        W(ti_wf_sync1) = sync(W(wf_sync_fac1));
        if (cycnr_st_ast != 0xFFFF)
            cycnr_st_ast++;
        ti_fac();

        if (TST(lv_conf_mis, 0)) {
            ti = Mul_Q15_Sat(tib, W(ti_fac_mis));
        } else {
            ti = tib;
            lam_bank_1_lam_up_ti_ad_add_mmv_rel =
                Clamp_S16_SignedLimit(MulDiv_Round_S16(c_ti_n_ad_add_max, ti_co_is, n_C93C), c_ti_ad_add_max);
        }
        ti = Sat_Add_S16_v2(ti, lam_bank_1_lam_up_ti_ad_add_mmv_rel);
        ti = Mul_Shift_U16_Sat32(ti, ti_fac_cor, 12);
        ti = Sat_Sub_U16(ti, ti_add_ad_cp_1);
        ti = Sat_Sub_U16(ti, ti_add_ad_diagcp);
        ti = Sat_Add_S16_v2(ti, ti_add_wf);
        ti = Sat_Add_S16_v2(ti, ti_add_wf_vo);
        if (ti <= c_ti_min) {
            _putbit(1, lv_maf_trim, 3);
            _putbit(1, lv_maf_trim, 4);
            ti = c_ti_min;
        } else {
            _putbit(0, lv_maf_trim, 3);
            _putbit(0, lv_maf_trim, 4);
        }
        if (TST(lv_ast, 3)) {                   /* after the start: at least ti_as_min */
            W(ti_as_min) = Sat_Sub_U16(ti1, W(ti_as_min_base));
            if (ti >= W(ti_as_min))
                _putbit(0, lv_ast, 3);
            else
                ti = W(ti_as_min);
        }
        ti_mv = ti;
        ti1 = ti;
    }

    /* the cylinders' start enrichments */
    Calc_TI_RFU();
    W(ti_as_cyl0) = Read_MulDiv_MD(ti_rfu, B(ti_as_0_)) >> 1;
    W(ti_as_cyl1) = Read_MulDiv_MD(ti_rfu, B(ti_as_1_)) >> 1;
    W(ti_as_cyl2) = Read_MulDiv_MD(ti_rfu, B(ti_as_2_)) >> 1;
    W(ti_as_cyl3) = Read_MulDiv_MD(ti_rfu, B(ti_as_3_)) >> 1;
    ti_mv = Sat_Add_U16_FFFF(ti_mv, W(ti_mv_add));

    /* start and end of injection */
    if (cam_err_lih != 0) {
        e = 0x28;
        s = c_soi_cam_diag;
    } else {
        if (TST(lv_pl, 4)) {
            e = 0x28;
            Get_IP_Byte_Y_Axis(CAL_AT(sst_n_kf_ebw_st), n_32);
            Get_IP_Word_X_Axis(CAL_AT(sst_ti_kf_ebw_st), ti_mv);
            s = Get_IP_Byte_3D_Table(CAL_AT(ip_soi_st__n__ti_mv));
        } else {
            int cam = (int)c_cam_ini_in - (int)ivvt_in_1_struct_pos_ivvt_cam;

            Get_IP_Byte_Y_Axis(CAL_AT(sstm_n_3_3), n_32);
            Get_IP_Word_X_Axis(CAL_AT(sstm_ti_4_3), ti_mv);
            if (n_32 > c_eoi_n_max) {
                e = 0x28;
            } else {
                e = Get_IP_Byte_2D_Table(CAL_AT(ip_eoi__n));
                e = clamp(e - (cam >> 4) - soi_as, 0x28);
            }
            s = Get_IP_Byte_3D_Table(CAL_AT(ip_soi__n__ti_mv));
            s -= ZS_S8(soi_cam_cor);
            s -= Mul_S16_Q9_Sat(cam, Get_IP_Byte_3D_Table(CAL_AT(ip_fac_soi_ivvt__n_32__ti_mv))) >> 4;
            if (!TST(lv_ct, 0)) {
                soi_ast = 0x80;
            } else {
                soi_ast = Get_IP_Byte_2D_Table_DWord_YWord(IP2D(0x5BAE), cycnr_st_ast);
                s -= (int)soi_ast - 0x80;
            }
        }
        s = clamp(s - soi_as, 100);
    }
    soi = clamp(s, 0xFF);
    eoi = clamp(e, 0xFF);
    ti_hom_bas_1 = x3_4(ti1);

    _int166(0x67);                              /* EngOut_Scheduler */
    v = ((unsigned *)0xFA1A)[seg_nr];
    ti_cyl_sam = v > 0xBFFF ? 0xFFFF : (unsigned)(((unsigned long)v * 0xAAAA) >> 15);
}

void Calc_TI_Pos_WallFilm(void)
{
    Get_Byte_Y_Axis(CAL_AT(ldp_tco_id_ti_tco_neg_wf), tco);
    W(wf_sync_fac1) = Read_Word_Far(CAL_AT(id_ti_tco_pos_wf__tco));
    W(wf_sync_fac0) = Read_Word_Far(CAL_AT(id_ti_tco_neg_wf__tco));
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_tco_ip_ti_lgrd_ast), tco);
    W(ti_as_min_base) = Get_IP_Word_2D_Table(CAL_AT(ip_ti_lgrd_ast__tco));
    Get_IP_Byte_Y_Axis(CAL_AT(sstm_tkw_4_4), tco);
    B(soi_cam_cor) = Get_IP_Byte_2D_Table(CAL_AT(ip_soi_tco__tco)) - 0x80;
    if (TST(lv_ast, 0))
        Calc_AST_Enrich_2();
}

void Calc_TI_ADD_DLY_VB(void)
{
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_vb_1), vb);
    W(ti_mv_add) = (unsigned)Get_IP_Byte_2D_Table(CAL_AT(ip_ti_add_dly__vb)) << 3;
    W(ti_inj_ext) = x3_4(W(ti_mv_add));
}
