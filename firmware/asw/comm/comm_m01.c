/*
 * OBD-II mode 01: the PID dispatcher (the request's PID 00H-4EH, the
 * answer from the request's next byte on, its length in RL4; 0FEH a PID
 * not supported, 0FFH mode 01 off, lv_conf_mis bit 4) and its PIDs: the
 * supported-PID masks, the monitor status since the DTCs were cleared
 * (01H: the confirmed emission DTCs, the catalyst and O2 groups, the
 * readiness) and in this cycle (41H), the fuel system, load, temperatures,
 * trims, speeds, timing, air mass, throttle, the O2 sensors, the OBD
 * standard, the run time and distances, purge, fuel level, EVAP and
 * barometric pressure, the catalyst temperatures, the module voltage,
 * the absolute load, the equivalence ratio.
 *
 * The dispatcher is a far function (comm_process.a66 calls it) and becomes
 * a switch; the PIDs, which the table at 0A1AFEH still lists by offset,
 * are near functions taking the answer's pointer (the dispatcher's R9)
 * and returning the length (its RL7), and RetC_fe_936/RetC_ff_93c the
 * "not supported" and "off" answers; L_E0940, the shared tail, is the
 * return. Callers read nothing else afterwards: the tail restored R6-R9
 * (tools/callers.py). Replaces comm_m01.a66, bank/bank_o2.a66,
 * conf/conf_m01.a66 and the PIDs 30H-4EH of comm_m01_2.a66 (the KWP record
 * services there stay).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

unsigned char KWP_OBD_Svc01_ReadPID(unsigned char *req) __asm__("KWP_OBD_SVC01_READPID");
unsigned char _near RetC_fe_936(void) __asm__("RETC_FE_936");
unsigned char _near RetC_ff_93c(void) __asm__("RETC_FF_93C");
unsigned char _near OBD_M01_PIDn_name(unsigned char *p) __asm__("OBD_M01_PIDn_NAME");
unsigned char _near OBD_M01_PID00_SupportedPID_01_20(unsigned char *p) __asm__("OBD_M01_PID00_SUPPORTEDPID_01_20");
unsigned char _near OBD_M01_PID01_MonitorStatus_SinceClear(unsigned char *p) __asm__("OBD_M01_PID01_MONITORSTATUS_SINCECLEAR");
unsigned char _near OBD_M01_PID03_FuelSystemStatus(unsigned char *p) __asm__("OBD_M01_PID03_FUELSYSTEMSTATUS");
unsigned char _near OBD_M01_PID04_CalcEngineLoad(unsigned char *p) __asm__("OBD_M01_PID04_CALCENGINELOAD");
unsigned char _near OBD_M01_PID05_CoolantTemp(unsigned char *p) __asm__("OBD_M01_PID05_COOLANTTEMP");
unsigned char _near OBD_M01_PID06_STFT_B1(unsigned char *p) __asm__("OBD_M01_PID06_STFT_B1");
unsigned char _near OBD_M01_PID07_LTFT_B1(unsigned char *p) __asm__("OBD_M01_PID07_LTFT_B1");
unsigned char _near OBD_M01_PID0B_IntakeMAP_Unsupported(unsigned char *p) __asm__("OBD_M01_PID0B_INTAKEMAP_UNSUPPORTED");
unsigned char _near OBD_M01_PID0C_EngineRPM(unsigned char *p) __asm__("OBD_M01_PID0C_ENGINERPM");
unsigned char _near OBD_M01_PID0D_VehicleSpeed(unsigned char *p) __asm__("OBD_M01_PID0D_VEHICLESPEED");
unsigned char _near OBD_M01_PID0E_TimingAdvance(unsigned char *p) __asm__("OBD_M01_PID0E_TIMINGADVANCE");
unsigned char _near OBD_M01_PID0F_IntakeAirTemp(unsigned char *p) __asm__("OBD_M01_PID0F_INTAKEAIRTEMP");
unsigned char _near OBD_M01_PID10_MAF(unsigned char *p) __asm__("OBD_M01_PID10_MAF");
unsigned char _near OBD_M01_PID11_ThrottlePos(unsigned char *p) __asm__("OBD_M01_PID11_THROTTLEPOS");
unsigned char _near OBD_M01_PID13_O2SensorsPresent(unsigned char *p) __asm__("OBD_M01_PID13_O2SENSORSPRESENT");
unsigned char _near OBD_M01_PID14_O2_B1S1_V_STFT(unsigned char *p) __asm__("OBD_M01_PID14_O2_B1S1_V_STFT");
unsigned char _near OBD_M01_PID15_O2_B1S2_V(unsigned char *p) __asm__("OBD_M01_PID15_O2_B1S2_V");
unsigned char _near OBD_M01_PID18_O2_B2S1_Unsupported(unsigned char *p) __asm__("OBD_M01_PID18_O2_B2S1_UNSUPPORTED");
unsigned char _near OBD_M01_PID19_O2_B2S2_Unsupported(unsigned char *p) __asm__("OBD_M01_PID19_O2_B2S2_UNSUPPORTED");
unsigned char _near OBD_M01_PID1C_OBDStandard(unsigned char *p) __asm__("OBD_M01_PID1C_OBDSTANDARD");
unsigned char _near OBD_M01_PID1F_RunTimeSinceStart(unsigned char *p) __asm__("OBD_M01_PID1F_RUNTIMESINCESTART");
unsigned char _near OBD_M01_PID20_SupportedPID_21_40(unsigned char *p) __asm__("OBD_M01_PID20_SUPPORTEDPID_21_40");
unsigned char _near OBD_M01_PID21_DistWithMILOn(unsigned char *p) __asm__("OBD_M01_PID21_DISTWITHMILON");
unsigned char _near OBD_M01_PID2E_CommandedPurge(unsigned char *p) __asm__("OBD_M01_PID2E_COMMANDEDPURGE");
unsigned char _near OBD_M01_PID2F_FuelLevel_diagcpVol(unsigned char *p) __asm__("OBD_M01_PID2F_FUELLEVEL_DIAGCPVOL");
unsigned char _near OBD_M01_PID30_WarmupsSinceClear(unsigned char *p) __asm__("OBD_M01_PID30_WARMUPSSINCECLEAR");
unsigned char _near OBD_M01_PID31_DistSinceClear(unsigned char *p) __asm__("OBD_M01_PID31_DISTSINCECLEAR");
unsigned char _near OBD_M01_PID32_EvapVaporPressure(unsigned char *p) __asm__("OBD_M01_PID32_EVAPVAPORPRESSURE");
unsigned char _near OBD_M01_PID33_BaroPressure(unsigned char *p) __asm__("OBD_M01_PID33_BAROPRESSURE");
unsigned char _near OBD_M01_PID3C_CatTemp_B1S1(unsigned char *p) __asm__("OBD_M01_PID3C_CATTEMP_B1S1");
unsigned char _near OBD_M01_PID3E_CatTemp_B2S1(unsigned char *p) __asm__("OBD_M01_PID3E_CATTEMP_B2S1");
unsigned char _near OBD_M01_PID40_SupportedPID_41_60(unsigned char *p) __asm__("OBD_M01_PID40_SUPPORTEDPID_41_60");
unsigned char _near OBD_M01_PID41_MonitorStatus_ThisCycle(unsigned char *p) __asm__("OBD_M01_PID41_MONITORSTATUS_THISCYCLE");
unsigned char _near OBD_M01_PID42_CtrlModuleVoltage(unsigned char *p) __asm__("OBD_M01_PID42_CTRLMODULEVOLTAGE");
unsigned char _near OBD_M01_PID43_AbsoluteLoad(unsigned char *p) __asm__("OBD_M01_PID43_ABSOLUTELOAD");
unsigned char _near OBD_M01_PID44_CmdEquivRatio(unsigned char *p) __asm__("OBD_M01_PID44_CMDEQUIVRATIO");
unsigned char _near OBD_M01_PID45_RelThrottlePos(unsigned char *p) __asm__("OBD_M01_PID45_RELTHROTTLEPOS");
unsigned char _near OBD_M01_PID46_AmbientAirTemp(unsigned char *p) __asm__("OBD_M01_PID46_AMBIENTAIRTEMP");
unsigned char _near OBD_M01_PID4D_TimeMILOn(unsigned char *p) __asm__("OBD_M01_PID4D_TIMEMILON");
unsigned char _near OBD_M01_PID4E_TimeSinceDTCClear(unsigned char *p) __asm__("OBD_M01_PID4E_TIMESINCEDTCCLEAR");

unsigned char OBD_Scale_FuelSys(unsigned carrier, unsigned char state) __asm__("OBD_SCALE_FUELSYS");
unsigned char OBD_Scale_FuelTrim(int trim) __asm__("OBD_SCALE_FUELTRIM");
unsigned char OBD_Scale_Temp(unsigned t) __asm__("OBD_SCALE_TEMP");
void OBD_Scale_RPM(unsigned char *p, unsigned n) __asm__("OBD_SCALE_RPM");
unsigned Tail_Div_Ratio_U8_Sat_89e(unsigned a) __asm__("TAIL_DIV_RATIO_U8_SAT_89E");
unsigned long Calc_CtrlModule_Voltage(unsigned long n __attribute__((c166_regparam("R4"))),
                                      unsigned long d __attribute__((c166_regparam("R10"))))
    __asm__("CALC_CTRLMODULE_VOLTAGE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define U8(n) ZS_U8(n)
#define U16(n) ZS_U16(n)
#define MIS lv_conf_mis
#define DIAGCP (U8(conf_diagcp) != 0)
#define DONE4(n) ((U8(n) & 4) != 0)
#define FM ((const unsigned char *)0xC3DBU)                   /* the fault memory's ids */
#define REC0(id) (*(const unsigned char *)(0xD0DAU + 14U * (id)))
#define DESC0(id) (*(const unsigned char *)(0x522EU + 22U * (id)))  /* page 28H, DPP1 */
#define GROUP(i) (*(const unsigned char *)(0x5AF8U + (i)))
#define CAT_DESC (*(const unsigned char *)0x581CU)            /* 0A181CH */
#define O2_DESC (*(const unsigned char *)0x5832U)             /* 0A1832H */

