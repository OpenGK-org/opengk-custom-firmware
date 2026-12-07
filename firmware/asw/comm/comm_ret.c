/*
 * The main relay's diagnosis over the CAN bus-off state (Diag_CAN_BusOff,
 * DTC 0D568H: the relay on P6.6 switched as the ignition and the bus
 * require, its delay, test and threshold counters can_c2b4/_c2b2/_c2b3
 * against the calibration, lv_can_bus_off_err bit 4), the lambda limit's
 * (Diag_Lam_Lim_d1cc, DTC 0D1CCH: the faults that inhibit it, then the
 * coolant temperature against its minimum once the thermostat's diagnosis
 * runs), the catalyst-heating flag, the CCP check and the constant helpers
 * the flash services ask, and ADDRSEL2's setting for the flash routines.
 *
 * All far. Callers read R4 (R4:R5 Calc_CatHeat_State's, which the
 * assembly left as 54454544H) or nothing (tools/callers.py). Replaces
 * comm_ret.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Diag_CAN_BusOff(void) __asm__("DIAG_CAN_BUSOFF");
void Reset_Dc2b4_028(void) __asm__("RESET_DC2B4_028");
void Diag_Lam_Lim_d1cc(void) __asm__("DIAG_LAM_LIM_D1CC");
unsigned long Calc_CatHeat_State(void) __asm__("CALC_CATHEAT_STATE");
unsigned Is_CCP_Active(void) __asm__("IS_CCP_ACTIVE");
unsigned RetC_1_142(void) __asm__("RETC_1_142");
unsigned RetC_1_14c(void) __asm__("RETC_1_14C");
unsigned RetC_1_156(void) __asm__("RETC_1_156");
void Set_ADDRSEL2_15a(void) __asm__("SET_ADDRSEL2_15A");

void DTC_Update_Debounced(unsigned rec, unsigned dtc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED");
void DTC_Update_Immediate(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_IMMEDIATE");
void Get_IP_Byte_Y_Axis(unsigned off, unsigned pag, unsigned x) __asm__("GET_IP_BYTE_Y_AXIS");
unsigned char Get_IP_Byte_2D_Table(unsigned off, unsigned pag) __asm__("GET_IP_BYTE_2D_TABLE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define U8 ZS_U8          /* aliases: ZS_ pastes the name unexpanded */
#define U16 ZS_U16
#define P6 ZS_SFR16(P6_FFCC)
#define RELAY 6                                         /* P6.6, the main relay */
#define DELAY U8(can_c2b4)
#define TEST U8(can_c2b2)
#define COUNT U8(can_c2b3)

/* the bus-off DTC: debounced, its state in lv_can_bus_off_err bit 4 */
static void bus_off_dtc(void)
{
    DTC_Update_Debounced(0xD568, 0x5966, 1, 1);
    _putbit(TST(dtc_status_work, 6), U16(lv_can_bus_off_err), 4);
    if (U8(can_d572) & 0x20)
        U16(dtc_st_grp_can) &= 0xFFEF;
}

