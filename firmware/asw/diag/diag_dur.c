/*
 * The output stages' DTCs, in three groups each run every few calls
 * (div_dtc_g1..3): the purge and shut-off valves and the ignition coils,
 * the fuel pump relay; the oxygen sensor heaters; the MIL, its CAN
 * message, the fan and A/C relays. Each DTC waits out its debounce byte,
 * then takes its result from dtc_cond_s1/s2/s3 (1, 2, 4; unchanged when
 * none is set) or, for a relay, from dtc_rly_cond1/2 by the output state
 * (a short to battery also sets its bit in dtc_mil_req). Diag_DTC_dd426
 * checks the idle actuator's duty against its window. Replaces
 * diag_dur.a66. Callers read no registers afterwards beyond R6-R9
 * (tools/callers.py; the RH1 after Diag_DTC_dd426 is
 * BL_Set_ExecMagic_NVM's false find).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Clamp_IGC_Dur_Min(void) __asm__("CLAMP_IGC_DUR_MIN");
void Clamp_IGC_Dur_Min_2(void) __asm__("CLAMP_IGC_DUR_MIN_2");
void Diag_DTC_dd2d6(void) __asm__("DIAG_DTC_DD2D6");
void Diag_DTC_dd426(void) __asm__("DIAG_DTC_DD426");
void Reset_Df4c3_e20(void) __asm__("RESET_DF4C3_E20");

void DTC_Update_Debounced(unsigned rec, unsigned dtc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define U8(n) ZS_U8(n)
#define result ZS_U8(dtc_test_result)
#define AT_LEAST_2(v) do { if (U8(v) <= 2) U8(v) = 2; } while (0)

void Clamp_IGC_Dur_Min(void)
{
    AT_LEAST_2(g_f5fb);
    AT_LEAST_2(g_f5fc);
    AT_LEAST_2(dbc_cps);
    AT_LEAST_2(dbc_mil_imob);
    AT_LEAST_2(dbc_sov);
    AT_LEAST_2(dbc_igc0);
    AT_LEAST_2(dbc_igc1);
    AT_LEAST_2(dbc_igc2);
    AT_LEAST_2(dbc_igc3);
    AT_LEAST_2(dbc_mil);
    AT_LEAST_2(dbc_rly_ac);
    AT_LEAST_2(dbc_rly_fan_l);
    AT_LEAST_2(dbc_rly_fan_h);
    AT_LEAST_2(g_f5fd);
}

void Clamp_IGC_Dur_Min_2(void)
{
    AT_LEAST_2(dbc_lsh_up);
    AT_LEAST_2(dbc_lsh_down);
}

/* the result from the three condition words' bit n (macros: _putbit's
   and the TST's bit numbers are constants) */
#define COND_RESULT(n) do { \
        if (TST(dtc_cond_s1, n)) \
            result = 1; \
        else if (TST(dtc_cond_s2, n)) \
            result = 2; \
        else if (TST(dtc_cond_s3, n)) \
            result = 4; \
    } while (0)

/* the DTC's update, its status bit 6 into err.bit, the group's bit
   cleared (grp &= keep) when its done byte has bit 5 */
#define UPDATE(rec, desc, inc, max, err, bit, done, grp, keep) do { \
        DTC_Update_Debounced(rec, desc, inc, max); \
        _putbit(TST(dtc_status_work, 6), err, bit); \
        if (U8(done) & 0x20) \
            ZS_U16(grp) &= (keep); \
    } while (0)

/* a DTC with a debounce byte and the condition words' bit n */
#define BLOCK(dbc, n, rec, desc, inc, max, err, bit, done, grp, keep) do { \
        if (U8(dbc) != 0) { \
            U8(dbc)--; \
        } else { \
            COND_RESULT(n); \
            UPDATE(rec, desc, inc, max, err, bit, done, grp, keep); \
        } \
    } while (0)

/* a relay: its fault by the output's state (state_out_fault bit n), a
   short (cond1) also requesting the MIL bit req */
