/*
 * KWP: SID 21h's local identifiers (the descriptor each one's reader walks,
 * and the values and status bytes it points at, scaled here), the
 * I/O-control requests by local identifier (the output-test state of each
 * one, read back) and the actuator adjustments behind SID 30h (the
 * injection inhibit, the purge duty, the idle speed offset).
 *
 * The status bytes are put together in kwp_bitasm_scratch (0FD70H) and
 * kwp_bitasm_byte (0FD72H) as the assembly did, so those words end as it
 * left them. The LID 80h identification bytes go to LID 5's (as in the
 * original). A descriptor is the entry count at 6100H+n and the pointer
 * table's address at 60EAH+2n (page 28H). Replaces bitasm.a66. Callers
 * read RL4 after KWP_IO_Return_Control and R4 after the I/O control
 * (tools/callers.py).
 */
#include "tables.h"
#include <c166.h>
#include "zone_syms.h"
#include "kwp_ids.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/comm/comm.h"

#define TST(w, n) (((w) & (1U << (n))) != 0)
/* a flag by its name (as bits.h, whose BIT this module defines its own way) */
#define FLAG(m)        TST(m##__word, m##__bit)
#define PUTFLAG(v, m)  _putbit((v), m##__word, m##__bit)
#define BIT(c, n) ((unsigned)((c) != 0) << (n))
#define MULT(a, b, c) MulDiv_U16_Round_Sat(a, b, c)

/* page 28H: the descriptors */
#define LID_LEN(i) (((const unsigned char *)kwp_lid_len_tab__near)[i])
#define LID_PTR(i) (((const unsigned *)kwp_lid_ptr_tab__near)[i])

#define U8(n)  ZS_U8(n)
#define U16(n) ZS_U16(n)

static void desc(unsigned i)
{
    U8(kwp_lid_len) = LID_LEN(i);
    U16(kwp_lid_desc_ptr) = LID_PTR(i);
}

#define IDS(a, b, c, d, p, q, r, s) \
    do { U8(a) = p; U8(b) = q; U8(c) = r; U8(d) = s; } while (0)

/* the status byte in the scratch word */
#define SCRATCH(dst, v) do { kwp_bitasm_scratch = (v); U8(dst) = (unsigned char)(v); } while (0)
#define BYTE(dst, v)    do { kwp_bitasm_byte = (v); U8(dst) = (unsigned char)(v); } while (0)

static unsigned ti_cyl(void)
{
    return Mul_Shift_U16_Sat(ti_cyl_0_, 5, 10);
}

static void ti_cyls(void)
{
    U16(kwp_m_ti_cyl1) = ti_cyl();
    U16(kwp_m_ti_cyl2) = ti_cyl();
    U16(kwp_m_ti_cyl3) = ti_cyl();
    U16(kwp_m_ti_cyl4) = ti_cyl();
}

/* a heater duty: (83h - duty * 83h / 100h) / 10, to a byte */
static unsigned char lshpwm(unsigned char d)
{
    unsigned r = Sat_Sub_U16(0x83, (unsigned)(d * 0x83U) >> 8);

    return Sat_HiByte_ff(Div_U32_U16_Round(r, 10));
}

static unsigned char iga(unsigned char a)
{
    return (signed char)Sat_Sub_S8(a, 0x3F) / 2;
}

