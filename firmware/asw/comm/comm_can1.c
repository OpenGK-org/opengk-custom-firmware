/*
 * The powertrain CAN (CAN1 at 0EF00H) and the after-start injection.
 *
 * Calc_TI_AS: the cylinders' after-start times, the start of injection and
 * their inhibit mask from the calibration unless the traction control
 * holds them (lv_asr_req bit 3); the canister purge's after-start duty.
 *
 * CAN1_Init: CAN1 stopped (C1CSR 0741H), its interrupt, bit timing
 * (3601H) and masks set, the 15 message objects loaded from the template
 * at 50B4H in page 28H, the controller started; the standard torque and
 * the received signals' defaults.
 *
 * CAN1_Periodic_Task: the torque intervention's plausibility
 * (state_tq_intv, tq_intv_rel_err), the variant's objects (TCS, ABS)
 * detected, the bus-off recovery (CAN1_Init) and its DTC, then, unless the
 * scheduler's diagnosis inhibits it, the frames received (object 0 the
 * TCU: gear, torque request, oil temperature, turbine speed; 2 the TCS:
 * the torque requests; 1 the ABS: the wheel speeds; each with its timeout
 * DTC, the arbitration re-armed when it was lost) and the engine's frames
 * sent (objects 0DH torque, 0CH status, 0BH ambient, 0AH the OBD
 * counters).
 *
 * kwp_bitasm_scratch composes the bit fields as the assembly did, so it
 * ends with the same value. The controller's registers are written
 * through `volatile`. All far; callers read nothing these leave
 * (tools/callers.py). Replaces comm_can1.a66.
 */
#include "tables.h"
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/comm/comm.h"
#include "asw/dtc/dtc.h"
#include "asw/tcu/tcu.h"
#include "bits.h"

void CAN1_Periodic_Task(void) __asm__("CAN1_PERIODIC_TASK");

#define U8 ZS_U8
#define U16 ZS_U16
#define C1W(n) (*(volatile unsigned *)n##__addr)
#define C1B(n) (*(volatile unsigned char *)n##__addr)
#define SCR U16(kwp_bitasm_scratch)
#define ASR U16(lv_asr_req)
#define ABS U16(abs_def)
#define ERR U16(lv_can_bus_off_err)
#define IGN TST(lv_ecu_stat, 9)
/* KWP 28H DisableNormalMessageTransmission (bit 8; 29H clears it): no frames sent,
   no timeout DTCs */
#define TX_OFF TST(U16(kwp_prog_flags), 8)
#define STND320 ((unsigned)U8(tq_stnd) * 320U)              /* the standard torque, x 5 << 6 */
/* the received frame (0F83CH: its configuration byte, then data bytes 0-7,
   can1_rx_d0-d7) and the one sent (0F832H: the configuration byte, DLC << 4 |
   8 for transmit, then can1_tx_b0-b7) */
#define RX(n) U8(can1_rx_d##n)                       /* data byte n (0-7) of the frame read */
#define TXB(n) U8(can1_tx_b##n)
/* the ABS frame's timeout, an unnamed calibration byte at 090242H (DPP0) */
#define CAN_90242 (*(const unsigned char *)can_90242__near)
#define TEMPLATE ((const unsigned *)can1_obj_template__near)                /* 0A10B4H (DPP1), 15 x 16 bytes */
#define OBJECTS ((volatile unsigned *)0xEF10U)              /* the message objects */

void Calc_TI_AS(void)
{
    if (!TST(U16(lv_asr_req), 3)) {
        U8(ti_as_0_) = c_ti_as_0;
        U8(ti_as_1_) = c_ti_as_1;
        U8(ti_as_2_) = c_ti_as_2;
        U8(ti_as_3_) = c_ti_as_3;
        U8(soi_as) = c_soi_as;
        if (!TST(U16(lv_maf_trim), 9)) {
            U8(inh_iv_as) = c_inh_iv_as;
            U8(msk_inj_cyl_ok) = TST(lv_conf_mis, 2) ? U8(inh_iv_as) | U8(inh_iv_mis) | U8(imob_inj_cut)
                                                     : c_inh_iv_as | U8(msk_cyl_igc_off) | U8(imob_inj_cut);
        }
    }
    if (!TST(U16(lv_iga_dif_max_er), 15))
        U16(cppwm_as) = c_cppwm_as;
}

