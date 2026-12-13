/*
 * The injection's base time and its enrichments: the start (Calc_TI_Base_Map:
 * the cranking map by speed and start temperature, its decay over the
 * cycles, the crank-fault factor, the warm-restart and altitude factors,
 * at least c_ti_min), the warm-up (ti_wup, x 1000H, with the fuel-
 * evaporation share when it is enabled), the after-start (ti_cast), and
 * the base time tib from the air mass (the catalyst-protection factors,
 * or the idle / part-load correction with the IVVT one). The assembly's
 * 32-bit multiplies (mul32) take values that fit 16 bits here, so they are
 * the plain products. Replaces ti_cast.a66. Callers read R4 after
 * Calc_TI_Base_Map only (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "tables.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/ti/ti.h"
#include "bits.h"

#define cdn lv_cdn_diag_maf_dif_ch_int
#define AT FLAG(lv_conf_tcu_can)
#define B(n) ZS_U8(n)

/* a x b x c (bytes, the first two widened) */
static unsigned long mul3(unsigned char a, unsigned char b, unsigned char c)
{
    return (unsigned long)((unsigned)a * b) * c;
}

void Calc_TI_WUP(void)
{
    unsigned char k, f;
    unsigned evap, w;

    map_amp_dif = Sat_Sub_U16(amp, map);
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32__ti_wup), n_32);
    Get_IP_Byte_X_Axis(CAL_AT(sstm_lm_6_4), B(maf_word_byte_1_));
    if (AT)
        k = Get_IP_Byte_3D_Table(CAL_AT(ip_ti_wup_at__n__maf));
    else
        k = Get_IP_Byte_3D_Table(CAL_AT(ip_ti_wup__n__maf));
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_maf_fac_alti_ip_ti_fac_wup), maf_fac_alti_mmv);
    Get_IP_Byte_X_Axis(CAL_AT(ldp_tco_fac_alti_ip_ti_fac_wup), tco_st);
    /* the fuel-evaporation share, by coolant and vehicle speed, and speed
       and the manifold pressure's distance to ambient */
    evap = (unsigned)(mul3(Get_IP_Byte_3D_Table_DWord_XByte_YByte(IP3D(ip3d_ti_vo_wup__near), tco, vo),
                           Get_IP_Byte_3D_Table_DWord_XWord_YByte(IP3D(ip3d_fac_ti_vo_wup__near), n_32, map_amp_dif),
                           fac_wf_vo_fdout) >> 14) + 0x80;

    /* the warm-up factor of the start (or, with A/C, the other one) */
    f = FLAG(lv_auth_tq_pat) ? B(ti_tco_wup_asr) : B(ti_tco_wup);
    if (f == 0) {
        ti_wup = 0x1000;
    } else {
        w = Mul_Frac_Sat_x2((unsigned)f * k, Get_IP_Byte_3D_Table(CAL_AT(ip_ti_fac_alti_wup))) >> 3;
        if (TST(cdn, 14) || lc_ena_vo_cor_pl != 0)
            ti_wup = Mul_Shift_U16_Sat32(w, evap, 7) + 0x1000;
        else
            ti_wup = 0x1000 + w;
    }
    if (ti_wup == 0x1000)
        PUTFLAG(0, lv_wup);
}

void Calc_AST_Enrich_2(void)
{
    Get_IP_Byte_Y_Axis(CAL_AT(sstm_tkw_4_4), tco);
    Get_IP_Byte_X_Axis(CAL_AT(sst_tkw_st_ti_tkw_wl), tco_st);
    if (AT)
        B(ti_tco_wup) = Get_IP_Byte_3D_Table(CAL_AT(ip_ti_tco_wup_at__tco__tco_st));
    else
        B(ti_tco_wup) = Get_IP_Byte_3D_Table(CAL_AT(ip_ti_tco_wup__tco__tco_st));
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_tco_ip_ti_tco_wup_asr), tco);
    Get_IP_Byte_X_Axis(CAL_AT(ldp_tco_st_ip_ti_tco_wup_asr), tco_st);
    B(ti_tco_wup_asr) = Get_IP_Byte_3D_Table(CAL_AT(ip_ti_tco_wup_asr__tco__tco_st));
}

/* the warm-restart factor (FFh unless lv_maf_trim bit 5) */
static unsigned char rest(unsigned off, unsigned pag)
{
    if (!FLAG(lv_rest))
        return 0xFF;
    Get_IP_Byte_Y_Axis(CAL_AT(sstm_tkw_1_5), tco);
    return Get_IP_Byte_2D_Table(off, pag);
}

void Calc_TI_CAST(void)
{
    unsigned char m;

    Get_IP_Word_Y_Axis(CAL_AT(ldpm_cycnr_st_ast_ip_ti_deac_cast), cycnr_st_ast);
    Get_IP_Byte_X_Axis(CAL_AT(ldpm_tco_st_ip_ti_deac_cast), B(tco_eng_start));
    if (AT)
        B(ti_deac_cast) = Get_IP_Byte_3D_Table(CAL_AT(ip_ti_deac_cast_at__cyc__tco));
    else
        B(ti_deac_cast) = Get_IP_Byte_3D_Table(CAL_AT(ip_ti_deac_cast__cyc__tco));
    if (B(ti_deac_cast) == 0) {
        ti_cast = 0;
        PUTFLAG(0, lv_ti_ast);
        PUTFLAG(0, lv_ast);
        return;
    }
    B(ti_ast_rest) = rest(CAL_AT(ip_ti_ast_rest__tco));
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_maf_fac_alti_ip_ti_fac_cast), maf_fac_alti_mmv);
    Get_IP_Byte_X_Axis(CAL_AT(ldp_tco_fac_alti_ip_ti_fac_cast), tco_st);
    m = Get_IP_Byte_3D_Table(CAL_AT(ip_ti_fac_alti_cast));
    ti_cast = Mul_Frac_Sat_x2((unsigned)(mul3(B(maf_as_base), B(ti_ast_rest), B(ti_deac_cast)) >> 10), m);
}