void Diag_CAN_BusOff(void)
{
    if (!TST(can_fd58, 9) && TST(U16(lv_iga_dif_max_er), 6) && U8(pwl_dly_ctr) <= 1) {
        /* the ignition off, the bus off: the relay held while the delay runs */
        if (TST(can_fd9e, 6)) {
            _putbit(0, can_fd9e, 6);
            if (!TST(U16(state_out_req), 0))
                _putbit(1, P6, RELAY);
            Reset_Dc2b4_028();
        }
        if (!TST(U16(lv_er_carb_b4), 13))
            return;
        if (DELAY != 0) {
            DELAY--;
            return;
        }
        if (U8(vb) > c_vb_rly_main_diag)
            COUNT++;
        if (TEST != 0) {
            TEST--;
            return;
        }
        if (COUNT >= c_t_thd_rly_main_diag) {
            U8(dtc_test_result) = 1;
            bus_off_dtc();
        } else if (!(U8(can_d568) & 2)) {
            bus_off_dtc();
        }
        if (U8(pwl_dly_ctr) != 0)
            U8(pwl_dly_ctr)--;
        _putbit(0, U16(lv_er_carb_b4), 13);
        Reset_Dc2b4_028();
        return;
    }

    if (!TST(can_fd9e, 6)) {
        _putbit(1, can_fd9e, 6);
        if (!TST(U16(state_out_req), 0))
            _putbit(0, P6, RELAY);
        Reset_Dc2b4_028();
    } else if (TST(P6, RELAY)) {
        _putbit(1, can_fd9e, 6);
        if (!TST(U16(state_out_req), 0))
            _putbit(0, P6, RELAY);
    } else if (TST(U16(dtc_rly_cond2), 15) || TST(dtc_rly_cond1, 15)) {
        _putbit(0, U16(dtc_rly_cond2), 15);
        _putbit(0, dtc_rly_cond1, 15);
        _putbit(1, P6, RELAY);
    }
    if (TST(U16(state_out_req), 0) || !TST(can_fd58, 9) || U8(v_igk) <= c_v_igk_rly_main_diag) {
        Reset_Dc2b4_028();
    } else if (DELAY != 0) {
        DELAY--;
    } else {
        if (U8(vb) < c_vb_rly_main_diag)
            COUNT++;
        if (TEST != 0) {
            TEST--;
        } else {
            if (COUNT >= c_t_thd_rly_main_diag) {
                U8(dtc_test_result) = 2;
                bus_off_dtc();
            } else if (!(U8(can_d568) & 1)) {
                bus_off_dtc();
            }
            TEST = c_t_rly_main_diag;
            COUNT = 0;
        }
    }
    if (!TST(U16(lv_er_carb_b4), 13)) {
        U8(pwl_dly_ctr)++;
        _putbit(1, U16(lv_er_carb_b4), 13);
        U8(can_d572) |= 0x20;
    }
}

void Reset_Dc2b4_028(void)
{
    DELAY = c_t_dly_rly_main_diag;
    TEST = c_t_rly_main_diag;
    COUNT = 0;
}

void Diag_Lam_Lim_d1cc(void)
{
    unsigned cam = U16(lv_cam_err), igc = U16(lv_dur_igc_0_err), b4 = U16(lv_er_carb_b4);
    _Bool idle = TST(U16(lv_cdn_diag_maf_dif_ch_int), 14);

    if (!TST(U16(lv_err_pres_mwss), 4))
        return;
    if ((cam & 0x7DAF) || TST(U16(lv_lam_lim_1_err), 0) || (igc & 0x000F) || TST(b4, 4)) {
        _putbit(1, U16(lv_er_carb_b4), 15);
        _putbit(1, U16(lv_er_carb_b4), 14);
        if (!TST(U16(lv_cdn_diag_maf_dif_ch_int), 11))
            U16(g_f872) &= 0xFFFB;
    } else {
        _putbit(0, U16(lv_er_carb_b4), 15);
        _putbit(TST(U16(lv_cdn_diag_maf_dif_ch_int), 11), U16(lv_er_carb_b4), 14);
    }
    if (U16(state_th_diag) != 1)
        return;
    Get_IP_Byte_Y_Axis(CAL_AT(sstm_tkw_1_8), U8(tco_st));
    if (!idle) {
        if (Get_IP_Byte_2D_Table(CAL_AT(ip_tco_lam_min__tco_st)) >= U8(tco_mes))
            return;
    } else if (Get_IP_Byte_2D_Table(CAL_AT(ip_tco_lam_min_is__tco_st)) >= U8(tco_mes)) {
        return;
    }
    if (TST(U16(lv_err_pres_mwss), 5))
        U8(dtc_test_result) = 8;
    DTC_Update_Immediate(0xD1CC, 0x53BA);
    _putbit(TST(dtc_status_work, 6), U16(lv_lam_lim_1_err), 2);
    if (U8(lv_lam_d1d6) & 0x20)
        U16(diag_f864) &= 0xFFFB;
}

unsigned long Calc_CatHeat_State(void)
{
    _putbit(1, lv_ch, 2);
    return 0x54454544UL;
}

unsigned Is_CCP_Active(void)
{
    return (U16(ccp_e79e) & 0x4000) == 0;
}

unsigned RetC_1_142(void)
{
    return 1;
}

unsigned RetC_1_14c(void)
{
    return 1;
}

unsigned RetC_1_156(void)
{
    return 1;
}

void Set_ADDRSEL2_15a(void)
{
    ZS_SFR16(ADDRSEL2_FE1A) = 0x0904;
}
