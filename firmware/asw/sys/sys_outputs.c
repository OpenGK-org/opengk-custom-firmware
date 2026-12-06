/*
 * The injection outputs started and stopped with the engine:
 * EngInj_ArmOutputs (state_mtv's per-cylinder state bits, the injection
 * counters and pattern reset, CC25 (an extended interrupt control) and CC8
 * armed with CCM6/CCM2, then the four injector channels CC0-CC3 each with
 * its interrupt held at 0 while its compare (0FFFH) and mode (CCM0) are
 * set, then 5CH-5FH; smartra_comms_status bit 0) and EngInj_DisableOutputs
 * (each injector channel's interrupt and mode off, its pin P2.0-P2.3 a high
 * push-pull output, its pattern 0EH and duration 0; CC25 and CC8 off; the
 * fuel consumption sums cleared).
 *
 * Both far; callers read nothing they leave (tools/callers.py; FuelPump_
 * Out_Init's caller passes R13-R15 on to the bootloader: Disable leaves
 * them alone, the test checks it). Replaces sys_outputs.a66, whose section
 * was fixed at 0A3A7CH in the page-28H block although only far calls by
 * name reach it: it moves to region A.
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"

void EngInj_ArmOutputs(void) __asm__("ENGINJ_ARMOUTPUTS");
void EngInj_DisableOutputs(void) __asm__("ENGINJ_DISABLEOUTPUTS");

#define U8 ZS_U8
#define U16 ZS_U16

void EngInj_ArmOutputs(void)
{
    _putbit(1, state_mtv, 3);
    _putbit(0, state_mtv, 4);
    U16(inj_cc_12) = 0;
    U16(inj_cc_11) = 0x0080;
    U8(prev_state_iv) = 0x0F;
    U8(inj_arm_mask) = 0xFF;
    _putbit(1, state_mtv, 7);
    _putbit(0, state_mtv, 5);
    _putbit(0, state_mtv, 6);
    U8(inj_ic_cyl0) = 0;
    U16(inj_cc_7) = 0;
    _putbit(1, state_mtv, 10);
    _putbit(0, state_mtv, 8);
    _putbit(0, state_mtv, 9);
    U8(inj_ic_cyl1) = 0;
    U16(inj_cc_8) = 0;
    _putbit(1, state_mtv, 13);
    _putbit(0, state_mtv, 11);
    _putbit(0, state_mtv, 12);
    U8(inj_ic_cyl2) = 0;
    U16(inj_cc_9) = 0;
    _putbit(1, smartra_comms_status, 0);
    _putbit(0, state_mtv, 14);
    _putbit(0, state_mtv, 15);
    U8(inj_ic_cyl3) = 0;
    U16(inj_cc_10) = 0;
    CC25 = 0x0FFF;
    CC25IC = 0x005A;
    _bfld(CCM6, 0xF0, 0x50);
    CC8IC = 0;
    _bfld(CCM2, 0x0F, 0);
    CC8IC = 0x004A;
    CC0IC = 0;
    CC0 = 0x0FFF;
    _bfld(CCM0, 0x000F, 0);
    CC0IC = 0x005C;
    CC1IC = 0;
    CC1 = 0x0FFF;
    _bfld(CCM0, 0x00F0, 0);
    CC1IC = 0x005D;
    CC2IC = 0;
    CC2 = 0x0FFF;
    _bfld(CCM0, 0x0F00, 0);
    CC2IC = 0x005E;
    CC3IC = 0;
    CC3 = 0x0FFF;
    _bfld(CCM0, 0xF000, 0);
    CC3IC = 0x005F;
}

void EngInj_DisableOutputs(void)
{
    CC0IC = 0;
    _bfld(CCM0, 0x000F, 0);
    _putbit(0, ODP2, 0);
    _putbit(1, P2, 0);
    _putbit(1, DP2, 0);
    U8(inj_ic_cyl0) = 0x0E;
    U16(ti_dur_cyl0) = 0;
    CC1IC = 0;
    _bfld(CCM0, 0x00F0, 0);
    _putbit(0, ODP2, 1);
    _putbit(1, P2, 1);
    _putbit(1, DP2, 1);
    U8(inj_ic_cyl1) = 0x0E;
    U16(ti_dur_cyl1) = 0;
    CC2IC = 0;
    _bfld(CCM0, 0x0F00, 0);
    _putbit(0, ODP2, 2);
    _putbit(1, P2, 2);
    _putbit(1, DP2, 2);
    U8(inj_ic_cyl2) = 0x0E;
    U16(ti_dur_cyl2) = 0;
    CC3IC = 0;
    _bfld(CCM0, 0xF000, 0);
    _putbit(0, ODP2, 3);
    _putbit(1, P2, 3);
    _putbit(1, DP2, 3);
    U8(inj_ic_cyl3) = 0x0E;
    U16(ti_dur_cyl3) = 0;
    CC25IC = 0;
    _bfld(CCM6, 0xF0, 0);
    CC8IC = 0;
    U16(fco_cyl3) = 0;
    U16(fco_cyl4) = 0;
    U16(fco_cyl1) = 0;
    U16(fco_cyl2) = 0;
    U16(fco_sum) = 0;
    U16(fco_cyl0) = 0;
    U16(fco_acc_lo) = 0;
    U16(fco_acc_hi) = 0;
}
