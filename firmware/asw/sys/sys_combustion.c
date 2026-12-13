/*
 * The injector outputs' diagnosis, the engine's power state machine, and
 * the CC28 and CC12 outputs switched off.
 *
 * Diag_IV_Combustion: the output stages, secondary air and EGR checked,
 * each cylinder's injector fault taken from the stage words through the
 * masks at 6344H, the misfire inhibit bits from dtc_cond_s1-s3.
 *
 * Calc_Eng_Pwr_State: the battery and ignition voltages (vb,
 * v_igk), the voltage windows in lv_ecu_stat (bit 10 a jump start, 11 and 12
 * the OBD windows, 9 the ignition on), then st_eng_pwr 0-5 (0 the
 * ignition on and the engine stopped, 1 synchronising, 2 running, 3 the
 * ignition off with the engine still turning, for at most t_dly_run_on, 4
 * off, 5 inhibited by the scheduler's diagnosis), which stops and re-arms
 * the injection, ignition and crank capture and drives the fuel pump; the
 * KWP and CCP programming wait for 0 or 5 (Is_Eng_Busy, the bootloader's
 * checks). The `JMPI` table at 0A234CH (data_0xa0500.a66)
 * still lists its arms, near functions here (Eng_St_Ready ... Eng_St_Inh); the
 * dispatcher is a switch and their shared tail (clearing sched_flags2 bit
 * 15) the end of it.
 *
 * Reset_CC28IC_e22 (CC28's interrupt, an extended SFR, and its mode in
 * CCM7) and Output_CC12_P2_12_Disable (CC12's interrupt and mode in CCM3,
 * P2.12 low): Stop_All_Outputs calls them on its way into the bootloader
 * (session.a66, CALLS 008H,02018H), which tools/callers.py assumes reads
 * R12-R15: these don't touch R13-R15 (checked in the generated code), nor
 * does anything Stop_All_Outputs calls after them that is C.
 *
 * All far; callers read nothing these leave (tools/callers.py). Replaces
 * sys_combustion.a66.
 */
#include "tables.h"
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"
#include "cal.h"
#include "asw/asw.h"
#include "asw/diag/diag.h"
#include "asw/fuel/fuel.h"
#include "asw/sw/sw.h"
#include "asw/sys/sys.h"
#include "bits.h"

void _near Eng_St_Ready(void) __asm__("ENG_ST_READY");
void _near Eng_St_Sync(void) __asm__("ENG_ST_SYNC");
void _near Eng_St_Run(void) __asm__("ENG_ST_RUN");
void _near Eng_St_Ign_Off(void) __asm__("ENG_ST_IGN_OFF");
void _near Eng_St_Off(void) __asm__("ENG_ST_OFF");
void _near Eng_St_Inh(void) __asm__("ENG_ST_INH");

#define U8 ZS_U8
#define U16 ZS_U16
#define ST U8(st_eng_pwr)
#define INH U8(lv_sched_diag_inh)
#define IGN TST(lv_ecu_stat, 9)
#define IV_MASK ((const unsigned *)iv_mask_tab__near)                 /* 0A2344H, page 28H (DPP1) */

