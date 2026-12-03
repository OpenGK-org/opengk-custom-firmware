/*
 * Immobilizer (SMARTRA): the event log entry 3Bh with the one-shot
 * scheduler request, while the send request is at most 0Bh.
 *
 * Split from imob_smartra_3.a66, which keeps the protocol arms ending in
 * imob_smartra's tail L_BD656 and SMARTRA_Cipher_Step (it reads RH2, RH3
 * and RH6 its caller leaves). Callers read nothing afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"

void Log_Event_f93c_Imob(void) __asm__("LOG_EVENT_F93C_IMOB");

void Log_Event_f93c_Imob(void)
{
    if (ZS_U8(smartra_send_req) > 0x0B)
        return;
    ZS_U16(t_oneshot_sched) = 1;
    ((unsigned char *)0xF64EU)[ZS_U8(tq_mid_wr)] = 0x3B;
    ZS_U8(tq_mid_wr) = (ZS_U8(tq_mid_wr) + 1) & 0x1F;
    if (ZS_U8(tq_mid_wr) == ZS_U8(tq_mid_rd)) {
        _putbit(1, sched_flags, 2);
        ZS_U8(tq_mid_rd) = (ZS_U8(tq_mid_rd) + 1) & 0x1F;
    }
}
