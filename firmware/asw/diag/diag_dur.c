/*
 * The output stages' DTCs, in three groups each run every few calls
 * (div_dtc_g1..3): the purge and shut-off valves and the ignition coils,
 * the fuel pump relay; the oxygen sensor heaters; the MIL, its CAN
 * message, the fan and A/C relays. Each DTC waits out its debounce byte,
 * then takes its result from dtc_cond_s1/s2/s3 (1, 2, 4; unchanged when
 * none is set) or, for a relay, from dtc_rly_cond1/2 by the output state
 * (a short to battery also sets its bit in dtc_mil_req). Diag_DTC_ISA
 * checks the idle actuator's duty against its window. Replaces
 * diag_dur.a66. Callers read no registers afterwards beyond R6-R9
 * (tools/callers.py; the RH1 after Diag_DTC_ISA is
 * NVM_Write_Block's false find).
 */
#include <c166.h>
#include "zone_syms.h"
#include "tables.h"
#include "cal.h"
#include "rt.h"
#include "asw/diag/diag.h"
#include "asw/dtc/dtc.h"
#include "bits.h"

void Diag_DTC_CPS(void) __asm__("DIAG_DTC_CPS");
void Reset_Res_ISA(void) __asm__("RESET_RES_ISA");

#define U8(n) ZS_U8(n)
#define result ZS_U8(dtc_test_result)
#define AT_LEAST_2(v) do { if (U8(v) <= 2) U8(v) = 2; } while (0)

void Clamp_IGC_Dur_Min(void)
{
    AT_LEAST_2(dbc_isa_1);
    AT_LEAST_2(dbc_isa_2);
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
    AT_LEAST_2(dbc_slv_ivvt);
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
            BLOCK(dbc, n, dtc_rec_p0262__addr + 14 * (k), DTC_DESC(DTC_ID_0x30_P0261_P0262_INJECTOR_1) + 22 * (k), c_abc_inc_iv, c_abc_max_iv, \
                  lv_dur_igc_0_err, k, done, dtc_ncpl_3_, ~(1U << (k))); \
    } while (0)