/* a word big-endian */
static unsigned char word(unsigned char *p, unsigned w)
{
    p[0] = (unsigned char)(w >> 8);
    p[1] = (unsigned char)w;
    return 2;
}

unsigned char _near RetC_fe_936(void)
{
    return 0xFE;
}

unsigned char _near RetC_ff_93c(void)
{
    return 0xFF;
}

unsigned char KWP_OBD_Svc01_ReadPID(unsigned char *req)
{
    unsigned char *p = req + 1;

    if (!TST(MIS, 4))
        return RetC_ff_93c();
    switch (req[0]) {
    case 0x00: return OBD_M01_PID00_SupportedPID_01_20(p);
    case 0x01: return OBD_M01_PID01_MonitorStatus_SinceClear(p);
    case 0x03: return OBD_M01_PID03_FuelSystemStatus(p);
    case 0x04: return OBD_M01_PID04_CalcEngineLoad(p);
    case 0x05: return OBD_M01_PID05_CoolantTemp(p);
    case 0x06: return OBD_M01_PID06_STFT_B1(p);
    case 0x07: return OBD_M01_PID07_LTFT_B1(p);
    case 0x0B: return OBD_M01_PID0B_IntakeMAP_Unsupported(p);
    case 0x0C: return OBD_M01_PID0C_EngineRPM(p);
    case 0x0D: return OBD_M01_PID0D_VehicleSpeed(p);
    case 0x0E: return OBD_M01_PID0E_TimingAdvance(p);
    case 0x0F: return OBD_M01_PID0F_IntakeAirTemp(p);
    case 0x10: return OBD_M01_PID10_MAF(p);
    case 0x11: return OBD_M01_PID11_ThrottlePos(p);
    case 0x13: return OBD_M01_PID13_O2SensorsPresent(p);
    case 0x14: return OBD_M01_PID14_O2_B1S1_V_STFT(p);
    case 0x15: return OBD_M01_PID15_O2_B1S2_V(p);
    case 0x18: return OBD_M01_PID18_O2_B2S1_Unsupported(p);
    case 0x19: return OBD_M01_PID19_O2_B2S2_Unsupported(p);
    case 0x1C: return OBD_M01_PID1C_OBDStandard(p);
    case 0x1F: return OBD_M01_PID1F_RunTimeSinceStart(p);
    case 0x20: return OBD_M01_PID20_SupportedPID_21_40(p);
    case 0x21: return OBD_M01_PID21_DistWithMILOn(p);
    case 0x2E: return OBD_M01_PID2E_CommandedPurge(p);
    case 0x2F: return OBD_M01_PID2F_FuelLevel_diagcpVol(p);
    case 0x30: return OBD_M01_PID30_WarmupsSinceClear(p);
    case 0x31: return OBD_M01_PID31_DistSinceClear(p);
    case 0x32: return OBD_M01_PID32_EvapVaporPressure(p);
    case 0x33: return OBD_M01_PID33_BaroPressure(p);
    case 0x3C: return OBD_M01_PID3C_CatTemp_B1S1(p);
    case 0x3E: return OBD_M01_PID3E_CatTemp_B2S1(p);
    case 0x40: return OBD_M01_PID40_SupportedPID_41_60(p);
    case 0x41: return OBD_M01_PID41_MonitorStatus_ThisCycle(p);
    case 0x42: return OBD_M01_PID42_CtrlModuleVoltage(p);
    case 0x43: return OBD_M01_PID43_AbsoluteLoad(p);
    case 0x44: return OBD_M01_PID44_CmdEquivRatio(p);
    case 0x45: return OBD_M01_PID45_RelThrottlePos(p);
    case 0x46: return OBD_M01_PID46_AmbientAirTemp(p);
    case 0x4D: return OBD_M01_PID4D_TimeMILOn(p);
    case 0x4E: return OBD_M01_PID4E_TimeSinceDTCClear(p);
    default: return RetC_fe_936();
    }
}