void Diag_IV_Combustion(void)
{
    unsigned char m, k, r = 0;

    Diag_Output_Stage();
    Diag_Output_SecAir();
    Diag_Output_EGR();
    m = U8(msk_cyl_inj_diag);
    for (k = 0; k < 4; k++) {
        if (!(m & (1U << k)))
            continue;
        if (U16(stg_diag_msk_z2) & U16(stg_diag_msk_z1) & IV_MASK[k])
            U8(diag_iv) |= (unsigned char)(1U << k);
        U8(msk_cyl_inj) &= (unsigned char)~(1U << k);
    }
    U8(msk_cyl_inj_diag) = U8(msk_cyl_inj);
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

/* 0: the ignition on, the engine stopped */
void _near Eng_St_Ready(void)
{
    Set_Out_FuelReq_4();
    if (!IGN) {
        stop();
        Start_Tmr_Max_ECU();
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
void _near Eng_St_Sync(void)
{
    Call_Diag_DTC_Crk();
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

/* 2: running */
void _near Eng_St_Run(void)
{
    if (INH != 0) {
        stop();
        FuelPump_Out_4();
        ST = 5;
    } else if (!IGN) {
        Set_FuelPump_RunOn();
        U16(t_dly_run_on) = 0xFFFF;
        ST = 3;
    } else if (U8(stop_eng) != 0) {
        EngInj_DisableOutputs();
        EngIgn_DisableOutputs();
        FuelPump_Out_4();
        rearm();
        ST = 0;
    }
}

/* 3: the ignition off, the engine still turning */
void _near Eng_St_Ign_Off(void)
{
    if (IGN) {
        Set_FuelPump_Latch_2();
        ST = 2;
    } else if (U8(stop_eng) != 0 || U16(t_dly_run_on)-- == 0) {
        stop();
        FuelPump_Out_5();
        ST = 4;
    }
}

/* 4: off */
void _near Eng_St_Off(void)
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
void _near Eng_St_Inh(void)
{
    Nop_e5d34();
    if (!IGN) {
        EngInj_DisableOutputs();
        EngIgn_DisableOutputs();
        Start_Tmr_Max_ECU();
        ST = 4;
    } else if (INH == 0) {
        EngInj_DisableOutputs();
        EngIgn_DisableOutputs();
        Call_Init_CC5_Output();
        rearm();
        ST = 0;
    }
}

/* both voltages over x, or within [lo, hi] */
#define OVER(x) (U8(vb) > (x) || U8(v_igk) > (x))
#define WITHIN(lo, hi) (U8(vb) >= (lo) && U8(v_igk) >= (lo) && U8(vb) <= (hi) && U8(v_igk) <= (hi))

void Calc_Eng_Pwr_State(void)
{
    U8(vb) = (unsigned char)(U16(vb_avg) >> 2);
    U8(v_igk) = (unsigned char)(U16(v_igk_avg) >> 2);
    if (!(INH & 1))
        _putbit(OVER(c_vb_min_jump), lv_ecu_stat, 10);
    else
        _putbit(OVER(0x0E), lv_ecu_stat, 10);
    if (TST(lv_ecu_stat, 14)) {
        _putbit(0, lv_ecu_stat, 11);
        _putbit(0, lv_ecu_stat, 12);
        if (IGN) {
            _putbit(0, lv_ecu_stat, 9);
            Ign_Off_Save();
        }
        Clr_Diag_fd62_RetStatus();
    } else {
        if (!(INH & 1)) {
            _putbit(WITHIN(c_vb_min_obd1, c_vb_max_diag), lv_ecu_stat, 11);
            _putbit(WITHIN(c_vb_min_obd2, c_vb_max_diag), lv_ecu_stat, 12);
        } else {
            _Bool ok = U8(vb) >= 9 && U8(v_igk) >= 9;

            _putbit(ok, lv_ecu_stat, 11);
            _putbit(ok, lv_ecu_stat, 12);
        }
        if (!IGN) {
            _putbit(1, lv_ecu_stat, 9);
            Ign_On_Init();
        }
        Calc_Diag_Vb_Window();
    }
    switch (ST) {
    case 0: Eng_St_Ready(); break;
    case 1: Eng_St_Sync(); break;
    case 2: Eng_St_Run(); break;
    case 3: Eng_St_Ign_Off(); break;
    case 4: Eng_St_Off(); break;
    case 5: Eng_St_Inh(); break;
    default:
        stop();
        FuelPump_Out_6();
        ST = 5;
        break;
    }
    _putbit(0, sched_flags2, 15);
}

void Reset_CC28IC_e22(void)
{
    _bfld(CC28IC, 0xFF, 0);
    _bfld(CCM7, 0x0F, 0);
}

void Output_CC12_P2_12_Disable(void)
{
    CC12IC = 0;
    _bfld(CCM3, 0x0F, 0);
    _putbit(0, P2, 12);
}
