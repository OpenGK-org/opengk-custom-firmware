/*
 * Immobilizer (SMARTRA): the event log entry 3Bh with the one-shot
 * scheduler request, while the send request is at most 0Bh.
 *
 * Split from imob_smartra_3.a66 (its protocol arms are imob_fmy.c since
 * 2026-12-04). Callers read nothing afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "evlog.h"

void Log_Event_f93c_Imob(void) __asm__("LOG_EVENT_F93C_IMOB");

void Log_Event_f93c_Imob(void)
{
    if (ZS_U8(smartra_send_req) > 0x0B)
        return;
    ZS_U16(t_oneshot_sched) = 1;
    evlog_mid(0x3B);
}
