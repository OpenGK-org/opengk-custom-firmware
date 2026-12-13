/*
 * OBD-II mode 01: the PID dispatcher (the request's PID 00H-4EH, the
 * answer from the request's next byte on, its length in RL4; 0FEH a PID
 * not supported, 0FFH mode 01 off, flags_fd8e bit 4) and its PIDs: the
 * supported-PID masks, the monitor status since the DTCs were cleared
 * (01H: the confirmed emission DTCs, the catalyst and O2 groups, the
 * readiness) and in this cycle (41H), the fuel system, load, temperatures,
 * trims, speeds, timing, air mass, throttle, the O2 sensors, the OBD
 * standard, the run time and distances, purge, fuel level, EVAP and
 * barometric pressure, the catalyst temperatures, the module voltage,
 * the absolute load, the equivalence ratio.
 *
 * The dispatcher is a far function (comm_process.c calls it) and becomes
 * a switch; the PIDs, which the table at 0A1AFEH still lists by offset,
 * are near functions taking the answer's pointer (the dispatcher's R9)
 * and returning the length (its RL7), and RetC_fe_936/RetC_ff_93c the
 * "not supported" and "off" answers; L_E0940, the shared tail, is the
 * return. Callers read nothing else afterwards: the tail restored R6-R9
 * (tools/callers.py). Replaces comm_m01.a66, bank/bank_o2.a66,
 * conf/conf_m01.a66 and the PIDs 30H-4EH of comm_m01_2.a66 (the KWP record
 * services there stay).
 */
#include "tables.h"
#include <c166.h>
#include "zone_syms.h"
#include "dtc_ids.h"
#include "obd_ids.h"
#include "cal.h"
#include "rt.h"
#include "asw/comm/comm.h"
#include "asw/misc/misc.h"
#include "bits.h"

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
unsigned char _near OBD_M01_PID3E_CatTemp_B1S2(unsigned char *p) __asm__("OBD_M01_PID3E_CATTEMP_B1S2");
unsigned char _near OBD_M01_PID40_SupportedPID_41_60(unsigned char *p) __asm__("OBD_M01_PID40_SUPPORTEDPID_41_60");
unsigned char _near OBD_M01_PID41_MonitorStatus_ThisCycle(unsigned char *p) __asm__("OBD_M01_PID41_MONITORSTATUS_THISCYCLE");
unsigned char _near OBD_M01_PID42_CtrlModuleVoltage(unsigned char *p) __asm__("OBD_M01_PID42_CTRLMODULEVOLTAGE");
unsigned char _near OBD_M01_PID43_AbsoluteLoad(unsigned char *p) __asm__("OBD_M01_PID43_ABSOLUTELOAD");
unsigned char _near OBD_M01_PID44_CmdEquivRatio(unsigned char *p) __asm__("OBD_M01_PID44_CMDEQUIVRATIO");
unsigned char _near OBD_M01_PID45_RelThrottlePos(unsigned char *p) __asm__("OBD_M01_PID45_RELTHROTTLEPOS");
unsigned char _near OBD_M01_PID46_AmbientAirTemp(unsigned char *p) __asm__("OBD_M01_PID46_AMBIENTAIRTEMP");
unsigned char _near OBD_M01_PID4D_TimeMILOn(unsigned char *p) __asm__("OBD_M01_PID4D_TIMEMILON");
unsigned char _near OBD_M01_PID4E_TimeSinceDTCClear(unsigned char *p) __asm__("OBD_M01_PID4E_TIMESINCEDTCCLEAR");