/* ---- the supported PIDs ---- */

unsigned char _near OBD_M01_PID00_SupportedPID_01_20(unsigned char *p)
{
    p[0] = TST(MIS, 0) ? 0xBE : 0xB8;
    p[1] = 0x1F;
    p[2] = TST(MIS, 0) ? 0xB8 : 0xA0;
    p[3] = 0x13;
    return 4;
}

unsigned char _near OBD_M01_PID20_SupportedPID_21_40(unsigned char *p)
{
    p[0] = 0x80;
    p[1] = (U8(conf_cp) != 0 ? 5 : 1) | (DIAGCP ? 2 : 0);
    p[2] = DIAGCP ? 0xE0 : 0xA0;
    p[3] = 0x15;
    return 4;
}

unsigned char _near OBD_M01_PID40_SupportedPID_41_60(unsigned char *p)
{
    p[0] = 0xFC;
    p[1] = 0x0C;
    p[2] = 0;
    p[3] = 0;
    return 4;
}

/* ---- the monitor status ---- */

/* the monitors supported (byte B), both PIDs */
static unsigned char supported(void)
{
    unsigned char b = TST(MIS, 2) ? 5 : 4;

    if (TST(MIS, 1))
        b |= 2;
    return b;
}

/* the non-continuous monitors supported (byte C) */
static unsigned char supported_c(void)
{
    return (TST(MIS, 1) ? 0x61 : 0) | (DIAGCP ? 4 : 0);
}

