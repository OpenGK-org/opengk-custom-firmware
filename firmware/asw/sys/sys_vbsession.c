/*
 * The injector outputs' diagnosis (Diag_IV_Combustion: the output stages,
 * secondary air and EGR checked, each cylinder's injector fault taken from
 * the stage words through the masks at 6344H, the misfire inhibit bits
 * from dtc_cond_s1-s3) and the supply-voltage-gated session manager
 * (ProgSession_StateMachine_VbGated): the battery and ignition voltages
 * (vb, v_igk), the voltage windows in can_fd58 (bit 10 a jump start, 11
 * and 12 the OBD windows, 9 the ignition on), then bl_prog_session_state
 * 0-5 (0 running, 1 synchronising, 2 run-on, 3 the run-on delay g_fbdc,
 * 4 off, 5 inhibited by the scheduler's diagnosis), which stops and
 * re-arms the injection, ignition and crank capture around a session and
 * drives the fuel pump.
 *
 * The session's `JMPI` table at 0A234CH (data_0xa0500.a66) still lists its
 * arms, near functions here (L_A500C ... L_A4FC6); the dispatcher is a
 * switch and their shared tail (clearing sched_flags2 bit 15) the end of
 * it. Both far; callers read nothing these leave (tools/callers.py). Split
 * from sys_combustion.a66, which keeps Reset_CC28IC_e22 and
 * Output_CC12_P2_12_Disable (their caller reads R13-R15 after them).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"

void Diag_IV_Combustion(void) __asm__("DIAG_IV_COMBUSTION");
void ProgSession_StateMachine_VbGated(void) __asm__("PROGSESSION_STATEMACHINE_VBGATED");
void _near L_A500C(void) __asm__("L_A500C");
void _near L_A50B2(void) __asm__("L_A50B2");
void _near L_A513E(void) __asm__("L_A513E");
void _near L_A519A(void) __asm__("L_A519A");
void _near L_A51DA(void) __asm__("L_A51DA");
void _near L_A4FC6(void) __asm__("L_A4FC6");

void Diag_Output_Stage(void) __asm__("DIAG_OUTPUT_STAGE");
void Diag_Output_SecAir(void) __asm__("DIAG_OUTPUT_SECAIR");
void Diag_Output_EGR(void) __asm__("DIAG_OUTPUT_EGR");
void write_eeprom_ti_co_is(void) __asm__("WRITE_EEPROM_TI_CO_IS");
void Clr_Diag_fd62_RetStatus(void) __asm__("CLR_DIAG_FD62_RETSTATUS");
void SMARTRA_Phase_Sync(void) __asm__("SMARTRA_PHASE_SYNC");
void vb_sub(void) __asm__("VB_SUB");
void EngCrank_StopTimingCapture(void) __asm__("ENGCRANK_STOPTIMINGCAPTURE");
void EngCrank_ArmTimingCapture(void) __asm__("ENGCRANK_ARMTIMINGCAPTURE");
void EngInj_DisableOutputs(void) __asm__("ENGINJ_DISABLEOUTPUTS");
void EngInj_ArmOutputs(void) __asm__("ENGINJ_ARMOUTPUTS");
void EngIgn_DisableOutputs(void) __asm__("ENGIGN_DISABLEOUTPUTS");
void EngIgn_ArmOutputs(void) __asm__("ENGIGN_ARMOUTPUTS");
void FuelPump_Out_1(void) __asm__("FUELPUMP_OUT_1");
void FuelPump_Out_2(void) __asm__("FUELPUMP_OUT_2");
void FuelPump_Out_3(void) __asm__("FUELPUMP_OUT_3");
void FuelPump_Out_4(void) __asm__("FUELPUMP_OUT_4");
void FuelPump_Out_5(void) __asm__("FUELPUMP_OUT_5");
void FuelPump_Out_6(void) __asm__("FUELPUMP_OUT_6");
void Ctl_FuelPump(void) __asm__("CTL_FUELPUMP");
void Set_FuelPump_Latch(void) __asm__("SET_FUELPUMP_LATCH");
void Set_FuelPump_Latch_2(void) __asm__("SET_FUELPUMP_LATCH_2");
void Set_FuelPump_RunOn(void) __asm__("SET_FUELPUMP_RUNON");
void Set_Out_FuelReq_4(void) __asm__("SET_OUT_FUELREQ_4");
void FuelCut_TrailThrottle(void) __asm__("FUELCUT_TRAILTHROTTLE");
void Calc_Crank_Err_LIH(void) __asm__("CALC_CRANK_ERR_LIH");
void Nop_e5d32(void) __asm__("NOP_E5D32");
void Nop_e5d34(void) __asm__("NOP_E5D34");
void Tail_f0a52cc_b26(void) __asm__("TAIL_F0A52CC_B26");
void Tail_f0c7b8c_d2c(void) __asm__("TAIL_F0C7B8C_D2C");
void c_t_max_ecu_sub(void) __asm__("C_T_MAX_ECU_SUB");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define U8 ZS_U8
#define U16 ZS_U16
#define ST U8(bl_prog_session_state)
#define INH U8(lv_sched_diag_inh)
#define IGN TST(can_fd58, 9)
#define IV_MASK ((const unsigned *)0x6344U)                 /* 0A2344H, page 28H (DPP1) */