void CAN1_Init(void)
{
    unsigned i;

    C1W(C1CSR) = 0x0741;
    C1W(C1IR) = 0x0100;
    C1W(C1BTR) = 0x3601;
    C1W(C1GMS) = 0xFFFF;
    C1W(C1UGML) = 0xFFFF;
    C1W(C1LGML) = 0xFFFF;
    C1W(C1UMLM) = 0xFFFF;
    C1W(C1LMLM) = 0xFFFF;
    for (i = 0; i < 0x78; i++)
        OBJECTS[i] = TEMPLATE[i];
    C1B(C1CSR) = 0;
    U8(tq_stnd) = c_tq_stnd;
    CAN1_SetDefault_TcuSignals();
    CAN1_SetDefault_TcsSignals();
    CAN1_SetDefault_WheelSpeeds();
}

/* a received torque byte to the request (x 320 tq_stnd / 256), at most 7FFFH */
static unsigned rx_torque(unsigned char v)
{
    unsigned r = MulDiv_U16_Round_Sat(v, STND320, 0x100);

    U16(can1_tq_scale_tmp) = r;
    return r < 0x7FFF ? r : 0x7FFF;
}

/* a torque to its byte sent (x 256 / 320 tq_stnd), 0 when not positive */
static unsigned char tx_torque(int t)
{
    unsigned r;

    if (t <= 0)
        return 0;
    r = MulDiv_U16_Round_Sat((unsigned)t, 0x100, STND320);
    U16(can1_tq_scale_tmp) = r;
    return r < 0xFF ? (unsigned char)r : 0xFF;
}

static void tcu_dtc(void)
{
    DTC_Update_Debounced(dtc_rec_timeout_tcu1__addr, DTC_DESC(DTC_ID_TIMEOUT_TCU1), c_abc_inc_timeout_tcu1, c_abc_max_timeout_tcu1);
    _putbit(TST(dtc_status_work, 6), ERR, 6);
    if (U8(dtc_done_timeout_tcu1) & 0x20)
        U16(dtc_ncpl_5_) &= 0xFFBF;
}

static void tcs_dtc(void)
{
    DTC_Update_Debounced(dtc_rec_timeout_tcs1__addr, DTC_DESC(DTC_ID_TIMEOUT_TCS1), c_abc_inc_timeout_tcs1, c_abc_max_timeout_tcs1);
    _putbit(TST(dtc_status_work, 6), ERR, 7);
    if (U8(dtc_done_timeout_tcs1) & 0x20)
        U16(dtc_ncpl_5_) &= 0xFF7F;
}