unsigned char _near OBD_M01_PID01_MonitorStatus_SinceClear(unsigned char *p)
{
    unsigned char n = 0, i, b;

    for (i = 0; i < U8(fmy_f_anz); i++)
        if ((REC0(FM[i]) & 4) && (DESC0(FM[i]) & 0x10))
            n++;
    if (!(CAT_DESC & 0x10) && (U8(obd_mon_cat_ena) & 0x20)) {
        for (i = 0; i < 4; i++)
            if (REC0(GROUP(2 + i)) & 4) {
                n++;
                break;
            }
    }
    if (!(O2_DESC & 0x10) && (U8(obd_mon_o2_ena) & 0x20)) {
        unsigned char c = 0;

        for (i = 0; i < 4; i++)
            if (REC0(GROUP(2 + i)) & 4)
                c++;
        if (c >= 2)
            n++;
    }
    *p++ = TST(obd_sf, 8) ? (0x80 | n) : (0x7F & n);

    b = supported();
    if (TST(MIS, 2) && TST(lv_pl, 15))
        b = TST(obd_rdy_cont, 0) ? b | 0x10 : b & 0xEF;
    if (TST(MIS, 1) && TST(lv_pl, 15))
        b = TST(obd_rdy_cont, 1) ? b | 0x20 : b & 0xDF;
    *p++ = b;
    *p++ = supported_c();

    b = 0;
    if (TST(MIS, 1)) {
        if (U16(obd_rdy_complete) & 0x8000)
            b = 1;
        if (!DONE4(dtc_done_o2_0) && !DONE4(dtc_done_o2_1) && !DONE4(dtc_done_o2_2) &&
            !DONE4(dtc_done_vls_up_puc) && !DONE4(dtc_done_vls_up_stk) && !DONE4(dtc_done_vls_down_puc) &&
            ((U16(obd_rdy_support) & 0x000E) || (U16(obd_rdy_complete) & 0x0260)))
            b |= 0x20;
        if (!DONE4(dtc_done_o2h_0) && !DONE4(dtc_done_o2h_1) && (U16(obd_rdy_complete) & 0x6000))
            b |= 0x40;
    }
    if (DIAGCP && !DONE4(dtc_done_cp_0) && !DONE4(dtc_done_cp_1) && !DONE4(dtc_done_cp_2) &&
        !DONE4(dtc_done_cp_3) && !DONE4(dtc_done_cp_4) && (U16(obd_rdy_support) & 0x3C40))
        b |= 4;
    *p = b;
    return 4;
}

