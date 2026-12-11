/*
 * The EGR and secondary air output stages' diagnosis, run from the task
 * and completed by the output interrupts (ssc_req's busy bits):
 * Diag_Output_EGR (while a measurement is pending or ssc_stg_echo isn't 96H,
 * the measurement restarts; otherwise, from the second pass on, the
 * feedback bytes ssc_stg_fb_0-2 as two bits per output, the short-circuit,
 * open-load and over-temperature conditions ORed into dtc_cond_s1-s3
 * for the outputs stg_diag_msk selects now and a measurement ago
 * (stg_diag_msk_z1; nothing clears its bits, so all of them); then the next measurement started:
 * ssc_stg_echo 69H, ssc_req bit 12 and XP2's request, a software interrupt),
 * Diag_Output_SecAir (the same for the relays: ssc_rly_fb against
 * ssc_out_word_prev into dtc_rly_cond1/2, ssc_rly_echo 59H/0A6H, ssc_req bit 14)
 * and their resets Reset_Output_Stage_Diag and Reset_Relay_Diag.
 *
 * The assembly left ssc_req bit 12 or 13 in USR0 on the restart path;
 * no caller reads it. All far; callers read nothing they leave
 * (tools/callers.py; Stop_All_Outputs calls Diag_Output_SecAir and
 * Reset_Relay_Diag, and its caller passes R13-R15 on to the bootloader:
 * those two don't touch them, the test checks it). Replaces
 * diag_output.a66, whose section was fixed at 0A3750H in the page-28H
 * block although only far calls by name reach it: it moves to region A.
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"
#include "asw/diag/diag.h"
#include "bits.h"

#define U8 ZS_U8
#define U16 ZS_U16

/* the next measurement: its interrupt requested (XP2, a software one) */
#define START() _bfld(XP2IC, 0x80, 0x80)

void Diag_Output_EGR(void)
{
    if (TST(ssc_req, 4) || TST(ssc_req, 12) || U8(ssc_stg_echo) != 0x96) {
        _putbit(0, sched_flags2, 5);
        _putbit(1, sched_flags2, 4);
        _putbit(0, ssc_req, 4);
    } else {
        unsigned fb = U16(stg_diag_msk);

        if (TST(sched_flags2, 5)) {
            unsigned a, b, c;

            a = ((((unsigned)U8(ssc_stg_fb_1) << 8) | 0x00FF) & 0x5555)
                | ((((unsigned)U8(ssc_stg_fb_2) << 1) | ((unsigned)U8(ssc_stg_fb_0) << 9)) & 0xAAAA);
            b = ((((unsigned)U8(ssc_stg_fb_1) << 7) | 0x007F) & 0x5555)
                | (((unsigned)U8(ssc_stg_fb_2) | ((unsigned)U8(ssc_stg_fb_0) << 8)) & 0xAAAA);
            c = ~(a & b);
            U16(dtc_cond_s1) |= c & a & (U16(stg_diag_msk) & U16(stg_diag_msk_z1));
            U16(dtc_cond_s2) |= ~(a | b) & (U16(stg_diag_msk) & U16(stg_diag_msk_z1));
            U16(dtc_cond_s3) |= c & b & (U16(stg_diag_msk) & U16(stg_diag_msk_z1));
        } else {
            _putbit(1, sched_flags2, 5);
        }
        U16(dtc_cond_s_any) = U16(dtc_cond_s1) | U16(dtc_cond_s2) | U16(dtc_cond_s3);
        U16(stg_diag_msk_z2) = U16(stg_diag_msk_z1);
        U16(stg_diag_msk_z1) = fb;
    }
    U16(stg_diag_msk) = 0xFFFF;
    U8(ssc_stg_echo) = 0x69;
    _putbit(1, ssc_req, 12);
    START();
}

void Reset_Output_Stage_Diag(void)
{
    _putbit(0, sched_flags2, 5);
    U16(dtc_cond_s2) = 0;
    U16(dtc_cond_s1) = 0;
    U16(dtc_cond_s3) = 0;
    U16(stg_diag_msk) = 0xFFFF;
    U16(stg_diag_msk_z1) = 0xFFFF;
    U16(stg_diag_msk_z2) = 0xFFFF;
    U8(ssc_stg_echo) = 0x96;
}

void Diag_Output_SecAir(void)
{
    if (TST(ssc_req, 6) || TST(ssc_req, 14) || TST(ssc_req, 5) || TST(ssc_req, 13)
        || U8(ssc_rly_echo) != 0xA6) {
        _putbit(0, sched_flags2, 12);
        _putbit(1, sched_flags2, 11);
        _putbit(0, ssc_req, 6);
        _putbit(0, ssc_req, 5);
    } else if (TST(sched_flags2, 12)) {
        unsigned r = (unsigned)U8(ssc_rly_fb) << 8;

        U16(dtc_rly_cond2) |= ~(U16(ssc_out_word_prev) | r) & 0xFF00;
        U16(dtc_rly_cond1) |= U16(ssc_out_word_prev) & r & 0xFF00;
        U16(dtc_rly_cond_any) = U16(dtc_rly_cond1) | U16(dtc_rly_cond2);
    } else {
        _putbit(1, sched_flags2, 12);
    }
    U8(ssc_rly_echo) = 0x59;
    _putbit(1, ssc_req, 14);
    START();
}

void Reset_Relay_Diag(void)
{
    _putbit(0, sched_flags2, 12);
    U16(dtc_rly_cond2) = 0;
    U16(dtc_rly_cond1) = 0;
    U16(ssc_out_word) = U16(state_out_diag);
    U16(ssc_out_word_prev) = U16(state_out_diag);
    U8(ssc_rly_echo) = 0xA6;
}