/* object 0: the TCU */
static void rx_tcu(void)
{
    unsigned char g, f;

    g = RX(0) & 7;
    U8(tar_gc) = g;
    U8(can_gear_tcu) = g;
    _putbit(g != 0, ABS, 2);
    _putbit((RX(0) & 0x08) != 0, ASR, 5);
    _putbit(TST(ASR, 5), ABS, 11);
    _putbit((RX(0) & 0x10) != 0, ABS, 6);
    _putbit((RX(0) & 0x20) != 0, ABS, 7);
    U8(swi_cc) = (RX(0) & 0xC0) >> 6;
    U8(g_sel_disp) = RX(1) & 0x0F;
    U8(f_tcu) = (RX(1) & 0x30) >> 4;
    U8(tcu_obd) = RX(2) & 0x0F;
    if (TST(lv_conf_mis, 4)) {
        if (U8(tcu_obd) & 4)
            U8(can_tcu_obd_status) |= 0x08;
        else
            U8(can_tcu_obd_status) &= 0xF7;
        if (U8(tcu_obd) & 8)
            U8(can_tcu_obd_status) |= 0x10;
        else
            U8(can_tcu_obd_status) &= 0xEF;
        f = U8(f_tcu);
        if (f < 3) {
            if (f == 1 || f == 2) {
                if (U8(tcu_obd) & 4) {
                    U8(dtc_done_p0700) = 0x24;
                    OBD_Readiness_Grp2(0x58);
                    U16(dtc_nrdy_5_) &= 0xFEFF;
                    U8(can_tcu_obd_status) |= 0x22;
                    U8(can_tcu_obd_status) &= 0xBF;
                }
                U8(dtc_test_result) = 8;
            } else {
                U8(can_tcu_obd_status) |= 0x42;
                U8(can_tcu_obd_status) &= 0xDF;
            }
            DTC_Update_Immediate(dtc_rec_p0700__addr, DTC_DESC(DTC_ID_P0700));
            _putbit(TST(dtc_status_work, 6), ERR, 8);
            if (U8(dtc_done_p0700) & 0x20)
                U16(dtc_ncpl_5_) &= 0xFEFF;
        }
    } else {
        U8(can_tcu_obd_status) = (U8(tcu_obd) & 4) ? 0x08 : 0;
    }
    _putbit((RX(2) & 0x10) != 0, ABS, 3);
    _putbit(TST(ABS, 3), ABS, 1);
    U8(tqi_tcu_can) = RX(3);
    U16(tqi_gs_req) = rx_torque(RX(3));
    U8(toil_gb) = RX(4);
    _putbit(RX(4) == 0xFF, ASR, 8);
    U16(n_tur_conv) = (unsigned)RX(6) << 8;
    U16(n_tur_conv) = (unsigned)(RX(5) + U16(n_tur_conv)) >> 2;
    _putbit(RX(6) == 0xFF && RX(5) == 0xFF, ASR, 9);
}

/* object 2: the TCS */
static void rx_tcs(void)
{
    SCR = RX(0);
    _putbit(TST(SCR, 0), ASR, 4);
    _putbit(TST(ASR, 4), ABS, 13);
    _putbit(TST(SCR, 7), ABS, 5);
    if (lc_inh_msr == 0) {
        _putbit(TST(SCR, 1), ASR, 7);
        _putbit(TST(ASR, 7), ASR, 6);
    } else {
        _putbit(0, ASR, 7);
        _putbit(0, ASR, 6);
    }
    SCR = RX(1);
    _putbit(TST(SCR, 0), ABS, 12);
    U8(wheel) = RX(2);
    U8(tqi_tcs_can) = RX(3);
    U16(tqi_asr_req) = rx_torque(RX(3));
    if (lc_tqi_msr_req_man != 0) {
        U16(tqi_msr_req) = c_tqi_msr_req_man;
    } else if (lc_inh_msr == 0) {
        U8(tqi_msr_can) = RX(4);
        U16(tqi_msr_req) = rx_torque(RX(4));
    } else {
        U8(tqi_msr_can) = 0;
        U16(tqi_msr_req) = rx_torque(0);
    }
    U8(tqi_slw_tcs_can) = RX(5);
    U16(tqi_asr_slw_req) = rx_torque(RX(5));
}

