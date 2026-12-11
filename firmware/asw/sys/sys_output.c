/*
 * The CAPCOM outputs: their set-up and resets, the output stages'
 * feedback and a word with its check value. Replaces sys_output.a66.
 *
 * Reset_CC13IC_27e (CC13's interrupt and mode off), Init_CC5_Output (CC5's
 * compare output set up with its table of angles at 0F60CH/0F610H),
 * Diag_Output_Stage (the output stages' feedback flags in sched_flags2),
 * Store_With_Check (a word stored with its check value: the word - 6393H) and
 * Compare_Buffers_Eq (USR0 set when they differ, which tq_t1 reads).
 *
 * Reset_ODP7_230 (P7.6 push-pull input, the edges per capture, vs1_div, from
 * R12, CC30's interrupt 53H, CCM7's channel 30 mode 0AH), Reset_CC30IC_24e
 * (CC30's interrupt and mode off), Reset_ODP2_262 (P2.13 the same, CC13's
 * interrupt 52H, CCM3's channel 13 mode 0AH), Set_Output_CC29 (CC29 off,
 * then P7.5 low, CC29 at T8's count and mode 0DH, its interrupt 0D0H,
 * as one ATOMIC sequence), Reset_CC29IC_2b4 (CC29 off, P7.5 a high
 * push-pull output), Output_CC5_P2_5_Enable (CC5 off, P2.5 a low
 * push-pull output) and Init_Knock_IC_Frame (the output diagnosis' state,
 * ssc_req bit 15 and XP2's request set, a software interrupt).
 *
 * The interrupt control and mode bytes are written with BFLDL. All far;
 * their callers read nothing they leave (tools/callers.py; the fuel
 * pump's initialisation ends in the bootloader, assumed to read R12-R15,
 * which these don't change).
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"
#include "asw/sys/sys.h"
#include "bits.h"

void Store_With_Check(unsigned *val, unsigned *chk, unsigned v) __asm__("STORE_WITH_CHECK");
_Bool Compare_Buffers_Eq(const unsigned *val, const unsigned *chk) __asm__("COMPARE_BUFFERS_EQ");
void Init_Knock_IC_Frame(void) __asm__("INIT_KNOCK_IC_FRAME");

#define U8 ZS_U8

void Reset_CC13IC_27e(void)
{
    _bfld(CC13IC, 0xFF, 0x00);
    _bfld(CCM3, 0xF0, 0x00);
    ZS_U8(vs2_rd) = 0;
    ZS_U8(vs2_wr) = 0;
}

void Init_CC5_Output(void)
{
    unsigned i;

    CC5 = 0x0FFF;
    _bfld(CC5IC, 0xFF, 0x59);
    _bfld(CCM1, 0xF0, 0x50);
    for (i = 0; i < 4; i++) {
        ((unsigned char *)iga_knk_win_lo_z0__addr)[i] = (unsigned char)(30U * i + 0x16);
        ((unsigned char *)iga_knk_win_hi_z0__addr)[i] = (unsigned char)(30U * i + 0x1D);
    }
}

void Diag_Output_Stage(void)
{
    if (TST(ssc_req, 7) || TST(sched_flags2, 8)) {
        _putbit(0, sched_flags2, 9);
        _putbit(1, sched_flags2, 7);
        _putbit(0, ssc_req, 7);
    } else if (!TST(sched_flags2, 9)) {
        _putbit(1, sched_flags2, 9);
        if (!TST(sched_flags2, 10)) {
            _putbit(1, sched_flags2, 10);
            _putbit(0, sched_flags2, 7);
        }
    }
}

void Store_With_Check(unsigned *val, unsigned *chk, unsigned v)
{
    *val = v;
    *chk = v - 0x6393U;
}

_Bool Compare_Buffers_Eq(const unsigned *val, const unsigned *chk)
{
    return *val != (unsigned)(*chk + 0x6393U);
}

void Reset_ODP7_230(unsigned char r)
{
    _putbit(0, ODP7, 6);
    _putbit(0, DP7, 6);
    U8(vs1_div) = r;
    U8(vs1_div_ctr) = 1;
    _bfld(CC30IC, 0xFF, 0x53);
    _bfld(CCM7, 0x0F00, 0x0A00);
}

void Reset_CC30IC_24e(void)
{
    _bfld(CC30IC, 0xFF, 0);
    _bfld(CCM7, 0x0F00, 0);
    U8(vs1_rd) = 0;
    U8(vs1_wr) = 0;
}

void Reset_ODP2_262(unsigned char r)
{
    _putbit(0, ODP2, 13);
    _putbit(0, DP2, 13);
    U8(vs2_div) = r;
    U8(vs2_div_ctr) = 1;
    _bfld(CC13IC, 0xFF, 0x52);
    _bfld(CCM3, 0xF0, 0xA0);
}

void Set_Output_CC29(unsigned char r)
{
    _bfld(CC29IC, 0xFF, 0);
    _bfld(CCM7, 0xF0, 0);
    U8(ctr_fco_pulse) = r;
    /* P7.5 low and the compare armed at T8's count, uninterrupted */
    __asm__ volatile("ATOMIC #04H\n"
                     "\tBCLR P7.5\n"
                     "\tMOV CC29, T8\n"
                     "\tBFLDL CCM7, #0F0H, #0D0H\n"
                     "\tEXTR #01H\n"
                     "\tBFLDL CC29IC, #0FFH, #0D0H" ::: "memory");
}

void Reset_CC29IC_2b4(void)
{
    _bfld(CC29IC, 0xFF, 0);
    _bfld(CCM7, 0xF0, 0);
    _putbit(1, P7, 5);
    _putbit(0, ODP7, 5);
    _putbit(1, DP7, 5);
    U8(ctr_fco_pulse) = 0;
}

void Output_CC5_P2_5_Enable(void)
{
    _bfld(CC5IC, 0xFF, 0);
    _bfld(CCM1, 0xF0, 0);
    _putbit(0, ODP2, 5);
    _putbit(0, P2, 5);
    _putbit(1, DP2, 5);
}

void Init_Knock_IC_Frame(void)
{
    _putbit(0, sched_flags2, 9);
    _putbit(0, sched_flags2, 10);
    U8(knks_tx_0) = 0x50;
    U8(knks_tx_1) = 0;
    U8(knks_tx_2) = 0;
    U8(knks_tx_3) = 0;
    U8(knks_tx_4) = 0;
    _putbit(1, ssc_req, 15);
    _bfld(XP2IC, 0x80, 0x80);
}
