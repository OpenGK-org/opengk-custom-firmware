/*
 * The crank and cam timing capture started and stopped with the engine:
 * EngCrank_ArmTimingCapture (the start flags and counters cleared, the
 * cam error and tooth state reset, the segment timing's defaults from
 * lv_crank_906e2 and c_crk_vld_tooth - 1, the trap 60H, PEC channel 7
 * copying CC24's captures (0FE9EH) to 0FAB4H, then unless the crank error
 * requested a re-learn, CC24 armed (CCM3, CCM6, its interrupt 72H), the
 * angle clock T5/T6, their interrupts, T0 and T7 started) and
 * EngCrank_StopTimingCapture (the same interrupts and timers stopped, the
 * period words invalidated).
 *
 * The assembly's `ATOMIC #01H / BFLDL 0F194H` and `0F196H` had no EXTR, so
 * they write the normal SFRs at the same short addresses: CC14IC and
 * CC15IC (the crank handlers' interrupts), as here; the ATOMIC on one
 * uninterruptible instruction is dropped.
 *
 * Both far; callers read nothing they leave (tools/callers.py; FuelPump_
 * Out_Init's caller passes R13-R15 on to the bootloader: Stop leaves them
 * alone, the test checks it). Replaces sys_capture.a66, whose section was
 * fixed at 0A3660H in the page-28H block although only far calls by name
 * reach it: it moves to region A.
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"
#include "cal.h"

void EngCrank_ArmTimingCapture(void) __asm__("ENGCRANK_ARMTIMINGCAPTURE");
void EngCrank_StopTimingCapture(void) __asm__("ENGCRANK_STOPTIMINGCAPTURE");

#define U8 ZS_U8
#define U16 ZS_U16
#define LV_CRANK_906E2 (*(const unsigned *)lv_crank_906e2__near)    /* 0906E2H (DPP0) */

void EngCrank_ArmTimingCapture(void)
{
    U8(stop_eng) = 0;
    U8(first_vld_tooth) = 0;
    U8(run_eng) = 0;
    U8(syn_eng) = 0;
    U8(crk_tooth_det) = 0;
    _putbit(0, ccp_engine_flags, 5);
    U8(crank_tim_6) = 0;
    U8(crank_tim_12) = 0;
    U16(cam_1_edge_ctr) = 0;
    _putbit(0, lv_err_com_resp_imob, 15);
    _putbit(0, lv_err_com_resp_imob, 13);
    _putbit(0, ccp_engine_flags, 1);
    _putbit(0, ccp_engine_flags, 4);
    _putbit(1, ccp_engine_flags, 3);
    U8(cam_err_lih) = 0;
    U16(crank_tim_28) = 3;
    U16(crank_tim_21) = LV_CRANK_906E2;
    U8(crank_tim_8) = c_crk_vld_tooth - 1;
    U8(crank_tim_7) = 0;
    _int166(0x60);
    ZS_SFR16(SRCP7_FCFC) = 0xFE9E;
    ZS_SFR16(DSTP7_FCFE) = 0xFAB4;
    PECC7 = 0x0212;
    if (U8(crk_err_lih_req) == 0) {
        _bfld(CCM3, 0xF000, 0xA000);
        CC24 = 0x1001;
        _bfld(CCM6, 0x0F, 0x05);
        _bfld(CC24IC, 0xFF, 0x72);
    }
    T5CON = 0xA003;
    T5 = 0;
    _bfld(T5IC, 0xFF, 0x76);
    T6CON = 0x0085;
    _bfld(T6IC, 0xFF, 0x71);
    _bfld(CCM3, 0x0F00, 0x0B00);
    _bfld(CC14IC, 0xFF, 0x6C);
    _bfld(T01CON, 0x4F, 0x0A);
    T0 = 0x1000;
    _bfld(T78CON, 0x4F, 0x0A);
    T7 = 0x1000;
    _putbit(1, T78CON, 6);
}

void EngCrank_StopTimingCapture(void)
{
    _bfld(CC24IC, 0xFF, 0);
    _bfld(T6IC, 0xFF, 0);
    _bfld(CC14IC, 0xFF, 0);
    _bfld(CC15IC, 0xFF, 0);
    _bfld(T5IC, 0xFF, 0);
    _bfld(CRIC, 0xFF, 0);
    _putbit(0, T6CON, 6);
    _putbit(0, T5CON, 6);
    _putbit(0, T01CON, 6);
    _putbit(0, T78CON, 6);
    U8(first_vld_tooth) = 0;
    U8(stop_eng) = 0xFF;
    _putbit(0, ccp_engine_flags, 6);
    U16(crank_tim_16) = 0xFFFF;
    U16(crank_tim_17) = 0xFFFF;
    _putbit(0, lv_err_com_resp_imob, 14);
    U16(crank_tim_27) = 0xFFFF;
    U16(seg_t_mes_bas) = 0xFFFF;
}