#define U8(n) ZS_U8(n)
#define U16(n) ZS_U16(n)
#define DIAGCP (U8(conf_diagcp) != 0)
#define DONE4(n) ((U8(n) & 4) != 0)
#define FM ((const unsigned char *)fmy_f_list__addr)                   /* the fault memory's ids */
#define REC0(id) (*(const unsigned char *)(dtc_table__addr + 14U * (id)))
#define DESC0(id) (*(const unsigned char *)(dtc_desc__near + 22U * (id)))  /* page 28H, DPP1 */
#define GROUP(i) (*(const unsigned char *)((obd_grp_dtc_ids__near + 0x6U) + (i)))
#define T_SEG_DESC (*(const unsigned char *)(dtc_desc__near + 22U * DTC_ID_0x45_P0315_T_SEG))
#define MIS_DESC (*(const unsigned char *)(dtc_desc__near + 22U * DTC_ID_0x46_P0300_MIS))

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

    if (!FLAG(conf_fmy_obd))
        return RetC_ff_93c();
    switch (req[0]) {
    case OBD_PID_0x00_SUPPORTED_01_20: return OBD_M01_PID00_SupportedPID_01_20(p);
    case OBD_PID_0x01_MONITOR_STATUS: return OBD_M01_PID01_MonitorStatus_SinceClear(p);
    case OBD_PID_0x03_FUEL_SYSTEM_STATUS: return OBD_M01_PID03_FuelSystemStatus(p);
    case OBD_PID_0x04_ENGINE_LOAD: return OBD_M01_PID04_CalcEngineLoad(p);
    case OBD_PID_0x05_COOLANT_TEMP: return OBD_M01_PID05_CoolantTemp(p);
    case OBD_PID_0x06_STFT_B1: return OBD_M01_PID06_STFT_B1(p);
    case OBD_PID_0x07_LTFT_B1: return OBD_M01_PID07_LTFT_B1(p);
    case OBD_PID_0x0B_INTAKE_MAP: return OBD_M01_PID0B_IntakeMAP_Unsupported(p);
    case OBD_PID_0x0C_ENGINE_RPM: return OBD_M01_PID0C_EngineRPM(p);
    case OBD_PID_0x0D_VEHICLE_SPEED: return OBD_M01_PID0D_VehicleSpeed(p);
    case OBD_PID_0x0E_TIMING_ADVANCE: return OBD_M01_PID0E_TimingAdvance(p);
    case OBD_PID_0x0F_INTAKE_AIR_TEMP: return OBD_M01_PID0F_IntakeAirTemp(p);
    case OBD_PID_0x10_MAF: return OBD_M01_PID10_MAF(p);
    case OBD_PID_0x11_THROTTLE_POS: return OBD_M01_PID11_ThrottlePos(p);
    case OBD_PID_0x13_O2_SENSORS_PRESENT: return OBD_M01_PID13_O2SensorsPresent(p);
    case OBD_PID_0x14_O2_B1S1: return OBD_M01_PID14_O2_B1S1_V_STFT(p);
    case OBD_PID_0x15_O2_B1S2: return OBD_M01_PID15_O2_B1S2_V(p);
    case OBD_PID_0x18_O2_B2S1: return OBD_M01_PID18_O2_B2S1_Unsupported(p);
    case OBD_PID_0x19_O2_B2S2: return OBD_M01_PID19_O2_B2S2_Unsupported(p);
    case OBD_PID_0x1C_OBD_STANDARD: return OBD_M01_PID1C_OBDStandard(p);
    case OBD_PID_0x1F_RUN_TIME: return OBD_M01_PID1F_RunTimeSinceStart(p);
    case OBD_PID_0x20_SUPPORTED_21_40: return OBD_M01_PID20_SupportedPID_21_40(p);
    case OBD_PID_0x21_DIST_MIL_ON: return OBD_M01_PID21_DistWithMILOn(p);
    case OBD_PID_0x2E_COMMANDED_PURGE: return OBD_M01_PID2E_CommandedPurge(p);
    case OBD_PID_0x2F_FUEL_LEVEL: return OBD_M01_PID2F_FuelLevel_diagcpVol(p);
    case OBD_PID_0x30_WARMUPS_SINCE_CLEAR: return OBD_M01_PID30_WarmupsSinceClear(p);
    case OBD_PID_0x31_DIST_SINCE_CLEAR: return OBD_M01_PID31_DistSinceClear(p);
    case OBD_PID_0x32_EVAP_PRESSURE: return OBD_M01_PID32_EvapVaporPressure(p);
    case OBD_PID_0x33_BARO_PRESSURE: return OBD_M01_PID33_BaroPressure(p);
    case OBD_PID_0x3C_CAT_TEMP_B1S1: return OBD_M01_PID3C_CatTemp_B1S1(p);
    case OBD_PID_0x3E_CAT_TEMP_B1S2: return OBD_M01_PID3E_CatTemp_B1S2(p);
    case OBD_PID_0x40_SUPPORTED_41_60: return OBD_M01_PID40_SupportedPID_41_60(p);
    case OBD_PID_0x41_MONITOR_STATUS_CYCLE: return OBD_M01_PID41_MonitorStatus_ThisCycle(p);
    case OBD_PID_0x42_MODULE_VOLTAGE: return OBD_M01_PID42_CtrlModuleVoltage(p);
    case OBD_PID_0x43_ABSOLUTE_LOAD: return OBD_M01_PID43_AbsoluteLoad(p);
    case OBD_PID_0x44_COMMANDED_LAMBDA: return OBD_M01_PID44_CmdEquivRatio(p);
    case OBD_PID_0x45_RELATIVE_THROTTLE: return OBD_M01_PID45_RelThrottlePos(p);
    case OBD_PID_0x46_AMBIENT_AIR_TEMP: return OBD_M01_PID46_AmbientAirTemp(p);
    case OBD_PID_0x4D_TIME_MIL_ON: return OBD_M01_PID4D_TimeMILOn(p);
    case OBD_PID_0x4E_TIME_SINCE_CLEAR: return OBD_M01_PID4E_TimeSinceDTCClear(p);
    default: return RetC_fe_936();
    }
}