void KWP_SID21_ResolveLID_Descriptor(unsigned char lid)
{
    unsigned v;

    U8(kwp_lid_len) = 0;
    U16(kwp_lid_desc_ptr) = 0;
    switch (lid) {
    case KWP_RLID_0x01_STATUS: {
        unsigned char syn;

        IDS(KWP_LID01_StagingBlock, kwp_lid1_id2, kwp_lid1_id3, kwp_lid1_id4,
            c_sd_1_b_1, c_sd_1_b_2, c_sd_1_b_3, c_sd_1_b_4);
        SCRATCH(kwp_lid1_stat0, 0x45 | BIT(FLAG(lv_conf_imob), 1));
        SCRATCH(kwp_lid1_stat1, BIT(conf_lam, 1));
        v = BIT(FLAG(lv_at), 0) | BIT(FLAG(lv_gs_ena), 1) | BIT(FLAG(lv_dt), 2) |
            BIT(FLAG(lv_im_accin), 3) | BIT(FLAG(lv_im_acin), 4);
        SCRATCH(kwp_lid1_stat2, v);
        v = BIT(FLAG(lv_im_rly_accout), 1) | BIT(FLAG(lv_im_rly_fan_l), 3) |
            BIT(FLAG(lv_im_rly_fan_h), 4) | BIT(FLAG(lv_igk), 6) | BIT(FLAG(lv_vb_off), 7);
        v |= BIT(FLAG(lv_mil_on), 0);
        SCRATCH(kwp_lid1_stat3, v);
        v = BIT(FLAG(lv_ct), 0) | BIT(FLAG(lv_fl), 1) | BIT(FLAG(lv_puc), 2) |
            BIT(FLAG(lv_st), 3) | BIT(TST(state_out_fault, 13), 4) | BIT(TST(lv_im_p6_p4, 6), 5);
        syn = syn_eng;
        v |= BIT(syn, 6);
        SCRATCH(kwp_lid1_stat4, v);
        v = BIT(TST(state_lam_ctl, 0), 0) | BIT(TST(state_lam_ctl2, 0), 2) |
            BIT(FLAG(lv_cop), 5);
        SCRATCH(kwp_lid1_stat5, v);
        v = BIT(FLAG(lv_knk), 0) | BIT(run_eng, 5) | BIT(syn, 7);
        SCRATCH(kwp_lid1_stat6, v);
        v = BIT(lam_bank_1_ls_up_ls_up_carrier & 0x100, 2) |
            BIT(lam_bank_1_ls_down_struct_ls_down_carrier & 1, 4) |
            BIT(FLAG(lv_ch), 6) | BIT(FLAG(lv_cop), 7);
        SCRATCH(kwp_lid1_stat7, v);
        v = BIT(FLAG(lv_cp_act), 0) | BIT(FLAG(lv_cp_ena), 1) | BIT(FLAG(lv_req_isc), 2) |
            BIT(FLAG(lv_dri), 4);
        SCRATCH(kwp_lid1_stat8, v);
        desc(0);
        break;
    }
    case KWP_RLID_0x02_AIR_FUEL:
        IDS(kwp_lid2_id1, kwp_lid2_id2, kwp_lid2_id3, kwp_lid2_id4,
            c_sd_2_b_1, c_sd_2_b_2, c_sd_2_b_3, c_sd_2_b_4);
        U16(kwp_m_maf_kgh) = Mul_Shift_U16_Sat(maf_kgh_mes, 10, 5);
        U16(kwp_m_maf_max) = Mul_Shift_U16_Sat(MULT(maf_max_cor, n_eng << 2, 0xC000), 10, 5);
        U16(kwp_m_maf_min) = Mul_Shift_U16_Sat(MULT(maf_min_cor, n_eng << 2, 0xC000), 10, 5);
        U16(kwp_m_map) = MULT(map, 0x100, 0x78);
        U16(kwp_m_maf_load) = MULT((unsigned char)MAF_Load_U8(maf_mes), 0x32, 3);
        U16(kwp_m_tps) = MULT(tps_ad_mmv_is, 0x400, 0x3FF);
        U8(kwp_m_rpm_b) = Sat_HiByte_ff(MULT(n_32, 0x20, 0x28));
        U8(kwp_m_alti) = Sat_HiByte_ff(maf_fac_alti_mmv >> 1);
        U8(kwp_m_vbat) = Sat_HiByte_ff(MULT(vb, 3, 2));
        U16(kwp_m_cppwm) = cppwm_cps << 1;
        ZS_S16(kwp_m_cl) = (int)cl_mmv >> 1;
        U16(kwp_m_purge_flow) = SatNeg_To_7fff(MULT(rel_flow_cps >> 8, 0x19, 3));
        ti_cyls();
        desc(1);
        break;
    case KWP_RLID_0x03_IGNITION_IDLE:
        IDS(kwp_lid3_id1, kwp_lid3_id2, kwp_lid3_id3, kwp_lid3_id4,
            c_sd_3_b_1, c_sd_3_b_2, c_sd_3_b_3, c_sd_3_b_4);
        U8(kwp_m_lshpwm_up) = lshpwm(lsh_up_bank_1_lshpwm_up);
        U8(kwp_m_lshpwm_down) = lshpwm(lam_bank_1_lsh_down_struct_lshpwm_down);
        U8(kwp_m_lam_dly) = Sat_S8(Div_Q16_Round(lam_bank_1_lam_dly_t_lam_dly, 0x200));
        U8(kwp_m_n_sp_is) = Sat_HiByte_ff(n_sp_is / 10U);
        U16(kwp_m_maf_isa) = maf_ratio_isa >> 1;
        U16(kwp_m_rpm_w) = n_eng << 2;
        U8(kwp_m_toil) = Sat_HiByte_ff(MULT((unsigned char)Sat_Add_U8(toil, 8), 4, 3));
        U16(kwp_m_knk_lvl) = MULT(toil_mdl_byte_3_ * 20U + 0x1237, 0x20, 0x0F);
        U8(kwp_m_iga_cyl1) = iga(iga_av_0);
        U8(kwp_m_iga_cyl2) = iga(iga_av_1);
        U8(kwp_m_iga_cyl3) = iga(iga_av_2);
        U8(kwp_m_iga_cyl4) = iga(iga_av_3);
        U8(kwp_m_vs) = Sat_HiByte_ff(MULT(vs, 4, 5));
        desc(2);
        break;
    case KWP_RLID_0x04_LAMBDA_CATALYST:
        IDS(kwp_lid4_id1, kwp_lid4_id2, kwp_lid4_id3, kwp_lid4_id4,
            c_sd_4_b_1, c_sd_4_b_2, c_sd_4_b_3, c_sd_4_b_4);
        ZS_S16(kwp_m_lam_ad) = MulDiv_Round_S16(0x19, lam_bank_1_lam_up_ti_ad_add_mmv, 0x180);
        U8(kwp_m_teg) = Sat_HiByte_ff(Div_U32_U16_Round(teg_dyn, 0x50) + 10);
        U16(kwp_m_cat_diag_sum) = lam_bank_1_cat_eff_struct_sum_cat_diag * 20U;
        U8(kwp_m_cat_max) = Sat_HiByte_ff(Mul_Shift_U16_Sat(c_cat_max_diag, 0xFF, 6));
        desc(3);
        break;
    case KWP_RLID_0x05_LAMBDA_FREQ_DIAG:
        IDS(kwp_lid5_id1, kwp_lid5_id2, kwp_lid5_id3, kwp_lid5_id4,
            c_sd_5_b_1, c_sd_5_b_2, c_sd_5_b_3, c_sd_5_b_4);
        ZS_S16(kwp_m_lam_frq_diag) = Mul_Shift_S16(c_t_dly_i_ad_ls_frq_diag_max, 0x7D, 0x0E);
        desc(4);
        break;
    case KWP_RLID_0x08_CVVT:
        IDS(kwp_lid8_id1, kwp_lid8_id2, kwp_lid8_id3, kwp_lid8_id4,
            c_sd_8_b_1, c_sd_8_b_2, c_sd_8_b_3, c_sd_8_b_4);
        U16(kwp_m_cam_pos) = Mul_U16_Sat16(ivvt_in_1_struct_pos_ivvt_cam, 0x18) + 0xF00;
        U16(kwp_m_cam_sp) = SatNeg_To_7fff(Mul_U16_Sat16(ivvt_in_struct_sp_ivvt_cam_sp_ivvt, 0x30) + 0x1E00);
        desc(5);
        break;
    case KWP_RLID_0x80_CVVT_ADAPT:
        IDS(kwp_lid5_id1, kwp_lid5_id2, kwp_lid5_id3, kwp_lid5_id4,
            c_sd_80_b_1, c_sd_80_b_2, c_sd_80_b_3, c_sd_80_b_4);
        ZS_S16(kwp_m_cam_ref_dif) = ivvt_in_1_struct_pos_ivvt_cam_ref_dif_ivvt;
        ZS_S16(kwp_m_cam_ad) = cam_ad_ivvt_in_1;
        desc(6);
        break;
    case KWP_RLID_0x90_INDEXED:
        if (U8(kwp_lid90_idx) > 3)
            U8(kwp_nrc) = KWP_NRC_0x12_SUBFUNCTION_NOT_SUPPORTED;
        else
            desc(7);
        break;
    case KWP_RLID_0x91_CONDITIONS:
        v = BIT(FLAG(lv_igk), 0) | BIT(FLAG(lv_vb_jump), 1) | BIT(FLAG(lv_cdn_vb_obd1), 2) |
            BIT(FLAG(lv_cdn_vb_obd2), 3) | BIT(FLAG(lv_cdn_vb_min_diag), 4) | BIT(FLAG(lv_vb_off), 5) |
            BIT(FLAG(lv_vb_off_act), 6);
        BYTE(kwp_lid91_stat0, v);
        BYTE(kwp_lid91_stat1, BIT(FLAG(lv_dri), 0));
        v = BIT(FLAG(lv_im_acin), 0) | BIT(FLAG(lv_im_accin), 1) | BIT(FLAG(lv_im_rly_accout), 2) |
            BIT(FLAG(lv_im_prs_acc), 3);
        BYTE(kwp_lid91_stat2, v);
        SCRATCH(kwp_lid91_stat3, BIT(lam_bank_1_lam_up_lam_up_carrier & 1, 0));
        v = BIT(FLAG(lv_es), 0) | BIT(FLAG(lv_st), 1) |
            BIT(FLAG(lv_is), 2) | BIT(FLAG(lv_pl), 3) | BIT(FLAG(lv_puc), 4) |
            BIT(FLAG(lv_fl), 5);
        BYTE(kwp_lid91_stat4, v);
        SCRATCH(kwp_lid91_stat6, BIT(hld_adj_ivvt_in_1, 0));
        SCRATCH(kwp_lid91_stat5, BIT(FLAG(lv_state_mis_on), 0));
        desc(8);
        break;
    case KWP_RLID_0x92_MONITOR_STATES:
        SCRATCH(kwp_lid92_stat0, BIT(FLAG(lv_seg_ad_state), 0));
        v = BIT(lam_bank_1_ls_up_obd2_struct_ls_up_obd2_carrier & 1, 0);
        v |= BIT(lam_bank_1_ls_up_obd2_struct_ls_up_obd2_carrier & 2, 1);
        SCRATCH(kwp_lid92_stat1, v);
        SCRATCH(kwp_lid92_stat2, BIT(FLAG(lv_trip_act_ivvt), 0));
        SCRATCH(kwp_lid92_stat3, BIT(FLAG(lv_trip_end_ivvt), 0));
        desc(9);
        break;
    case KWP_RLID_0xF1_SUMMARY: {
        unsigned char x;

        IDS(kwp_lidf1_id1, kwp_lidf1_id2, kwp_lidf1_id3, kwp_lidf1_id4,
            c_sd_f1_b_1, c_sd_f1_b_2, c_sd_f1_b_3, c_sd_f1_b_4);
        v = BIT(FLAG(lv_at), 0) | BIT(FLAG(lv_dri), 1) | BIT(FLAG(lv_im_accin), 2) |
            BIT(FLAG(lv_im_acin), 3) | BIT(FLAG(lv_mil_on), 4) | BIT(FLAG(lv_im_rly_accout), 5) |
            BIT(FLAG(lv_igk), 6) | BIT(FLAG(lv_ct), 7);
        BYTE(kwp_lidf1_stat0, v);
        v = BIT(FLAG(lv_fl), 0) | BIT(FLAG(lv_puc), 1) | BIT(TST(state_out_fault, 13), 2) |
            BIT(TST(lv_im_p6_p4, 6), 3) | BIT(TST(state_lam_ctl, 0), 4) |
            BIT(FLAG(lv_knk), 6) | BIT(run_eng, 7);
        BYTE(kwp_lidf1_stat1, v);
        U16(kwp_m_maf_kgh) = Div_U32_U16_Round((unsigned long)maf_kgh * 0x4FFFU, 0xFFFF);
        U8(kwp_m_pv_av) = pv_av;
        U16(kwp_m_rpm_w) = Mul_U16_Sat16(n_eng, 4);
        U8(kwp_m_vbat) = Sat_HiByte_ff(Div_U32_U16_Round((unsigned long)vb * 0xFFU, 0xAB));
        U16(kwp_m_cppwm2) = Div_U32_U16_Round((unsigned long)cppwm * 0xFFFFU, 0x7DD3);
        ti_cyls();
        x = Mul_U16_SatByte(lam_bank_1_ls_up_vls_up_high, 0x3B4);
        U8(kwp_m_vls_up) = x;
        if (x > 0xD8)
            U8(kwp_m_vls_up) = 0xFF;
        else
            U8(kwp_m_vls_up) += 0x27;
        U8(kwp_m_lam_dly_pos) = Sat_HiByte_ff(MULT(lam_bank_1_lam_up_t_lam_dly_pos, 0x27, 0x3D09));
        U8(kwp_m_lam_dly_t) = Mul_S16_Hi(lam_bank_1_lam_dly_t_lam_dly, 0x7FFF) >> 8;
        U8(kwp_m_lam_dly_i) = Mul_S16_Hi(lam_bank_1_lam_dly_t_dly_i_sword_1_, 0x7FFF) >> 8;
        U8(kwp_m_n_sp_is) = Sat_HiByte_ff(Div_U32_U16_Round((unsigned long)n_sp_is * 0x330U, 0x1FE0));
        U8(kwp_m_vs) = Mul_Q8_U8(vs, 0xCC);
        desc(10);
        break;
    }
    }
}

