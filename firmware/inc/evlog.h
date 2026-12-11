/*
 * The event rings: three rings of 32 event codes the scheduler works off,
 * high (F62EH, written at tq_hi_wr, read at tq_hi_rd), middle (F64EH,
 * tq_mid_wr/rd) and low (F66EH, tq_lo_wr/rd). When the writer catches up
 * with the reader, the oldest event is dropped and sched_flags bit 1, 2
 * or 3 says so. Needs zone_syms.h.
 *
 * The background loop in tq/tq_t1.a66 (Sched_Main_Loop) takes one
 * event at a time, high ring first, and calls the task at 0A2218H + 4 *
 * code (sys/data_0xa0500.a66). The same loop counts down the 45 software
 * timers (tmr_* at 0F93CH-0F994H, zone_syms.inc) and calls the function
 * at 0A2164H + 2 * (timer - 0F93CH) when one reaches 0. Many of those,
 * the Log_Event_* functions among them, re-arm their timer and queue a
 * task here.
 *
 * The loop keeps only R6 (a timer's index) across those calls. The full
 * flag is set with |= here, which keeps the timer functions on R4 and R5
 * as the assembly was; _putbit would be one instruction shorter and take
 * R1 for the code byte, which the loop does not use either.
 */
#ifndef EVLOG_H
#define EVLOG_H

#include <c166.h>

#define EVLOG_PUSH(ring, wr, rd, bit, code)                     \
    do {                                                        \
        ((unsigned char *)(ring))[wr] = (code);                 \
        (wr) = ((wr) + 1) & 0x1F;                               \
        if ((wr) == (rd)) {                                     \
            sched_flags |= 1U << (bit);                         \
            (rd) = ((rd) + 1) & 0x1F;                           \
        }                                                       \
    } while (0)

static inline __attribute__((always_inline)) void evlog_hi(unsigned char code)
{
    EVLOG_PUSH(0xF62EU, ZS_U8(tq_hi_wr), ZS_U8(tq_hi_rd), 1, code);
}

static inline __attribute__((always_inline)) void evlog_mid(unsigned char code)
{
    EVLOG_PUSH(0xF64EU, ZS_U8(tq_mid_wr), ZS_U8(tq_mid_rd), 2, code);
}

/* the low ring */
static inline __attribute__((always_inline)) void evlog(unsigned char code)
{
    EVLOG_PUSH(0xF66EU, ZS_U8(tq_lo_wr), ZS_U8(tq_lo_rd), 3, code);
}

#endif
