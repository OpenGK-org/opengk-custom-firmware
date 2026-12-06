/*
 * The EGR and secondary air output stages' diagnosis, run from the task
 * and completed by the output interrupts (capcom_12's busy bits):
 * Diag_Output_EGR (while a measurement is pending or diag_f583 isn't 96H,
 * the measurement restarts; otherwise, from the second pass on, the
 * feedback bytes diag_f584-f586 as two bits per output, the short-circuit,
 * open-load and over-temperature conditions ORed into dtc_cond_s1-s3
 * where diag_fda8 and diag_fba8 agree; then the next measurement started:
 * diag_f583 69H, capcom_12 bit 12 and XP2's request, a software interrupt),
 * Diag_Output_SecAir (the same for the relays: diag_f581 against
 * diag_fbc0 into dtc_rly_cond1/2, diag_f580 59H/0A6H, capcom_12 bit 14)
 * and their resets Reset_Dfd62_830 and Reset_Dfd62_8ca.
 *
 * The assembly left capcom_12 bit 12 or 13 in USR0 on the restart path;
 * no caller reads it. All far; callers read nothing they leave
 * (tools/callers.py; FuelPump_Out_Init calls Diag_Output_SecAir and
 * Reset_Dfd62_8ca, and its caller passes R13-R15 on to the bootloader:
 * those two don't touch them, the test checks it). Replaces
 * diag_output.a66, whose section was fixed at 0A3750H in the page-28H
 * block although only far calls by name reach it: it moves to region A.
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"

void Diag_Output_EGR(void) __asm__("DIAG_OUTPUT_EGR");
void Reset_Dfd62_830(void) __asm__("RESET_DFD62_830");
void Diag_Output_SecAir(void) __asm__("DIAG_OUTPUT_SECAIR");
void Reset_Dfd62_8ca(void) __asm__("RESET_DFD62_8CA");

#define U8 ZS_U8
#define U16 ZS_U16
#define TST(w, n) (((w) & (1U << (n))) != 0)

/* the next measurement: its interrupt requested (XP2, a software one) */
#define START() _bfld(XP2IC, 0x80, 0x80)

void Diag_Output_EGR(void)
{
    if (TST(capcom_12, 4) || TST(capcom_12, 12) || U8(diag_f583) != 0x96) {
        _putbit(0, sched_flags2, 5);
        _putbit(1, sched_flags2, 4);
        _putbit(0, capcom_12, 4);
    } else {
        unsigned fb = U16(diag_fda8);

        if (TST(sched_flags2, 5)) {
            unsigned a, b, c;

            a = ((((unsigned)U8(diag_f585) << 8) | 0x00FF) & 0x5555)
                | ((((unsigned)U8(diag_f586) << 1) | ((unsigned)U8(diag_f584) << 9)) & 0xAAAA);
            b = ((((unsigned)U8(diag_f585) << 7) | 0x007F) & 0x5555)
                | (((unsigned)U8(diag_f586) | ((unsigned)U8(diag_f584) << 8)) & 0xAAAA);
            c = ~(a & b);
            U16(dtc_cond_s1) |= c & a & (U16(diag_fda8) & U16(diag_fba8));
            U16(dtc_cond_s2) |= ~(a | b) & (U16(diag_fda8) & U16(diag_fba8));
            U16(dtc_cond_s3) |= c & b & (U16(diag_fda8) & U16(diag_fba8));
        } else {
            _putbit(1, sched_flags2, 5);
        }
        U16(lv_ivvt_fba6) = U16(dtc_cond_s1) | U16(dtc_cond_s2) | U16(dtc_cond_s3);
        U16(diag_fbaa) = U16(diag_fba8);
        U16(diag_fba8) = fb;
    }
    U16(diag_fda8) = 0xFFFF;
    U8(diag_f583) = 0x69;
    _putbit(1, capcom_12, 12);
    START();
}

void Reset_Dfd62_830(void)
{
    _putbit(0, sched_flags2, 5);
    U16(dtc_cond_s2) = 0;
    U16(dtc_cond_s1) = 0;
    U16(dtc_cond_s3) = 0;
    U16(diag_fda8) = 0xFFFF;
    U16(diag_fba8) = 0xFFFF;
    U16(diag_fbaa) = 0xFFFF;
    U8(diag_f583) = 0x96;
}

void Diag_Output_SecAir(void)
{
    if (TST(capcom_12, 6) || TST(capcom_12, 14) || TST(capcom_12, 5) || TST(capcom_12, 13)
        || U8(diag_f580) != 0xA6) {
        _putbit(0, sched_flags2, 12);
        _putbit(1, sched_flags2, 11);
        _putbit(0, capcom_12, 6);
        _putbit(0, capcom_12, 5);
    } else if (TST(sched_flags2, 12)) {
        unsigned r = (unsigned)U8(diag_f581) << 8;

        U16(dtc_rly_cond2) |= ~(U16(diag_fbc0) | r) & 0xFF00;
        U16(dtc_rly_cond1) |= U16(diag_fbc0) & r & 0xFF00;
        U16(diag_fbbc) = U16(dtc_rly_cond1) | U16(dtc_rly_cond2);
    } else {
        _putbit(1, sched_flags2, 12);
    }
    U8(diag_f580) = 0x59;
    _putbit(1, capcom_12, 14);
    START();
}

void Reset_Dfd62_8ca(void)
{
    _putbit(0, sched_flags2, 12);
    U16(dtc_rly_cond2) = 0;
    U16(dtc_rly_cond1) = 0;
    U16(g_fbbe) = U16(state_out_diag);
    U16(diag_fbc0) = U16(state_out_diag);
    U8(diag_f580) = 0xA6;
}