static unsigned group1(void)
{
    unsigned mil = 0;

    if (FLAG(lv_cdn_vb_obd1)) {
        if (conf_cp)
            BLOCK(dbc_cps, 13, dtc_rec_p0445__addr, DTC_DESC(DTC_ID_0x25_P0444_P0445_PURGE_VALVE_CIRCUIT), c_abc_inc_cps, c_abc_max_cps, lv_cps_err, 5, dtc_st_cps,
                  dtc_ncpl_2_, 0xFFDF);
        if (conf_diagcp)
            BLOCK(dbc_sov, 14, dtc_rec_p0448__addr, DTC_DESC(DTC_ID_0x2E_P0447_P0448_VENT_VALVE_CIRCUIT), c_abc_inc_sov, c_abc_max_sov, lv_cps_err, 14, dtc_st_sov,
                  dtc_ncpl_2_, 0xBFFF);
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
        RELAY(dbc_rly_efp, 13, dtc_cond_rly_efp, dtc_rec_p0230__addr, DTC_DESC(DTC_ID_0x42_P0230_FUEL_PUMP_RELAY), c_abc_inc_rly_efp, c_abc_max_rly_efp,
              lv_ecu_err, 2, dtc_st_rly_efp, dtc_ncpl_4_, 0xFFFB, 0x2000);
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
    if (FLAG(lv_cdn_vb_obd1) && conf_lam && !FLAG(lv_st) && !FLAG(lv_es)
        && vb > c_vb_min_lsh_diag && vb < c_vb_max_lsh_diag) {
        unsigned i;

        for (i = 0; i < conf_lam; i++) {
            const unsigned char *up = (const unsigned char *)lsh_up_bank_1_state_lsh_up__addr;
            const unsigned char *down = (const unsigned char *)lamb_sp_z__addr;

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
                    UPDATE(dtc_rec_p0032__addr, DTC_DESC(DTC_ID_0x1B_P0031_P0032_O2H_B1S1_CIRCUIT), c_abc_inc_lsh_up, c_abc_max_lsh_up, lv_lam_lim_1_err, 11,
                           dtc_st_lsh_up, dtc_ncpl_1_, 0xF7FF);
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
                    UPDATE(dtc_rec_p0038__addr, DTC_DESC(DTC_ID_0x1C_P0037_P0038_O2H_B1S2_CIRCUIT), c_abc_inc_lsh_down, c_abc_max_lsh_down, lv_lam_lim_1_err, 12,
                           dtc_st_lsh_down, dtc_ncpl_1_, 0xEFFF);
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

    if (FLAG(lv_cdn_vb_obd1)) {
        if (FLAG(conf_mil_on))
            RELAY(dbc_mil, 12, dtc_cond_mil, dtc_rec_p0650__addr, DTC_DESC(DTC_ID_0x4B_P0650_MIL_CIRCUIT), c_abc_inc_mil, c_abc_max_mil, lv_ecu_err, 11,
                  dtc_st_mil, dtc_ncpl_4_, 0xF7FF, 0x1000);
        if (FLAG(lv_conf_imob)) {              /* the MIL's CAN message */
            if (U8(dbc_mil_imob) != 0) {
                U8(dbc_mil_imob)--;
            } else {
                COND_RESULT(12);
                if (!TST(lv_fmy_imob, 8) && FLAG(lv_mil_imob_err) && (U8(dtc_st_imob) & 0x05))
                    result = 0;
                else
                    UPDATE(dtc_rec_p0648__addr, DTC_DESC(DTC_ID_0x51_P0648_IMOB_LAMP), c_abc_inc_mil_imob, c_abc_max_mil_imob, lv_can_bus_off_err, 1,
                           dtc_st_mil_imob, dtc_ncpl_5_, 0xFFFD);
            }
        }
        RELAY(dbc_rly_fan_l, 10, dtc_cond_fan_l, dtc_rec_p1624__addr, DTC_DESC(DTC_ID_0x52_P1624), c_abc_inc_rly_fan_l, c_abc_max_rly_fan_l,
              lv_can_bus_off_err, 2, dtc_st_rly_fan_l, dtc_ncpl_5_, 0xFFFB, 0x0400);
        RELAY(dbc_rly_fan_h, 9, dtc_cond_fan_h, dtc_rec_p1625__addr, DTC_DESC(DTC_ID_0x53_P1625), c_abc_inc_rly_fan_h, c_abc_max_rly_fan_h,
              lv_can_bus_off_err, 3, dtc_st_rly_fan_h, dtc_ncpl_5_, 0xFFF7, 0x0200);
        if (FLAG(lv_conf_acc))
            RELAY(dbc_rly_ac, 14, dtc_cond_rly_ac, dtc_rec_p1545__addr, DTC_DESC(DTC_ID_0x41_P1545), c_abc_inc_rly_accout, c_abc_max_rly_accout,
                  lv_ecu_err, 1, dtc_st_rly_ac, dtc_ncpl_4_, 0xFFFD, 0x4000);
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

void Diag_DTC_CPS(void)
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
            UPDATE(rec, desc, inc, max, lv_dur_igc_0_err, bit, done, dtc_ncpl_3_, keep); \
        } \
    } while (0)

void Diag_DTC_ISA(void)
{
    if (FLAG(lv_igk) && FLAG(lv_cdn_vb_obd1)) {
        if (Get_IP_Word_2D_Table_DWord_YByte(IP2D(ip2d_isapwm_min_diag__near), vb) < isapwm_isa
            && Get_IP_Word_2D_Table_DWord_YByte(IP2D(ip2d_isapwm_max_diag__near), vb) > isapwm_isa) {
            ISA(dbc_isa_1, 8, res_isa_1, dtc_rec_isa_1__addr, DTC_DESC(DTC_ID_0x3D_P1505_P1506_ISA_1), c_abc_inc_isa_1, c_abc_max_isa_1, 13, dtc_done_isa_1, 0xDFFF);
            ISA(dbc_isa_2, 10, res_isa_2, dtc_rec_isa_2__addr, DTC_DESC(DTC_ID_0x3E_P1507_P1508_ISA_2), c_abc_inc_isa_2, c_abc_max_isa_2, 14, dtc_done_isa_2, 0xBFFF);
        } else {
            if (U8(dbc_isa_1) <= c_t_dly_psd_isa)
                U8(dbc_isa_1) = c_t_dly_psd_isa;
            if (U8(dbc_isa_2) <= c_t_dly_psd_isa)
                U8(dbc_isa_2) = c_t_dly_psd_isa;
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

void Reset_Res_ISA(void)
{
    U8(res_isa_1) = 0;
    U8(res_isa_2) = 0;
}