/* a monitor not complete: a fault (err bit) not yet confirmed done */
#define OPEN(err, n, done, mask) (TST(err, n) && !(U16(done) & (mask)))

unsigned char _near OBD_M01_PID41_MonitorStatus_ThisCycle(unsigned char *p)
{
    unsigned char b = 0;

    *p++ = 0;
    *p++ = supported();
    *p++ = supported_c();
    if (TST(MIS, 1)) {
        if (U16(diag_f864) & 0x8000)
            b = 1;
        if (!(OPEN(lv_cps_err, 1, dtc_st_grp_cp, 0x02) || OPEN(lv_cps_err, 2, dtc_st_grp_cp, 0x04) ||
              OPEN(lv_cps_err, 3, dtc_st_grp_cp, 0x08) || OPEN(lv_lam_lim_1_err, 5, diag_f864, 0x20) ||
              OPEN(lv_lam_lim_1_err, 6, diag_f864, 0x40) || OPEN(lv_lam_lim_1_err, 9, diag_f864, 0x200)) &&
            ((U16(dtc_st_grp_cp) & 0x000E) || (U16(diag_f864) & 0x0260)))
            b |= 0x20;
        if (!(OPEN(lv_lam_lim_1_err, 13, diag_f864, 0x2000) || OPEN(lv_lam_lim_1_err, 14, diag_f864, 0x4000)) &&
            (U16(diag_f864) & 0x6000))
            b |= 0x40;
    }
    if (DIAGCP &&
        !(OPEN(lv_cps_err, 10, dtc_st_grp_cp, 0x400) || OPEN(lv_cps_err, 11, dtc_st_grp_cp, 0x800) ||
          OPEN(lv_cps_err, 12, dtc_st_grp_cp, 0x1000) || OPEN(lv_cps_err, 13, dtc_st_grp_cp, 0x2000) ||
          OPEN(lv_cps_err, 6, dtc_st_grp_cp, 0x40)) &&
        (U16(dtc_st_grp_cp) & 0x3C40))
        b |= 4;
    *p = b;
    return 4;
}

/* ---- the engine ---- */

/* the upstream sensor's state for the fuel system: inhibited, cold, or
   its voltage outside the diagnosis' band (comm_readiness.c's too) */
static unsigned char lam_open(void)
{
    if (TST(lv_inh_int_puc_1, 1))
        return 1;
    if (TST(lv_lam_lim_1_err, 11) && teg_dyn < c_temp_min_ls_up)
        return 1;
    if (TST(lv_lam_lim_1_err, 6) &&
        (lam_bank_1_ls_up_vls_up < c_vls_afr_min_diag || lam_bank_1_ls_up_vls_up >= c_vls_afl_max_diag))
        return 1;
    return 0;
}

unsigned char _near OBD_M01_PID03_FuelSystemStatus(unsigned char *p)
{
    if (!TST(MIS, 0))
        return 0xFE;
    p[0] = OBD_Scale_FuelSys(lam_bank_1_lam_up_lam_up_carrier, lam_open());
    p[1] = 0;
    return 2;
}