/* the frames received */
static void receive(void)
{
    if (TST(ABS, 4)) {
        if (CAN1_Rx_ReadObject(0) == 0) {
            U8(ctr_can_tcu_to) = 0;
            if (TST(ASR, 11) && !TX_OFF)
                tcu_dtc();
            if (TST(ERR, 6)) {
                _putbit(1, ASR, 10);
                CAN1_SetDefault_TcuSignals();
            } else {
                rx_tcu();
            }
        } else if (TST(ASR, 15) && C1W(C1AR1) == 0xE087) {
            if (TST(ASR, 11) && !TX_OFF) {
                if (++U8(ctr_can_tcu_to) >= c_max_timeout_tcu1) {
                    U8(dtc_test_result) = 8;
                    tcu_dtc();
                    U8(ctr_can_tcu_to) = 0;
                    if (TST(ERR, 6)) {
                        _putbit(1, ASR, 10);
                        CAN1_SetDefault_TcuSignals();
                    }
                }
            } else {
                U8(ctr_can_tcu_to) = 0;
            }
        } else {
            C1W(C1AR1) = 0xE087;
            C1W(C1MCFG1) &= 0xFF00;
            C1W(C1MCFG1) |= 0x0080;
            if (U16(ctr_wdt_service) >= 0x0D)
                _putbit(1, ASR, 15);
        }
    }
    if (!TST(lv_conf_mis, 3))
        return;
    if (CAN1_Rx_ReadObject(2) == 2) {
        U8(ctr_can_tcs_to) = 0;
        U8(ctr_can_tcs_arb_to) = 0;
        if (TST(ASR, 11) && !TX_OFF)
            tcs_dtc();
        if (TST(ERR, 7)) {
            _putbit(1, ASR, 10);
            CAN1_SetDefault_TcsSignals();
        } else {
            rx_tcs();
        }
    } else {
        if (U8(ctr_can_tcs_to) < 0xFF)
            U8(ctr_can_tcs_to)++;
        if (TST(ASR, 13) && C1W(C1AR3) == 0x602A) {
            if (TST(ASR, 11) && !TX_OFF) {
                if (++U8(ctr_can_tcs_arb_to) >= c_max_timeout_tcs1) {
                    U8(dtc_test_result) = 8;
                    tcs_dtc();
                    U8(ctr_can_tcs_arb_to) = 0;
                    if (TST(ERR, 7)) {
                        _putbit(1, ASR, 10);
                        CAN1_SetDefault_TcsSignals();
                    }
                }
            } else {
                U8(ctr_can_tcs_arb_to) = 0;
            }
        } else {
            C1W(C1AR3) = 0x602A;
            C1W(C1MCFG3) &= 0xFF00;
            C1W(C1MCFG3) |= 0x0080;
            if (U16(ctr_wdt_service) >= 0x31)
                _putbit(1, ASR, 13);
        }
    }
    /* object 1: the ABS */
    if (CAN1_Rx_ReadObject(1) == 1) {
        U8(ctr_can_abs_to) = 0;
        U8(wheel_fl_tcs) = RX(0);
        U8(wheel_fr_tcs) = RX(1);
        U8(wheel_rl_tcs) = RX(2);
        U8(wheel_rr_tcs) = RX(3);
    } else if (TST(ASR, 14) && C1W(C1AR2) == 0x003E) {
        if (TST(ASR, 11)) {
            if (++U8(ctr_can_abs_to) >= CAN_90242) {
                U8(ctr_can_abs_to) = 0;
                CAN1_SetDefault_WheelSpeeds();
            }
        } else {
            U8(ctr_can_abs_to) = 0;
        }
    } else {
        C1W(C1AR2) = 0x003E;
        C1W(C1MCFG2) &= 0xFF00;
        C1W(C1MCFG2) |= 0x0080;
        if (U16(ctr_wdt_service) >= 0x31)
            _putbit(1, ASR, 14);
    }
}