unsigned Calc_TI_Base_Map(void)
{
    unsigned t;

    Get_IP_Word_Y_Axis(CAL_AT(sst_zyk_kf_ti_abr_kst), ZS_U16(maf_wf_init));
    Get_IP_Byte_X_Axis(CAL_AT(sst_tkw_kf_ti_abr_kst), tco);
    if (AT)
        B(ti_deac_cst) = Get_IP_Byte_3D_Table(CAL_AT(ip_ti_deac_cst_at__cycnr__tco));
    else
        B(ti_deac_cst) = Get_IP_Byte_3D_Table(CAL_AT(ip_ti_deac_cst__cycnr__tco));
    Get_IP_Word_Y_Axis(CAL_AT(sstm_n_2_5), n_eng);
    Get_IP_Byte_X_Axis(CAL_AT(sstm_tkw_1_5), tco_st);
    if (AT)
        t = Get_IP_Word_3D_Table(CAL_AT(ip_ti_cst_at__n__tco_st));
    else
        t = Get_IP_Word_3D_Table(CAL_AT(ip_ti_cst__n__tco_st));
    if (!FLAG(lv_err_crk_lih)) {
        ZS_U16(ti_cst) = Read_MulDiv_MD(t, B(ti_deac_cst));
    } else {                                    /* crank signal fault */
        unsigned g;

        Get_IP_Byte_Y_Axis(CAL_AT(sst_tkw_kf_ti_abr_kst), tco);
        g = (unsigned)Get_IP_Byte_2D_Table(CAL_AT(ip_fac_ti_cst_crk_lih)) << 2;
        ZS_U16(ti_cst) = Mul_Frac_U16_Sat(Read_MulDiv_MD(t, B(ti_deac_cst)), g);
    }
    B(ti_st_rest) = rest(CAL_AT(ip_ti_st_rest__tco));
    B(ti_fac_alti) = Lookup_Alti_Cor_MMV();
    t = Read_MulDiv_MD(Read_MulDiv_MD(ZS_U16(ti_cst), B(ti_st_rest)), B(ti_fac_alti));
    if (ZS_U16(maf_wf_init) != 0xFFFF)
        ZS_U16(maf_wf_init)++;
    return t < c_ti_min ? c_ti_min : t;
}

void Calc_TIB(void)
{
    unsigned base = Mul_Q15_Sat(maf_word, c_ti_fac);
    unsigned char k;

    if (!FLAG(conf_lam_fitted)) {                 /* without catalyst */
        Get_IP_Byte_Y_Axis(CAL_AT(sst_tkw_kf_ti_katv_fak), tco);
        B(ti_fac_not_cat) = Get_IP_Byte_2D_Table(CAL_AT(ip_ti_fac_not_cat__tco));
        Get_IP_Byte_Y_Axis(CAL_AT(sst_n_kf_ti_katv), n_32);
        Get_IP_Byte_X_Axis(CAL_AT(sst_lm_kf_ti_katv), B(maf_word_byte_1_));
        k = Get_IP_Byte_3D_Table(CAL_AT(ip_ti_not_cat__n__maf));
        tib = Mul_Frac_Sat_x2(Mul_Frac_Sat_x2(base, B(ti_fac_not_cat)), k);
        return;
    }
    if (!FLAG(lv_is)) {
        Get_IP_Word_Y_Axis(CAL_AT(ldpm_n_2_3), n_eng);
        Get_IP_Word_X_Axis(CAL_AT(ldpm_maf_1_3), maf_word);
        k = Get_IP_Byte_3D_Table(CAL_AT(ip_ti_cor__n__maf));
    } else {
        Get_IP_Word_Y_Axis(CAL_AT(ldp_n_ip_ti_cor_is), n_eng);
        Get_IP_Word_X_Axis(CAL_AT(ldp_maf_ip_ti_cor_is), maf_word);
        k = Get_IP_Byte_3D_Table(CAL_AT(ip_ti_cor_is__n__maf));
    }
    tib = Mul_Q15_Sat(base, (unsigned)(unsigned char)Add_Clamp_U8(k, ti_cor_ivvt) << 8);
}

/* the after-start injection: the cylinders' times, the start of injection and
   their inhibit mask from the calibration unless the traction control holds
   them (lv_asr_req bit 3); the canister purge's after-start duty (moved here
   from comm/comm_can1.c) */
void Calc_TI_AS(void)
{
    if (!TST(ZS_U16(lv_asr_req), 3)) {
        ZS_U8(ti_as_0_) = c_ti_as_0;
        ZS_U8(ti_as_1_) = c_ti_as_1;
        ZS_U8(ti_as_2_) = c_ti_as_2;
        ZS_U8(ti_as_3_) = c_ti_as_3;
        ZS_U8(soi_as) = c_soi_as;
        if (!TST(ZS_U16(lv_maf_trim), 9)) {
            ZS_U8(inh_iv_as) = c_inh_iv_as;
            ZS_U8(msk_inj_cyl_ok) = FLAG(lv_conf_mis) ? ZS_U8(inh_iv_as) | ZS_U8(inh_iv_mis) | ZS_U8(imob_inj_cut)
                                                     : c_inh_iv_as | ZS_U8(msk_cyl_igc_off) | ZS_U8(imob_inj_cut);
        }
    }
    if (!TST(ZS_U16(lv_iga_dif_max_er), 15))
        ZS_U16(cppwm_as) = c_cppwm_as;
}
