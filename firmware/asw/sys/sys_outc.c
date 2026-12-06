/*
 * CAPCOM output helpers: CC13's interrupt and mode reset
 * (Reset_CC13IC_27e), CC5's compare output set up with its table of
 * angles at 0F60CH/0F610H (Init_CC5_Output), the output stages' feedback
 * flags in sched_flags2 (Diag_Output_Stage), and a word stored with its
 * check value (Nop_a535e: the word and the word - 6393H) and compared
 * with it (Compare_Buffers_Eq: USR0 set when they differ, which tq_t1
 * reads).
 *
 * The interrupt control and mode bytes are written with BFLDL as before
 * (_bfld adds a BFLDH with an empty mask). All far. Split from
 * sys_output.a66 before the functions that write ESFRs (EXTR) could be C
 * (compiler issue 45); those are in sys_output.c.
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"

void Reset_CC13IC_27e(void) __asm__("RESET_CC13IC_27E");
void Init_CC5_Output(void) __asm__("INIT_CC5_OUTPUT");
void Diag_Output_Stage(void) __asm__("DIAG_OUTPUT_STAGE");
void Nop_a535e(unsigned *val, unsigned *chk, unsigned v) __asm__("NOP_A535E");
_Bool Compare_Buffers_Eq(const unsigned *val, const unsigned *chk) __asm__("COMPARE_BUFFERS_EQ");

#define TST(w, n) (((w) & (1U << (n))) != 0)

void Reset_CC13IC_27e(void)
{
    _bfld(CC13IC, 0xFF, 0x00);
    _bfld(CCM3, 0xF0, 0x00);
    ZS_U8(g_f5f1) = 0;
    ZS_U8(capcom_10) = 0;
}

void Init_CC5_Output(void)
{
    unsigned i;

    CC5 = 0x0FFF;
    _bfld(CC5IC, 0xFF, 0x59);
    _bfld(CCM1, 0xF0, 0x50);
    for (i = 0; i < 4; i++) {
        ((unsigned char *)0xF60CU)[i] = (unsigned char)(30U * i + 0x16);
        ((unsigned char *)0xF610U)[i] = (unsigned char)(30U * i + 0x1D);
    }
}

void Diag_Output_Stage(void)
{
    if (TST(capcom_12, 7) || TST(sched_flags2, 8)) {
        _putbit(0, sched_flags2, 9);
        _putbit(1, sched_flags2, 7);
        _putbit(0, capcom_12, 7);
    } else if (!TST(sched_flags2, 9)) {
        _putbit(1, sched_flags2, 9);
        if (!TST(sched_flags2, 10)) {
            _putbit(1, sched_flags2, 10);
            _putbit(0, sched_flags2, 7);
        }
    }
}

void Nop_a535e(unsigned *val, unsigned *chk, unsigned v)
{
    *val = v;
    *chk = v - 0x6393U;
}

_Bool Compare_Buffers_Eq(const unsigned *val, const unsigned *chk)
{
    return *val != (unsigned)(*chk + 0x6393U);
}