/* 0DH: the engine's torque */
static void tx_torque_frame(void)
{
    unsigned v;
    unsigned char m, t;

    U8(can1_tx_dlc) = 0x88;
    SCR = 0;
    _putbit(IGN, SCR, 0);
    _putbit(TST(U16(lv_cam_err), 5), SCR, 1);
    if (U8(ctr_can_tcs_to) < 0x32) {
        m = U8(tqi_msr_can);
        t = U8(tqi_tcs_can);
        if ((!TST(ASR, 4) && !TST(ASR, 7) && t == 0xFF && m == 0) ||
            (!TST(ASR, 4) && TST(ASR, 7) && m > 0 && t == (unsigned char)~m) ||
            (TST(ASR, 4) && !TST(ASR, 7) && t < 0xFF && m == 0)) {
            _putbit(1, SCR, 2);
            _putbit(1, ABS, 10);
        } else {
            _putbit(0, SCR, 2);
            _putbit(0, ABS, 10);
        }
    } else {
        _putbit(0, SCR, 2);
        _putbit(0, ABS, 10);
    }
    _putbit(TST(U16(lv_pl), 2), SCR, 3);
    switch (U8(state_tq_intv)) {
    case 0:
        _putbit(0, SCR, 4);
        _putbit(0, SCR, 5);
        break;
    case 1:
        _putbit(1, SCR, 4);
        _putbit(0, SCR, 5);
        break;
    case 2:
        _putbit(0, SCR, 4);
        _putbit(1, SCR, 5);
        break;
    default:
        _putbit(1, SCR, 4);
        _putbit(1, SCR, 5);
        break;
    }
    _putbit(TST(U16(state_out_fault), 14), SCR, 6);
    _putbit(TST(U16(lv_cam_err), 2) || TST(U16(lv_cam_err), 3), SCR, 7);   /* BCMP: V */
    TXB(0) = (unsigned char)SCR;
    U8(tqi_acor_can) = tx_torque((int)U16(tqi_av));
    TXB(1) = U8(tqi_acor_can);
    v = U16(n_eng) > 0x3FFF ? 0xFFFF : U16(n_eng) << 2;
    U8(can1_tx_b2) = (unsigned char)v;
    TXB(3) = (unsigned char)(v >> 8);
    U8(tqi_can) = tx_torque((int)U16(tqi_av_ems));
    TXB(4) = U8(tqi_can);
    U8(tqfr_can) = tx_torque((int)(0U - U16(tq_loss)));       /* NEG */
    TXB(5) = U8(tqfr_can);
    U8(can1_tx_b6) = TST(U16(lv_cam_err), 7) || TST(U16(lv_cam_err), 8) ? 0xFF : U8(vs);
    U8(can_ratio_tx) = U8(ratio_tqi_bas_max_stnd);
    TXB(7) = U8(can_ratio_tx);
    CAN1_Tx_SendObject(0x0D);
}

/* 0CH: the engine's status, the multiplexed byte every eighth call */
static void tx_status_frame(void)
{
    U8(can1_tx_dlc) = 0x78;
    if (U8(can_statusmux_div) == 0) {
        switch (U8(can_statusmux_idx)) {
        case 0:
            U8(can_statusmux_byte) = 0x11;
            if (IGN)
                U8(can_statusmux_idx) = 1;
            break;
        case 1:
            U8(can_statusmux_byte) = TST(ABS, 4) ? 0x40 : 0x4F;
            if (IGN)
                U8(can_statusmux_idx) = 2;
            break;
        case 2:
            if (TST(lv_conf_mis, 4)) {
                SCR = 0;
                _putbit(TST(U16(lv_pl), 11), SCR, 0);
                _putbit(TST(obd_sf, 13), SCR, 1);
                _putbit(TST(obd_sf, 13), SCR, 2);
                if (TST(obd_sf, 4))
                    SCR |= (U8(obd_ff_src) & 7U) << 3;
                U8(can_statusmux_byte) = (unsigned char)SCR | 0x80;
            } else {
                U8(can_statusmux_byte) = 0x80;
            }
            if (IGN)
                U8(can_statusmux_idx) = 3;
            break;
        case 3:
            U8(can_statusmux_byte) = U8(tq_stnd) | 0xC0;
            if (IGN)
                U8(can_statusmux_idx) = 0;
            break;
        default:
            U8(can_statusmux_idx) = 0;
            U8(can_statusmux_byte) = 0x11;
            break;
        }
        U8(can_statusmux_div) = 7;
    } else {
        U8(can_statusmux_div)--;
    }
    TXB(0) = U8(can_statusmux_byte);
    if (TST(U16(lv_cam_err), 12) || TST(U16(lv_cam_err), 13) || TST(U16(lv_cam_err), 14) ||
        TST(U16(lv_lam_lim_1_err), 0))
        TXB(1) = 0xFF;
    else
        TXB(1) = U8(tco);
    U8(can1_tx_b2) = U8(maf_fac_alti_mmv);
    SCR = 0;
    _putbit(TST(U16(lv_pl), 12), SCR, 0);
    _putbit(TST(U16(lv_cdn_diag_maf_dif_ch_int), 11), SCR, 1);
    SCR |= (unsigned)U8(conf_mil_fmy_sam) << 2;
    TXB(3) = (unsigned char)SCR;
    TXB(4) = 0;
    if (TST(U16(lv_cam_err), 0) || TST(U16(lv_cam_err), 1)) {
        U8(tps_can) = 0xFF;
    } else if (U8(tps) >= c_tps_max_can) {
        U8(tps_can) = 0xF5;
    } else if (TST(U16(lv_ct), 0)) {
        U8(tps_can) = 0x20;
    } else {
        unsigned d = (unsigned char)Sat_Sub_U8(U8(tps), c_tps_is_out);

        U8(tps_can) = (unsigned char)(Div_Ratio_U8_Sat(d * 0xD5U, (unsigned)c_tps_max_can << 8) + 0x20);
    }
    TXB(5) = U8(tps_can);
    U8(can1_tx_b6) = 0xFF;
    U16(can1_tx_b7) = 0;
    CAN1_Tx_SendObject(0x0C);
}

