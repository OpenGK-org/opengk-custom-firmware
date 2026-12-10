/*
 * The event rings: three rings of 32 event codes the scheduler works off,
 * high (F62EH, written at tq_hi_wr, read at tq_hi_rd), middle (F64EH,
 * tq_mid_wr/rd) and low (F66EH, tq_lo_wr/rd). When the writer catches up
 * with the reader, the oldest event is dropped and sched_flags bit 1, 2
 * or 3 says so. Needs zone_syms.h.
 *
 * The Log_Event_* functions using them are called from a far-pointer table
 * in page 28H (sys/data_0xa0500.a66), by a dispatcher not identified yet:
 * their C uses R4 and R5 only, as the assembly did (checked in the build
 * output). That is why the full flag is set with |= here, not _putbit:
 * with _putbit the compiler takes R1 for the code byte (one instruction
 * shorter).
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