#define RELAY(dbc, n, cond, rec, desc, inc, max, err, bit, done, grp, keep, req) do { \
        if (U8(dbc) != 0) { \
            U8(dbc)--; \
        } else if (TST(state_out_fault, n)) { \
            if (TST(dtc_rly_cond1, n)) { \
                result = 1; \
                UPDATE(rec, desc, inc, max, err, bit, done, grp, keep); \
                mil |= (req); \
            } else if (U8(cond) & 1) { \
                UPDATE(rec, desc, inc, max, err, bit, done, grp, keep); \
            } \
        } else if (TST(dtc_rly_cond2, n)) { \
            result = 2; \
            UPDATE(rec, desc, inc, max, err, bit, done, grp, keep); \
        } else if (U8(cond) & 2) { \
            UPDATE(rec, desc, inc, max, err, bit, done, grp, keep); \
        } \
    } while (0)

/* ignition coil k (the injection's mask bit k off: tested, else waiting) */
#define COIL(k, n, dbc, done) do { \
        if (U8(msk_inj_cyl_ok) & (1U << (k))) \
            AT_LEAST_2(dbc); \
        else \
            BLOCK(dbc, n, 0xD370 + 14 * (k), 0x564E + 22 * (k), c_abc_inc_iv, c_abc_max_iv, \
                  lv_dur_igc_0_err, k, done, dtc_st_grp_igc, ~(1U << (k))); \
    } while (0)

static unsigned group1(void)
{
    unsigned mil = 0;

    if (TST(can_fd58, 11)) {
        if (conf_cp)
            BLOCK(dbc_cps, 13, 0xD2D6, 0x555C, c_abc_inc_cps, c_abc_max_cps, lv_cps_err, 5, dtc_st_cps,
                  dtc_st_grp_cp, 0xFFDF);
        if (conf_diagcp)
            BLOCK(dbc_sov, 14, 0xD354, 0x5622, c_abc_inc_sov, c_abc_max_sov, lv_cps_err, 14, dtc_st_sov,
                  dtc_st_grp_cp, 0xBFFF);
        if (n_32 < 10 || (ZS_U16(lv_inj_pattern) & 0xFF)) {
            AT_LEAST_2(dbc_igc0);
            AT_LEAST_2(dbc_igc1);
            AT_LEAST_2(dbc_igc2);
            AT_LEAST_2(dbc_igc3);
        } else {
            COIL(0, 1, dbc_igc0, dtc_st_igc0);
            COIL(1, 3, dbc_igc1, dtc_st_igc1);
            COIL(2, 5, dbc_igc2, dtc_st_igc2);
            COIL(3, 7, dbc_igc3, dtc_st_igc3);
        }
        RELAY(dbc_rly_efp, 13, dtc_cond_rly_efp, 0xD46C, 0x57DA, c_abc_inc_rly_efp, c_abc_max_rly_efp,
              lv_ecu_err, 2, dtc_st_rly_efp, dtc_st_grp_ecu, 0xFFFB, 0x2000);
    }
    /* the conditions consumed (bit by bit, as the assembly's BCLRs) */
    _putbit(0, dtc_rly_cond2, 13);
    _putbit(0, dtc_rly_cond1, 13);
    _putbit(0, dtc_cond_s3, 13);
    _putbit(0, dtc_cond_s2, 13);
    _putbit(0, dtc_cond_s1, 13);
    _putbit(0, dtc_cond_s3, 14);
    _putbit(0, dtc_cond_s2, 14);
    _putbit(0, dtc_cond_s1, 14);
    _putbit(0, dtc_cond_s3, 1);
    _putbit(0, dtc_cond_s2, 1);
    _putbit(0, dtc_cond_s1, 1);
    _putbit(0, dtc_cond_s3, 3);
    _putbit(0, dtc_cond_s2, 3);
    _putbit(0, dtc_cond_s1, 3);
    _putbit(0, dtc_cond_s3, 5);
    _putbit(0, dtc_cond_s2, 5);
    _putbit(0, dtc_cond_s1, 5);
    _putbit(0, dtc_cond_s3, 7);
    _putbit(0, dtc_cond_s2, 7);
    _putbit(0, dtc_cond_s1, 7);
    U8(div_dtc_g1) = 2;
    return mil;
}

/* the oxygen sensors' heaters (bank 1; the loop runs for each bank but
   only its first pass tests) */