/* 0BH: the ambient pressure, the fuel consumption, the battery */
static void tx_ambient_frame(void)
{
    unsigned char c, a;

    U8(can1_tx_dlc) = 0x48;
    c = (unsigned char)Clamp_U16_v2(U8(maf_fac_alti_mmv), 0x4D, 0x85);
    a = (unsigned char)(((int)c * 31 - 0x953) / 0x38);    /* DIV (signed) */
    U8(amp_can) = a;
    SCR = (unsigned)a << 3;
    if (TST(ERR, 5) || (U16(obd_sf) & 0xC000)) {
        _putbit(1, SCR, 1);
        _putbit(1, ABS, 9);
    } else {
        _putbit(0, ABS, 9);
    }
    if (TST(lv_conf_mis, 8)) {
        _putbit(1, SCR, 2);
        _putbit(1, ABS, 8);
    } else {
        _putbit(0, SCR, 2);
        _putbit(0, ABS, 8);
    }
    TXB(0) = (unsigned char)SCR;
    U16(can1_tx_b1) = U16(fco_word_1_);
    TXB(3) = U8(vb);
    TXB(4) = 0;
    U16(can1_tx_b5) = 0;
    U16(can1_tx_b7) = 0;
    CAN1_Tx_SendObject(0x0B);
}

/* 0AH: the OBD counters */
static void tx_obd_frame(void)
{
    U8(can1_tx_dlc) = 0x88;
    TXB(0) = 0;
    TXB(1) = 0;
    U8(can1_tx_b2) = TST(U16(lv_cam_err), 10) ? 0xFF : U8(tia);
    SCR = 0;
    SCR = U8(state_dc_rbm) & 0x7F;
    if (TST(U16(lv_cat_diag_inh_1), 14))
        SCR |= 0x80;
    TXB(3) = (unsigned char)SCR;
    TXB(4) = (unsigned char)U16(ctr_igk_cyc_rbm);
    TXB(5) = (unsigned char)(U16(ctr_igk_cyc_rbm) >> 8);
    U8(can1_tx_b6) = (unsigned char)U16(ctr_cdn_obd_rbm);
    TXB(7) = (unsigned char)(U16(ctr_cdn_obd_rbm) >> 8);
    CAN1_Tx_SendObject(0x0A);
}