void Diag_IV_Combustion(void)
{
    unsigned char m, k, r = 0;

    Diag_Output_Stage();
    Diag_Output_SecAir();
    Diag_Output_EGR();
    m = U8(diag_f59a);
    for (k = 0; k < 4; k++) {
        if (!(m & (1U << k)))
            continue;
        if (U16(diag_fbaa) & U16(diag_fba8) & IV_MASK[k])
            U8(diag_iv) |= (unsigned char)(1U << k);
        U8(inj_cc_5) &= (unsigned char)~(1U << k);
    }
    U8(diag_f59a) = U8(inj_cc_5);
    if (TST(dtc_cond_s1, 1) || TST(U16(dtc_cond_s2), 1) || TST(U16(dtc_cond_s3), 1))
        r = 1;
    if (TST(dtc_cond_s1, 3) || TST(U16(dtc_cond_s2), 3) || TST(U16(dtc_cond_s3), 3))
        r |= 2;
    if (TST(dtc_cond_s1, 5) || TST(U16(dtc_cond_s2), 5) || TST(U16(dtc_cond_s3), 5))
        r |= 4;
    if (TST(dtc_cond_s1, 7) || TST(U16(dtc_cond_s2), 7) || TST(U16(dtc_cond_s3), 7))
        r |= 8;
    U8(iv_diag_mis) |= r;
}

/* the engine stopped for the session: crank capture, injection, ignition */
static void stop(void)
{
    EngCrank_StopTimingCapture();
    EngInj_DisableOutputs();
    EngIgn_DisableOutputs();
}

static void rearm(void)
{
    EngInj_ArmOutputs();
    EngIgn_ArmOutputs();
    EngCrank_ArmTimingCapture();
}

/* 0: running */
void _near L_A500C(void)
{
    Set_Out_FuelReq_4();
    if (!IGN) {
        stop();
        c_t_max_ecu_sub();
        ST = 4;
    } else if (INH != 0) {
        stop();
        FuelPump_Out_1();
        ST = 5;
    } else if (U8(stop_eng) != 0) {
        stop();
        Ctl_FuelPump();
        rearm();
    } else if (U8(run_eng) != 0) {
        Set_FuelPump_Latch();
        if (U8(syn_eng) != 0) {
            FuelCut_TrailThrottle();
            ST = 2;
        } else {
            ST = 1;
        }
    }
}