unsigned char KWP_IO_Return_Control(unsigned char lid)
{
    switch (lid) {
    case KWP_IOCLID_0x3F_ALL_OUTPUT_TESTS:
        if (!FLAG(lv_igk))
            return KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
        state_out_req = 0;
        inh_iv_as = 0;
        _putbit(0, lv_maf_trim, 9);
        _putbit(0, lv_maf_trim, 10);
        _putbit(0, lv_maf_trim, 11);
        _putbit(0, lv_maf_trim, 12);
        _putbit(0, lv_maf_trim, 13);
        _putbit(0, lv_maf_trim, 14);
        return 0;
    case KWP_IOCLID_0x70_INJ_TIME_ALL:
        if (!FLAG(lv_igk))
            return KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
        _putbit(0, lv_asr_req, 3);
        ti_as_0_ = c_ti_as_0;
        ti_as_1_ = c_ti_as_1;
        ti_as_2_ = c_ti_as_2;
        ti_as_3_ = c_ti_as_3;
        soi_as = c_soi_as;
        if (!TST(lv_maf_trim, 9)) {
            inh_iv_as = c_inh_iv_as;
            U8(msk_inj_cyl_ok) = c_inh_iv_as | U8(imob_inj_cut);
        }
        return 0;
    case KWP_IOCLID_0x8E_PURGE_DUTY:
        if (conf_cp == 0)
            return KWP_NRC_0x31_REQUEST_OUT_OF_RANGE;
        if (!FLAG(lv_igk))
            return KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
        _putbit(0, lv_iga_dif_max_er, 15);
        cppwm_as = c_cppwm_as;
        return 0;
    case KWP_IOCLID_0x8F_IDLE_ACTUATOR_POS:
        if (!FLAG(lv_igk))
            return KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
        PUTFLAG(0, lv_opg_sp_isa_ext_adj);
        return 0;
    case KWP_IOCLID_0x90_IDLE_CO_ADJUST:
        if (FLAG(conf_lam_fitted))
            return KWP_NRC_0x31_REQUEST_OUT_OF_RANGE;
        if (!FLAG(lv_igk))
            return KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
        ti_co_is = ZS_S16(ti_co_is_save);
        return 0;
    case KWP_IOCLID_0x91_IDLE_SPEED_ADJUST:
        if (!FLAG(lv_igk) || !FLAG(lv_is) || tco <= c_tco_min_n_asa)
            return KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
        n_sp_is_adj_asa = U8(n_sp_is_adj_asa_save);
        return 0;
    case KWP_IOCLID_0xA0_DTC_MEMORY_SELECT:
        if (!FLAG(lv_igk))
            return KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
        U8(kwp_dtc_mem_sel) = 0;
        return 0;
    default:        /* 60h, 80h and the rest */
        return KWP_NRC_0x31_REQUEST_OUT_OF_RANGE;
    }
}

