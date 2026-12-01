/*
 * The event log: a ring of 32 event codes at F66EH, written at tq_lo_wr,
 * read at tq_lo_rd. When the writer catches up with the reader, the oldest
 * event is dropped and sched_flags bit 3 says so. Needs zone_syms.h.
 *
 * The Log_Event_* functions using it are called from a far-pointer table in
 * page 28H (sys/data_0xa0500.a66), by a dispatcher not identified yet: their
 * C uses R4 and R5 only, as the assembly did (checked in the build output).
 */
#ifndef EVLOG_H
#define EVLOG_H

#define EVLOG_RING ((unsigned char *)0xF66EU)
#define evlog_wr ZS_U8(tq_lo_wr)
#define evlog_rd ZS_U8(tq_lo_rd)

static inline __attribute__((always_inline)) void evlog(unsigned char code)
{
    EVLOG_RING[evlog_wr] = code;
    evlog_wr = (evlog_wr + 1) & 0x1F;
    if (evlog_wr == evlog_rd) {
        sched_flags |= 1U << 3;
        evlog_rd = (evlog_rd + 1) & 0x1F;
    }
}

#endif
