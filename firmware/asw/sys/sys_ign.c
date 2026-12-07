/*
 * The ignition outputs started and stopped with the engine, and one coil
 * fired by hand: EngIgn_ArmOutputs (smartra_comms_status' coil state bits
 * cleared, T2 and T4 with their interrupts (2BH, 62H) held off while their
 * control is cleared, the dwell and compare state reset, CC6 and CC7 (the
 * two coils) with compare 0FFFH and interrupts 66H/67H, CC27 (an extended
 * interrupt control) 61H and CC9 60H, each with its mode in CCM1/CCM6/CCM2
 * cleared while its interrupt is off), EngIgn_DisableOutputs (CC27, CC9,
 * CC6 and CC7 off, P2.6/P2.7 low push-pull outputs, the coils' compare
 * state 12H, T2 and T4 off), Ctl_Ign_Output_CC6 (coil R12 0 or 1: its pin
 * set and its compare at T1 + R13, mode 0DH; switched off again at once if
 * R13 is below 8000H and T1 has already reached the compare) and
 * Set_Ign_Output_CC6 (coil R12 0 or 1 off, its pin a low output).
 *
 * All far; callers read nothing they leave (tools/callers.py lists RH1
 * after the two coil functions, which they don't touch; FuelPump_Out_Init's
 * caller passes R13-R15 on to the bootloader: EngIgn_DisableOutputs leaves
 * them alone, the test checks it). Replaces sys_ign.a66, whose section was
 * fixed at 0A38EEH in the page-28H block although only far calls by name
 * reach it: it moves to region A.
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"

void EngIgn_ArmOutputs(void) __asm__("ENGIGN_ARMOUTPUTS");
void EngIgn_DisableOutputs(void) __asm__("ENGIGN_DISABLEOUTPUTS");
void Ctl_Ign_Output_CC6(unsigned r12, unsigned t) __asm__("CTL_IGN_OUTPUT_CC6");
void Set_Ign_Output_CC6(unsigned r12) __asm__("SET_IGN_OUTPUT_CC6");

#define U8 ZS_U8

/* coil 0: CC6 on P2.6 (CCM1 bits 8-11); coil 1: CC7 on P2.7 (bits 12-15) */
#define COIL_OFF_6()                                    \
    do {                                                \
        _bfld(CC6IC, 0xFF, 0);                          \
        _bfld(CCM1, 0x0F00, 0);                         \
        _putbit(0, ODP2, 6);                            \
        _putbit(0, P2, 6);                              \
        _putbit(1, DP2, 6);                             \
    } while (0)
#define COIL_OFF_7()                                    \
    do {                                                \
        _bfld(CC7IC, 0xFF, 0);                          \
        _bfld(CCM1, 0xF000, 0);                         \
        _putbit(0, ODP2, 7);                            \
        _putbit(0, P2, 7);                              \
        _putbit(1, DP2, 7);                             \
    } while (0)

void EngIgn_ArmOutputs(void)
{
    _putbit(0, smartra_comms_status, 8);
    _putbit(0, smartra_comms_status, 9);
    _putbit(0, smartra_comms_status, 7);
    _bfld(T2IC, 0xFF, 0);
    _bfld(T2CON, 0xFF, 0);
    _bfld(T2IC, 0xFF, 0x2B);
    U8(ign_cc_8) = 0;
    U8(td_igc_cut) = 0;
    _bfld(T4IC, 0xFF, 0);
    _bfld(T4CON, 0xFF, 0);
    _bfld(T4IC, 0xFF, 0x62);
    U8(ign_dwell_a) = 0;
    U8(ign_dwell_b) = 0;
    U8(dbl_igc) = 1;
    U8(ign_cmp_a) = 0;
    _putbit(0, smartra_comms_status, 1);
    _putbit(0, smartra_comms_status, 3);
    _putbit(0, smartra_comms_status, 2);
    _bfld(CC6IC, 0xFF, 0);
    _bfld(CCM1, 0x0F00, 0);
    CC6 = 0x0FFF;
    _bfld(CC6IC, 0xFF, 0x66);
    U8(ign_cmp_b) = 0;
    _putbit(0, smartra_comms_status, 4);
    _putbit(0, smartra_comms_status, 6);
    _putbit(0, smartra_comms_status, 5);
    _bfld(CC7IC, 0xFF, 0);
    _bfld(CCM1, 0xF000, 0);
    CC7 = 0x0FFF;
    _bfld(CC7IC, 0xFF, 0x67);
    _bfld(CC27IC, 0xFF, 0);
    _bfld(CCM6, 0xF000, 0);
    _bfld(CC27IC, 0xFF, 0x61);
    _bfld(CC9IC, 0xFF, 0);
    _bfld(CCM2, 0xF0, 0);
    _bfld(CC9IC, 0xFF, 0x60);
}

void EngIgn_DisableOutputs(void)
{
    _bfld(CC27IC, 0xFF, 0);
    _bfld(CCM6, 0xF000, 0);
    _bfld(CC9IC, 0xFF, 0);
    COIL_OFF_6();
    U8(ign_cmp_a) = 0x12;
    COIL_OFF_7();
    U8(ign_cmp_b) = 0x12;
    _bfld(T2IC, 0xFF, 0);
    _bfld(T2CON, 0xFF, 0);
    _bfld(T4IC, 0xFF, 0);
    _bfld(T4CON, 0xFF, 0);
}

void Ctl_Ign_Output_CC6(unsigned r12, unsigned t)
{
    unsigned char coil = (unsigned char)r12;                /* RL12, as the assembly compared it */

    if (coil == 0) {
        COIL_OFF_6();
        _bfld(CC6IC, 0xFF, 0x66);
        _putbit(1, P2, 6);
        CC6 = T1 + t;
        _bfld(CCM1, 0x0F00, 0x0D00);
        if (t < 0x8000 && (unsigned)(T1 - CC6) <= 0x7FFF) {
            _bfld(CCM1, 0x0F00, 0);
            _putbit(0, P2, 6);
        }
    } else if (coil == 1) {
        COIL_OFF_7();
        _bfld(CC7IC, 0xFF, 0x67);
        _putbit(1, P2, 7);
        CC7 = T1 + t;
        _bfld(CCM1, 0xF000, 0xD000);
        if (t < 0x8000 && (unsigned)(T1 - CC7) <= 0x7FFF) {
            _bfld(CCM1, 0xF000, 0);
            _putbit(0, P2, 7);
        }
    }
}

void Set_Ign_Output_CC6(unsigned r12)
{
    unsigned char coil = (unsigned char)r12;

    if (coil == 0)
        COIL_OFF_6();
    else if (coil == 1)
        COIL_OFF_7();
}