/* the frame's air mass held at 0 or at its maximum (the cam fault's
   freeze-frame control), else -1 */
static int held(void)
{
    if (TST(lv_cam_err, 2) && (U8(obd_ff_ctl) & 6))
        return 0;
    if (TST(lv_cam_err, 2) && (U8(obd_ff_ctl) & 1))
        return 1;
    return -1;
}

unsigned char _near OBD_M01_PID04_CalcEngineLoad(unsigned char *p)
{
    int h;

    if (TST(lv_cdn_diag_maf_dif_ch_int, 11))
        p[0] = 0;
    else if ((h = held()) >= 0)
        p[0] = h ? 0xFF : 0;
    else
        p[0] = (unsigned char)Tail_Div_Ratio_U8_Sat_89e(maf_mes);
    return 1;
}

unsigned char _near OBD_M01_PID43_AbsoluteLoad(unsigned char *p)
{
    unsigned v;
    int h;

    if (TST(lv_cdn_diag_maf_dif_ch_int, 11)) {
        v = 0;
    } else if ((h = held()) >= 0) {
        v = h ? 0xFFFF : 0;
    } else {
        unsigned long q = Div_U32_U16_Round32((unsigned long)maf_word << 8, maf_max_cor);

        v = Sel_Ovf_U16((unsigned)q, (unsigned)(q >> 16));
    }
    return word(p, v);
}

unsigned char _near OBD_M01_PID05_CoolantTemp(unsigned char *p)
{
    p[0] = OBD_Scale_Temp(tco_mes);
    return 1;
}

unsigned char _near OBD_M01_PID0F_IntakeAirTemp(unsigned char *p)
{
    p[0] = OBD_Scale_Temp(tia_mes);
    return 1;
}

unsigned char _near OBD_M01_PID46_AmbientAirTemp(unsigned char *p)
{
    p[0] = OBD_Scale_Temp(tam);
    return 1;
}

unsigned char _near OBD_M01_PID06_STFT_B1(unsigned char *p)
{
    if (!TST(MIS, 0))
        return 0xFE;
    p[0] = OBD_Scale_FuelTrim(lam_bank_1_lam_up_ti_lam);
    return 1;
}

unsigned char _near OBD_M01_PID07_LTFT_B1(unsigned char *p)
{
    if (!TST(MIS, 0))
        return 0xFE;
    p[0] = OBD_Scale_FuelTrim(lam_bank_1_lam_up_ti_ad_fac_mmv);
    return 1;
}

unsigned char _near OBD_M01_PID0B_IntakeMAP_Unsupported(unsigned char *p)
{
    (void)p;
    return 0xFE;
}

unsigned char _near OBD_M01_PID0C_EngineRPM(unsigned char *p)
{
    OBD_Scale_RPM(p, n_C93C);
    return 2;
}

unsigned char _near OBD_M01_PID0D_VehicleSpeed(unsigned char *p)
{
    p[0] = vs;
    return 1;
}

unsigned char _near OBD_M01_PID0E_TimingAdvance(unsigned char *p)
{
    unsigned char a = ZS_U8(ign_cc_3) < 0x17 ? 0x17 : ZS_U8(ign_cc_3);

    p[0] = (unsigned char)Sat_Sub_U16(0x110, (unsigned char)Ret_Const_fe0f(a, 0xC0));
    return 1;
}

unsigned char _near OBD_M01_PID10_MAF(unsigned char *p)
{
    return word(p, Read_MulDiv_MD(maf_kgh_mes, 0xDE));
}

unsigned char _near OBD_M01_PID11_ThrottlePos(unsigned char *p)
{
    p[0] = tps_mes;
    return 1;
}

unsigned char _near OBD_M01_PID45_RelThrottlePos(unsigned char *p)
{
    p[0] = (unsigned char)Div_Ratio_U8_Sat(tps_av, 0x32E0);
    return 1;
}

unsigned char _near OBD_M01_PID44_CmdEquivRatio(unsigned char *p)
{
    return word(p, lamb_sp < 0x800 ? lamb_sp << 5 : 0xFFFF);
}

/* ---- the O2 sensors ---- */