static void group2(void)
{
    if (TST(can_fd58, 11) && conf_lam && !TST(lv_pl, 4) && !TST(lv_cdn_diag_maf_dif_ch_int, 11)
        && vb > c_vb_min_lsh_diag && vb < c_vb_max_lsh_diag) {
        unsigned i;

        for (i = 0; i < conf_lam; i++) {
            const unsigned char *up = (const unsigned char *)0xC916U;
            const unsigned char *down = (const unsigned char *)0xC74CU;

            if (i == 0 && !(U8(dtc_st_lsh_up) & 0x10) && up[2] > c_pwm_lsh_up_min && up[2] < c_pwm_lsh_up_max) {
                if (U8(dbc_lsh_up) != 0) {
                    U8(dbc_lsh_up)--;
                } else {
                    if (TST(dtc_cond_s1, 9) && (*(const unsigned *)up != 1 || teg_dyn >= c_teg_dyn_min_lsh_diag))
                        result = 1;
                    else if (TST(dtc_cond_s2, 9))
                        result = 2;
                    else if (TST(dtc_cond_s3, 9))
                        result = 4;
                    UPDATE(0xD24A, 0x5480, c_abc_inc_lsh_up, c_abc_max_lsh_up, lv_lam_lim_1_err, 11,
                           dtc_st_lsh_up, diag_f864, 0xF7FF);
                }
            }
            if (i == 0 && !(U8(dtc_st_lsh_down) & 0x10) && conf_cat_eff == 1 && down[0x108] > c_pwm_lsh_down_min
                && down[0x108] < c_pwm_lsh_down_max) {
                if (U8(dbc_lsh_down) != 0) {
                    U8(dbc_lsh_down)--;
                } else {
                    if (TST(dtc_cond_s1, 11)
                        && (*(const unsigned *)(down + 0x106) != 2 || temp_cat_word >= c_temp_cat_min_lsh_diag))
                        result = 1;
                    else if (TST(dtc_cond_s2, 11))
                        result = 2;
                    else if (TST(dtc_cond_s3, 11))
                        result = 4;
                    UPDATE(0xD258, 0x5496, c_abc_inc_lsh_down, c_abc_max_lsh_down, lv_lam_lim_1_err, 12,
                           dtc_st_lsh_down, diag_f864, 0xEFFF);
                }
            }
        }
    }
    /* the conditions consumed (bit by bit, as the assembly's BCLRs) */
    _putbit(0, dtc_cond_s3, 9);
    _putbit(0, dtc_cond_s2, 9);
    _putbit(0, dtc_cond_s1, 9);
    _putbit(0, dtc_cond_s3, 11);
    _putbit(0, dtc_cond_s2, 11);
    _putbit(0, dtc_cond_s1, 11);
    U8(div_dtc_g2) = 9;
}

static unsigned group3(void)
{
    unsigned mil = 0;

    if (TST(can_fd58, 11)) {
        if (TST(lv_conf_mis, 6))
            RELAY(dbc_mil, 12, dtc_cond_mil, 0xD4EA, 0x58A0, c_abc_inc_mil, c_abc_max_mil, lv_ecu_err, 11,
                  dtc_st_mil, dtc_st_grp_ecu, 0xF7FF, 0x1000);
        if (TST(lv_conf_mis, 8)) {              /* the MIL's CAN message */
            if (U8(dbc_mil_imob) != 0) {
                U8(dbc_mil_imob)--;
            } else {
                COND_RESULT(12);
                if (!TST(lv_fmy_imob, 8) && TST(lv_can_bus_off_err, 1) && (U8(dtc_st_imob) & 0x05))
                    result = 0;
                else
                    UPDATE(0xD53E, 0x5924, c_abc_inc_mil_imob, c_abc_max_mil_imob, lv_can_bus_off_err, 1,
                           dtc_st_mil_imob, dtc_st_grp_can, 0xFFFD);
            }
        }
        RELAY(dbc_rly_fan_l, 10, dtc_cond_fan_l, 0xD54C, 0x593A, c_abc_inc_rly_fan_l, c_abc_max_rly_fan_l,
              lv_can_bus_off_err, 2, dtc_st_rly_fan_l, dtc_st_grp_can, 0xFFFB, 0x0400);
        RELAY(dbc_rly_fan_h, 9, dtc_cond_fan_h, 0xD55A, 0x5950, c_abc_inc_rly_fan_h, c_abc_max_rly_fan_h,
              lv_can_bus_off_err, 3, dtc_st_rly_fan_h, dtc_st_grp_can, 0xFFF7, 0x0200);
        if (TST(lv_conf_mis, 13))
            RELAY(dbc_rly_ac, 14, dtc_cond_rly_ac, 0xD45E, 0x57C4, c_abc_inc_rly_accout, c_abc_max_rly_accout,
                  lv_ecu_err, 1, dtc_st_rly_ac, dtc_st_grp_ecu, 0xFFFD, 0x4000);
    }
    /* the conditions consumed (bit by bit, as the assembly's BCLRs) */
    _putbit(0, dtc_rly_cond2, 12);
    _putbit(0, dtc_rly_cond1, 12);
    _putbit(0, dtc_rly_cond2, 14);
    _putbit(0, dtc_rly_cond1, 14);
    _putbit(0, dtc_rly_cond2, 10);
    _putbit(0, dtc_rly_cond1, 10);
    _putbit(0, dtc_rly_cond2, 9);
    _putbit(0, dtc_rly_cond1, 9);
    _putbit(0, dtc_cond_s3, 12);
    _putbit(0, dtc_cond_s2, 12);
    _putbit(0, dtc_cond_s1, 12);
    U8(div_dtc_g3) = 0x13;
    return mil;
}