/* ---- the supported PIDs ---- */

unsigned char _near OBD_M01_PID00_SupportedPID_01_20(unsigned char *p)
{
    p[0] = FLAG(conf_lam_fitted) ? 0xBE : 0xB8;
    p[1] = 0x1F;
    p[2] = FLAG(conf_lam_fitted) ? 0xB8 : 0xA0;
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
    unsigned char b = FLAG(lv_conf_mis) ? 5 : 4;

    if (FLAG(conf_cat_eff_on))
        b |= 2;
    return b;
}

/* the non-continuous monitors supported (byte C) */
static unsigned char supported_c(void)
{
    return (FLAG(conf_cat_eff_on) ? 0x61 : 0) | (DIAGCP ? 4 : 0);
}

unsigned char _near OBD_M01_PID01_MonitorStatus_SinceClear(unsigned char *p)
{
    unsigned char n = 0, i, b;

    for (i = 0; i < U8(fmy_f_anz); i++)
        if ((REC0(FM[i]) & 4) && (DESC0(FM[i]) & 0x10))
            n++;
    /* the misfires (groups 2-5: the cylinders' DTCs): one for any cylinder, with P0315's
       record debounced; one more for two cylinders or more, with P0300's */
    if (!(T_SEG_DESC & 0x10) && (U8(dtc_rec_t_seg) & 0x20)) {
        for (i = 0; i < 4; i++)
            if (REC0(GROUP(2 + i)) & 4) {
                n++;
                break;
            }
    }
    if (!(MIS_DESC & 0x10) && (U8(dtc_rec_mis) & 0x20)) {
        unsigned char c = 0;

        for (i = 0; i < 4; i++)
            if (REC0(GROUP(2 + i)) & 4)
                c++;
        if (c >= 2)
            n++;
    }
    *p++ = TST(obd_sf, 8) ? (0x80 | n) : (0x7F & n);

    b = supported();
    if (FLAG(lv_conf_mis) && FLAG(lv_conf_kobd))
        b = TST(obd_rdy_cont, 0) ? b | 0x10 : b & 0xEF;
    if (FLAG(conf_cat_eff_on) && FLAG(lv_conf_kobd))
        b = TST(obd_rdy_cont, 1) ? b | 0x20 : b & 0xDF;
    *p++ = b;
    *p++ = supported_c();

    b = 0;
    if (FLAG(conf_cat_eff_on)) {
        if (U16(dtc_nrdy_dc_1_) & 0x8000)
            b = 1;
        if (!DONE4(dtc_done_o2_0) && !DONE4(dtc_done_o2_1) && !DONE4(dtc_done_o2_2) &&
            !DONE4(dtc_done_vls_up_puc) && !DONE4(dtc_done_vls_up_stk) && !DONE4(dtc_done_vls_down_puc) &&
            ((U16(dtc_nrdy_dc_2_) & 0x000E) || (U16(dtc_nrdy_dc_1_) & 0x0260)))
            b |= 0x20;
        if (!DONE4(dtc_done_o2h_0) && !DONE4(dtc_done_o2h_1) && (U16(dtc_nrdy_dc_1_) & 0x6000))
            b |= 0x40;
    }
    if (DIAGCP && !DONE4(dtc_done_cp_0) && !DONE4(dtc_done_cp_1) && !DONE4(dtc_done_cp_2) &&
        !DONE4(dtc_done_cp_3) && !DONE4(dtc_done_cp_4) && (U16(dtc_nrdy_dc_2_) & 0x3C40))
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
    if (FLAG(conf_cat_eff_on)) {
        if (U16(dtc_ncpl_1_) & 0x8000)
            b = 1;
        if (!(OPEN(lv_cps_err, 1, dtc_ncpl_2_, 0x02) || OPEN(lv_cps_err, 2, dtc_ncpl_2_, 0x04) ||
              OPEN(lv_cps_err, 3, dtc_ncpl_2_, 0x08) || OPEN(lv_lam_lim_1_err, 5, dtc_ncpl_1_, 0x20) ||
              OPEN(lv_lam_lim_1_err, 6, dtc_ncpl_1_, 0x40) || OPEN(lv_lam_lim_1_err, 9, dtc_ncpl_1_, 0x200)) &&
            ((U16(dtc_ncpl_2_) & 0x000E) || (U16(dtc_ncpl_1_) & 0x0260)))
            b |= 0x20;
        if (!(OPEN(lv_lam_lim_1_err, 13, dtc_ncpl_1_, 0x2000) || OPEN(lv_lam_lim_1_err, 14, dtc_ncpl_1_, 0x4000)) &&
            (U16(dtc_ncpl_1_) & 0x6000))
            b |= 0x40;
    }
    if (DIAGCP &&
        !(OPEN(lv_cps_err, 10, dtc_ncpl_2_, 0x400) || OPEN(lv_cps_err, 11, dtc_ncpl_2_, 0x800) ||
          OPEN(lv_cps_err, 12, dtc_ncpl_2_, 0x1000) || OPEN(lv_cps_err, 13, dtc_ncpl_2_, 0x2000) ||
          OPEN(lv_cps_err, 6, dtc_ncpl_2_, 0x40)) &&
        (U16(dtc_ncpl_2_) & 0x3C40))
        b |= 4;
    *p = b;
    return 4;
}