/* the request's length, then the tester's session */
#define LEN(n) if (U16(kwp_msg_len) != (n)) { nrc = KWP_NRC_0x79_WRONG_LENGTH; break; }
#define CAN    if (!FLAG(lv_igk)) { nrc = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT; break; }
#define FF(c)  (*out = (c) ? 0xFF : 0)

unsigned KWP_IO_Report_State(unsigned char lid, unsigned char *out)
{
    unsigned nrc = 0;
    unsigned char n = 1;

    switch (lid) {
    case KWP_IOCLID_0x10_MIL:
        LEN(3)
        if (!FLAG(conf_mil_on)) { nrc = KWP_NRC_0x31_REQUEST_OUT_OF_RANGE; break; }
        CAN
        FF(TST(state_out_req, 6));
        break;
    case KWP_IOCLID_0x11_CANISTER_CLOSE_VALVE: LEN(3) CAN FF(TST(lv_maf_trim, 12)); break;
    case KWP_IOCLID_0x12_FUEL_PUMP_RELAY: LEN(3) CAN FF(TST(lv_maf_trim, 14)); break;
    case KWP_IOCLID_0x13_AC_COMPRESSOR_RELAY:
        LEN(3)
        if (!FLAG(lv_conf_acc)) { nrc = KWP_NRC_0x31_REQUEST_OUT_OF_RANGE; break; }
        CAN
        FF(TST(state_out_req, 2));
        break;
    case KWP_IOCLID_0x14_FUEL_PUMP_CONTROL: LEN(3) CAN FF(TST(lv_maf_trim, 13)); break;
    case KWP_IOCLID_0x15_IMMOBILISER_LAMP:
        LEN(3)
        if (!FLAG(lv_conf_imob)) { nrc = KWP_NRC_0x31_REQUEST_OUT_OF_RANGE; break; }
        CAN
        FF(TST(state_out_req, 10));
        break;
    case KWP_IOCLID_0x16_CANISTER_CLOSE_LOCK: LEN(3) CAN FF(TST(state_out_req, 9)); break;
    case KWP_IOCLID_0x1A_FAN_RELAY_HIGH: LEN(3) CAN FF(TST(state_out_req, 3)); break;
    case KWP_IOCLID_0x1B_FAN_RELAY_LOW: LEN(3) CAN FF(TST(state_out_req, 1)); break;
    case KWP_IOCLID_0x1C_MAIN_RELAY: LEN(3) CAN FF(TST(state_out_req, 0)); break;
    case KWP_IOCLID_0x20_PURGE_VALVE:
        if (conf_diagcp == 0) { nrc = KWP_NRC_0x31_REQUEST_OUT_OF_RANGE; break; }
        LEN(3) CAN FF(TST(state_out_req, 8));
        break;
    case KWP_IOCLID_0x23_IDLE_ACTUATOR: LEN(3) CAN FF(TST(state_out_req, 7)); break;
    case KWP_IOCLID_0x24_CVVT_VALVE: LEN(3) CAN FF(TST(state_out_req, 11)); break;
    case KWP_IOCLID_0x31_COIL_1_4: LEN(3) CAN FF(TST(lv_maf_trim, 10)); break;
    case KWP_IOCLID_0x32_COIL_2_3: LEN(3) CAN FF(TST(lv_maf_trim, 11)); break;
    case KWP_IOCLID_0x39_INJECTOR_1: LEN(3) CAN FF(inh_iv_as & 1); break;
    case KWP_IOCLID_0x3A_INJECTOR_2: LEN(3) CAN FF(inh_iv_as & 8); break;
    case KWP_IOCLID_0x3B_INJECTOR_3: LEN(3) CAN FF(inh_iv_as & 2); break;
    case KWP_IOCLID_0x3C_INJECTOR_4: LEN(3) CAN FF(inh_iv_as & 4); break;
    case KWP_IOCLID_0x71_INJ_TIME_SLOT_0: case KWP_IOCLID_0x72_INJ_TIME_SLOT_1: case KWP_IOCLID_0x73_INJ_TIME_SLOT_2: case KWP_IOCLID_0x74_INJ_TIME_SLOT_3:
        /* ti_as_0_-3_ (0F50FH-0F512H) */
        LEN(3) CAN *out = ((unsigned char *)(ti_as_0___addr - 0x71U))[lid];
        break;
    case KWP_IOCLID_0x79_INJ_START: LEN(3) CAN *out = soi_as; break;
    case KWP_IOCLID_0x7A_INJ_INHIBIT_MASK: LEN(3) CAN *out = inh_iv_as; break;
    case KWP_IOCLID_0x40_TCU_CODING: LEN(3) CAN *out = FLAG(lv_conf_tcu_can); break;
    case KWP_IOCLID_0x41_TCS_CODING: LEN(3) CAN *out = FLAG(conf_tcs_seen); break;
    case KWP_IOCLID_0x42_VS_SOURCE: LEN(3) CAN *out = conf_vs <= 2; break;
    case KWP_IOCLID_0x8F_IDLE_ACTUATOR_POS: LEN(3) CAN *out = opg_sp_isa_ext_adj; break;
    case KWP_IOCLID_0x90_IDLE_CO_ADJUST:
        if (FLAG(conf_lam_fitted)) { nrc = KWP_NRC_0x31_REQUEST_OUT_OF_RANGE; break; }
        LEN(3) CAN
        if (ti_co_is < (int)0xFE00)
            *out = 0;
        else if (ti_co_is > 0x1FC)
            *out = 0xFF;
        else
            *out = (unsigned)(ti_co_is + 0x8000) >> 2;
        break;
    case KWP_IOCLID_0x91_IDLE_SPEED_ADJUST:
        LEN(3)
        if (!FLAG(lv_igk) || !FLAG(lv_is) || tco <= c_tco_min_n_asa) {
            nrc = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
            break;
        }
        *out = Sat_Add_U8(n_sp_is_adj_asa >> 1, 0x80);
        break;
    case KWP_IOCLID_0x95_PURGE_EOL_TEST:
        if (*out++ != 1) { nrc = KWP_NRC_0x31_REQUEST_OUT_OF_RANGE; break; }
        LEN(4)
        out[0] = (unsigned char)dtp_sword;
        out[1] = dtp_sbyte_1_;
        out[2] = diagcp_vol;
        out[3] = diagcp_dia;
        out[4] = (unsigned char)intr_state_diagcp;
        out[5] = intr_state_diagcp >> 8;
        out[6] = eol_state_diagcp;
        n = 8;
        break;
    case KWP_IOCLID_0x96_CVVT_DIAG:
        if (*out++ != 1) { nrc = KWP_NRC_0x31_REQUEST_OUT_OF_RANGE; break; }
        LEN(4)
        out[0] = ivvt_in_struct_sp_ivvt_cam_sp_ivvt;
        out[1] = ivvt_in_1_struct_pos_ivvt_cam;
        out[2] = ivvt_in_1_struct_diag_mec_ivvt_state_trip_ivvt;
        out[3] = state_ivvt;
        out[4] = n_32;
        out[5] = toil;
        out[6] = FLAG(lv_inh_diag_trip_ivvt);
        n = 8;
        break;
    case KWP_IOCLID_0xA0_DTC_MEMORY_SELECT:
        LEN(3) CAN
        if (U8(kwp_dtc_mem_sel) == 0)
            *out = 0;
        else if (U8(kwp_dtc_mem_sel) == 1)
            *out = 1;
        break;
    default:        /* 8Eh and the rest */
        nrc = KWP_NRC_0x31_REQUEST_OUT_OF_RANGE;
        break;
    }
    return nrc << 8 | n;
}