unsigned char _near OBD_M01_PID13_O2SensorsPresent(unsigned char *p)
{
    p[0] = U8(conf_lam) != 1 ? 0 : TST(MIS, 1) ? 3 : 1;
    return 1;
}

unsigned char _near OBD_M01_PID14_O2_B1S1_V_STFT(unsigned char *p)
{
    if (!TST(MIS, 0))
        return 0xFE;
    p[0] = (unsigned char)Mul_U16_SatByte((unsigned char)(lam_bank_1_ls_up_vls_up >> 2), 0x3EC);
    p[1] = OBD_Scale_FuelTrim(lam_bank_1_lam_up_ti_lam);
    return 2;
}

unsigned char _near OBD_M01_PID15_O2_B1S2_V(unsigned char *p)
{
    if (!TST(MIS, 0))
        return 0xFE;
    p[0] = (unsigned char)Mul_U16_SatByte((unsigned char)(U16(lam_bank_1_ls_down_struct_vls_down) >> 2), 0x3EC);
    p[1] = 0xFF;
    return 2;
}

unsigned char _near OBD_M01_PID18_O2_B2S1_Unsupported(unsigned char *p)
{
    (void)p;
    return 0xFE;
}

unsigned char _near OBD_M01_PID19_O2_B2S2_Unsupported(unsigned char *p)
{
    (void)p;
    return 0xFE;
}

/* ---- the OBD statistics and the rest ---- */

unsigned char _near OBD_M01_PID1C_OBDStandard(unsigned char *p)
{
    if (TST(MIS, 5))
        p[0] = 6;
    else if (TST(MIS, 4))
        p[0] = DIAGCP ? 1 : 4;
    else
        p[0] = 5;
    return 1;
}

unsigned char _near OBD_M01_PID1F_RunTimeSinceStart(unsigned char *p)
{
    return word(p, U16(t_ast_obd));
}

unsigned char _near OBD_M01_PID21_DistWithMILOn(unsigned char *p)
{
    return word(p, U16(ctr_km_mil_on));
}

unsigned char _near OBD_M01_PID2E_CommandedPurge(unsigned char *p)
{
    if (U8(conf_cp) == 0)
        return 0xFE;
    p[0] = (unsigned char)(U16(cppwm) >> 7);
    return 1;
}

unsigned char _near OBD_M01_PID2F_FuelLevel_diagcpVol(unsigned char *p)
{
    if (!DIAGCP)
        return 0xFE;
    p[0] = diagcp_vol;
    return 1;
}

unsigned char _near OBD_M01_PID30_WarmupsSinceClear(unsigned char *p)
{
    p[0] = U8(ctr_wup_dtc_clr);
    return 1;
}

unsigned char _near OBD_M01_PID31_DistSinceClear(unsigned char *p)
{
    return word(p, U16(dist_dtc_clr));
}

unsigned char _near OBD_M01_PID4D_TimeMILOn(unsigned char *p)
{
    return word(p, U16(t_act_mil));
}

unsigned char _near OBD_M01_PID4E_TimeSinceDTCClear(unsigned char *p)
{
    return word(p, U16(t_dtc_clr));
}

unsigned char _near OBD_M01_PID32_EvapVaporPressure(unsigned char *p)
{
    return word(p, (unsigned)(ZS_S16(dtp_sword) / 2));
}

unsigned char _near OBD_M01_PID33_BaroPressure(unsigned char *p)
{
    p[0] = (unsigned char)Sat_HiByte_ff(amp / 0x79U);
    return 1;
}

/* a catalyst temperature: (t + 280H) * 5 / 8 */
static unsigned cat_temp(unsigned t)
{
    return (unsigned)((unsigned long)(unsigned)(t + 0x280) * 5 >> 3);
}

unsigned char _near OBD_M01_PID3C_CatTemp_B1S1(unsigned char *p)
{
    return word(p, cat_temp(U16(temp_cat_mdl_1)));
}

unsigned char _near OBD_M01_PID3E_CatTemp_B2S1(unsigned char *p)
{
    return word(p, cat_temp(U16(teg_cat_down_mdl_1)));
}

unsigned char _near OBD_M01_PID42_CtrlModuleVoltage(unsigned char *p)
{
    return word(p, (unsigned)Calc_CtrlModule_Voltage((unsigned long)vb * 0x6590U, 0xFF));
}