void Diag_DTC_dd2d6(void)
{
    unsigned mil = 0;

    if (U8(div_dtc_g1) != 0)
        U8(div_dtc_g1)--;
    else
        mil = group1();
    if (U8(div_dtc_g2) != 0)
        U8(div_dtc_g2)--;
    else
        group2();
    if (U8(div_dtc_g3) != 0)
        U8(div_dtc_g3)--;
    else
        mil |= group3();
    ZS_U16(dtc_mil_req) |= mil;
}

/* the idle actuator's two DTCs (its duty inside the window by battery
   voltage), else their debounce bytes held at least at the delay */
#define ISA(dbc, n, keep_res, rec, desc, inc, max, bit, done, keep) do { \
        if (U8(dbc) != 0) { \
            U8(dbc)--; \
        } else { \
            unsigned char r = TST(dtc_cond_s1, n) ? 1 : TST(dtc_cond_s2, n) ? 2 : TST(dtc_cond_s3, n) ? 4 : 0; \
            result = r; \
            U8(keep_res) = r; \
            UPDATE(rec, desc, inc, max, lv_dur_igc_0_err, bit, done, dtc_st_grp_igc, keep); \
        } \
    } while (0)

void Diag_DTC_dd426(void)
{
    if (TST(can_fd58, 9) && TST(can_fd58, 11)) {
        if (Get_IP_Word_2D_Table_DWord_YByte(IP2D(0x5094), vb) < isapwm_isa
            && Get_IP_Word_2D_Table_DWord_YByte(IP2D(0x509C), vb) > isapwm_isa) {
            ISA(g_f5fb, 8, g_f4c3, 0xD426, 0x576C, c_abc_inc_isa_1, c_abc_max_isa_1, 13, diag_d430, 0xDFFF);
            ISA(g_f5fc, 10, g_f4c4, 0xD434, 0x5782, c_abc_inc_isa_2, c_abc_max_isa_2, 14, diag_d43e, 0xBFFF);
        } else {
            if (U8(g_f5fb) <= c_t_dly_psd_isa)
                U8(g_f5fb) = c_t_dly_psd_isa;
            if (U8(g_f5fc) <= c_t_dly_psd_isa)
                U8(g_f5fc) = c_t_dly_psd_isa;
        }
    }
    /* the conditions consumed (bit by bit, as the assembly's BCLRs) */
    _putbit(0, dtc_cond_s3, 8);
    _putbit(0, dtc_cond_s2, 8);
    _putbit(0, dtc_cond_s1, 8);
    _putbit(0, dtc_cond_s3, 10);
    _putbit(0, dtc_cond_s2, 10);
    _putbit(0, dtc_cond_s1, 10);
}

void Reset_Df4c3_e20(void)
{
    U8(g_f4c3) = 0;
    U8(g_f4c4) = 0;
}