/* ---- the engine ---- */

/* the upstream sensor's state for the fuel system: inhibited, cold, or
   its voltage outside the diagnosis' band (comm_readiness.c's too) */
static unsigned char lam_open(void)
{
    if (FLAG(lv_obd_inh_lam_1))
        return 1;
    if (FLAG(lv_lsh_up_1_err) && teg_dyn < c_temp_min_ls_up)
        return 1;
    if (FLAG(lv_vls_up_1_stk_err) &&
        (lam_bank_1_ls_up_vls_up < c_vls_afr_min_diag || lam_bank_1_ls_up_vls_up >= c_vls_afl_max_diag))
        return 1;
    return 0;
}

unsigned char _near OBD_M01_PID03_FuelSystemStatus(unsigned char *p)
{
    if (!FLAG(conf_lam_fitted))
        return 0xFE;
    p[0] = OBD_Scale_FuelSys(lam_bank_1_lam_up_lam_up_carrier, lam_open());
    p[1] = 0;
    return 2;
}

/* the frame's air mass held at 0 or at its maximum (the cam fault's
   freeze-frame control), else -1 */
static int held(void)
{
    if (FLAG(lv_maf_err) && (U8(obd_ff_ctl) & 6))
        return 0;
    if (FLAG(lv_maf_err) && (U8(obd_ff_ctl) & 1))
        return 1;
    return -1;
}

unsigned char _near OBD_M01_PID04_CalcEngineLoad(unsigned char *p)
{
    int h;

    if (FLAG(lv_es))
        p[0] = 0;
    else if ((h = held()) >= 0)
        p[0] = h ? 0xFF : 0;
    else
        p[0] = (unsigned char)MAF_Load_U8(maf_mes);
    return 1;
}

unsigned char _near OBD_M01_PID43_AbsoluteLoad(unsigned char *p)
{
    unsigned v;
    int h;

    if (FLAG(lv_es)) {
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
    if (!FLAG(conf_lam_fitted))
        return 0xFE;
    p[0] = OBD_Scale_FuelTrim(lam_bank_1_lam_up_ti_lam);
    return 1;
}

unsigned char _near OBD_M01_PID07_LTFT_B1(unsigned char *p)
{
    if (!FLAG(conf_lam_fitted))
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
    OBD_Scale_RPM(p, n_eng);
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

    p[0] = (unsigned char)Sat_Sub_U16(0x110, (unsigned char)Mul_Q8_U8(a, 0xC0));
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
    p[0] = U8(conf_lam) != 1 ? 0 : FLAG(conf_cat_eff_on) ? 3 : 1;
    return 1;
}

unsigned char _near OBD_M01_PID14_O2_B1S1_V_STFT(unsigned char *p)
{
    if (!FLAG(conf_lam_fitted))
        return 0xFE;
    p[0] = (unsigned char)Mul_U16_SatByte((unsigned char)(lam_bank_1_ls_up_vls_up >> 2), 0x3EC);
    p[1] = OBD_Scale_FuelTrim(lam_bank_1_lam_up_ti_lam);
    return 2;
}

unsigned char _near OBD_M01_PID15_O2_B1S2_V(unsigned char *p)
{
    if (!FLAG(conf_lam_fitted))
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
    if (FLAG(conf_fmy_type4))
        p[0] = 6;
    else if (FLAG(conf_fmy_obd))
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

unsigned char _near OBD_M01_PID3E_CatTemp_B1S2(unsigned char *p)
{
    return word(p, cat_temp(U16(teg_cat_down_mdl_1)));
}

unsigned char _near OBD_M01_PID42_CtrlModuleVoltage(unsigned char *p)
{
    return word(p, (unsigned)Div_U32_U32((unsigned long)vb * 0x6590U, 0xFF));
}