/* 1: synchronising */
void _near L_A50B2(void)
{
    Tail_f0c7b8c_d2c();
    if (!IGN) {
        stop();
        FuelPump_Out_2();
        ST = 4;
    } else if (INH != 0) {
        stop();
        FuelPump_Out_3();
        ST = 5;
    } else if (U8(stop_eng) != 0) {
        EngInj_DisableOutputs();
        EngIgn_DisableOutputs();
        FuelPump_Out_3();
        rearm();
        ST = 0;
    } else if (U8(syn_eng) != 0) {
        FuelCut_TrailThrottle();
        ST = 2;
    }
}

/* 2: the run-on */
void _near L_A513E(void)
{
    if (INH != 0) {
        stop();
        FuelPump_Out_4();
        ST = 5;
    } else if (!IGN) {
        Set_FuelPump_RunOn();
        U16(g_fbdc) = 0xFFFF;
        ST = 3;
    } else if (U8(stop_eng) != 0) {
        EngInj_DisableOutputs();
        EngIgn_DisableOutputs();
        FuelPump_Out_4();
        rearm();
        ST = 0;
    }
}

/* 3: the run-on's delay */
void _near L_A519A(void)
{
    if (IGN) {
        Set_FuelPump_Latch_2();
        ST = 2;
    } else if (U8(stop_eng) != 0 || U16(g_fbdc)-- == 0) {
        stop();
        FuelPump_Out_5();
        ST = 4;
    }
}

/* 4: off */
void _near L_A51DA(void)
{
    Nop_e5d32();
    if (!IGN || TST(sched_flags, 0))
        return;
    Calc_Crank_Err_LIH();
    if (INH != 0) {
        ST = 5;
    } else {
        rearm();
        ST = 0;
    }
}

/* 5: inhibited */
void _near L_A4FC6(void)
{
    Nop_e5d34();
    if (!IGN) {
        EngInj_DisableOutputs();
        EngIgn_DisableOutputs();
        c_t_max_ecu_sub();
        ST = 4;
    } else if (INH == 0) {
        EngInj_DisableOutputs();
        EngIgn_DisableOutputs();
        Tail_f0a52cc_b26();
        rearm();
        ST = 0;
    }
}

/* both voltages over x, or within [lo, hi] */
#define OVER(x) (U8(vb) > (x) || U8(v_igk) > (x))
#define WITHIN(lo, hi) (U8(vb) >= (lo) && U8(v_igk) >= (lo) && U8(vb) <= (hi) && U8(v_igk) <= (hi))

void ProgSession_StateMachine_VbGated(void)
{
    U8(vb) = (unsigned char)(U16(maf_avg2) >> 2);
    U8(v_igk) = (unsigned char)(U16(maf_avg) >> 2);
    if (!(INH & 1))
        _putbit(OVER(c_vb_min_jump), can_fd58, 10);
    else
        _putbit(OVER(0x0E), can_fd58, 10);
    if (TST(can_fd58, 14)) {
        _putbit(0, can_fd58, 11);
        _putbit(0, can_fd58, 12);
        if (IGN) {
            _putbit(0, can_fd58, 9);
            write_eeprom_ti_co_is();
        }
        Clr_Diag_fd62_RetStatus();
    } else {
        if (!(INH & 1)) {
            _putbit(WITHIN(c_vb_min_obd1, c_vb_max_diag), can_fd58, 11);
            _putbit(WITHIN(c_vb_min_obd2, c_vb_max_diag), can_fd58, 12);
        } else {
            _Bool ok = U8(vb) >= 9 && U8(v_igk) >= 9;

            _putbit(ok, can_fd58, 11);
            _putbit(ok, can_fd58, 12);
        }
        if (!IGN) {
            _putbit(1, can_fd58, 9);
            SMARTRA_Phase_Sync();
        }
        vb_sub();
    }
    switch (ST) {
    case 0: L_A500C(); break;
    case 1: L_A50B2(); break;
    case 2: L_A513E(); break;
    case 3: L_A519A(); break;
    case 4: L_A51DA(); break;
    case 5: L_A4FC6(); break;
    default:
        stop();
        FuelPump_Out_6();
        ST = 5;
        break;
    }
    _putbit(0, sched_flags2, 15);
}