void CAN1_Periodic_Task(void)
{
    U8(tq_stnd) = c_tq_stnd;
    /* the torque intervention's plausibility */
    if (TST(U16(lv_asr_act), 6) || TST(U16(lv_act_aj), 9)) {
        if (U8(tqi_tcu_can) < 0xFF || (U8(tqi_tcs_can) < 0xFF && TST(lv_conf_mis, 3))) {
            unsigned req = U8(tqi_tcu_can) >= U8(tqi_tcs_can) ? U16(tqi_asr_req) : U16(tqi_gs_req);
            unsigned char e = (unsigned char)Div_Ratio_U8_Sat(Abs_Diff_S16((int)U16(tqi_av), (int)req), STND320);

            U8(tq_intv_rel_err) = e;
            if (e <= c_tq_intv_rel_err_max)
                U8(state_tq_intv) = 0;
            else
                U8(state_tq_intv) = TST(U16(lv_act_aj), 9) ? 1 : 2;
        } else {
            U8(state_tq_intv) = 0;
            U8(tq_intv_rel_err) = 0;
        }
    } else {
        U8(state_tq_intv) = 3;
        U8(tq_intv_rel_err) = 0xFF;
    }
    /* the variant's objects */
    if (!TST(ABS, 15) || TST(ABS, 14)) {
        if (!TST(lv_conf_mis, 3) && (C1W(C1MCR3) & 0x0300) == 0x0200)
            _putbit(1, lv_conf_mis, 3);
        if (!TST(ABS, 4) && (C1W(C1MCR1) & 0x0300) == 0x0200) {
            _putbit(1, lv_conf_mis, 10);
            _putbit(1, ABS, 4);
        }
        if (TST(ABS, 14)) {
            if (TST(lv_conf_mis, 3) && TST(ABS, 4))
                _putbit(0, ABS, 14);
        } else if (U16(ctr_wdt_service) >= 1000) {
            _putbit(1, ABS, 15);
        }
    }
    /* the bus-off */
    if (IGN) {
        if (C1B(can1_sr) & 0x80) {
            if (TST(ABS, 0)) {
                CAN1_Init();
                _putbit(0, ABS, 0);
            } else {
                _putbit(1, ABS, 0);
                C1B(C1CSR) &= 0x41;
            }
            U8(dtc_test_result) = 8;
        } else if (TST(ABS, 0)) {
            CAN1_Init();
            _putbit(0, ABS, 0);
        }
        if (TST(ASR, 11)) {
            DTC_Update_Debounced(dtc_rec_can_bus_off__addr, DTC_DESC(DTC_ID_CAN_BUS_OFF), c_abc_inc_can_bus_off, c_abc_max_can_bus_off);
            _putbit(TST(dtc_status_work, 6), ERR, 5);
            if (U8(dtc_done_can_bus_off) & 0x20)
                U16(dtc_ncpl_5_) &= 0xFFDF;
            if (TST(ERR, 5))
                _putbit(1, ASR, 10);
        } else {
            U8(dtc_test_result) = 0;
        }
    }
    if (IGN && U8(vb) >= c_vb_min_can_diag && U8(n_32) > c_n_min_can_diag) {
        if (U8(ctr_can_busoff) < c_t_dly_min_can_diag)
            U8(ctr_can_busoff)++;
        else
            _putbit(1, ASR, 11);
    } else {
        U8(ctr_can_busoff) = 0;
        _putbit(0, ASR, 11);
    }
    if (!(U8(lv_sched_diag_inh) & 1))
        receive();
    /* the frames sent */
    if (!TST(ASR, 12)) {
        if (U16(ctr_wdt_service) >= 0x0B)
            _putbit(1, ASR, 12);
    } else if (!TX_OFF) {
        tx_torque_frame();
        tx_status_frame();
        tx_ambient_frame();
        tx_obd_frame();
    }
    if (!TST(ERR, 5) && !TST(ERR, 6))
        _putbit(0, ASR, 10);
}
