/*
 * The misfire and catalyst DTCs' OBD status: each has, besides its record
 * (0D0DAH + 14 id), an 8-byte entry by its group k (Get_DTC_StatusBits):
 * groups 0-3 in three lists (0D69AH, 0D6BAH, 0D6DAH), groups 4-5 in one
 * (0D6FAH); +4 the flags (bit 4 done this cycle, 5 tested, 2/3 confirmed,
 * 6 pending), +5 the 2-bit fault counter. A fault processes the entry once
 * per cycle (DTC_Process_StatusByte), counts it and, at 3, confirms it and
 * reports it to the readiness. Replaces work_proc.a66. Callers read no
 * registers afterwards beyond R6-R9, and USR0 after
 * Calc_Mis_Rate_FromFault (tools/callers.py, mis_counters).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"

void DTC_Status_Proc_1(unsigned id) __asm__("DTC_STATUS_PROC_1");
void DTC_Status_Proc_2(unsigned id) __asm__("DTC_STATUS_PROC_2");
void DTC_Status_Proc_3(unsigned id) __asm__("DTC_STATUS_PROC_3");
void Eval_DTC_Status(unsigned id) __asm__("EVAL_DTC_STATUS");
_Bool Calc_Mis_Rate_FromFault(unsigned id) __asm__("CALC_MIS_RATE_FROMFAULT");

unsigned char Get_DTC_StatusBits(unsigned id) __asm__("GET_DTC_STATUSBITS");
void DTC_Process_StatusByte(unsigned char *e, unsigned arg) __asm__("DTC_PROCESS_STATUSBYTE");
void OBD_Readiness_Grp2(unsigned id) __asm__("OBD_READINESS_GRP2");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define REC(id) ((unsigned char *)0xD0DAU + 14U * (id))
#define LIST_A 0xD69AU
#define LIST_B 0xD6BAU
#define LIST_C 0xD6DAU
#define LIST_D 0xD6FAU
#define ENTRY(list, k) ((unsigned char *)(list) + 8U * (k))
#define FLAGS 4
#define CTR 5

/* the counter's step as the assembly does it: (c | c + 1) & 3 */
static void count(unsigned char *e)
{
    unsigned char c = e[CTR];

    e[CTR] = c + 1;
    e[CTR] = (c | e[CTR]) & 3;
}

/* the entry's processing; min: the record's counter only raised */
static void process(unsigned char id, unsigned char *e, unsigned arg, int twice, int min)
{
    unsigned char *r = REC(id);

    e[FLAGS] |= 0x30;
    dtc_status_work = r[0];
    dtc_status_work |= 0x30;
    DTC_Process_StatusByte(e, arg);
    if (e[CTR] < 3) {
        if (twice)
            count(e);
        count(e);
        if (!min || r[2] < e[CTR])
            r[2] = e[CTR] & 3;
        if (e[CTR] >= 3) {
            e[FLAGS] |= 0x0C;
            dtc_status_work |= 0x0C;
            OBD_Readiness_Grp2(id);
        }
    }
    r[0] = dtc_status_work;
}

/* an entry's flags pending and not done */
static int pending(unsigned char f)
{
    return (f & 0x40) && !(f & 0x10);
}

void DTC_Status_Proc_1(unsigned id)
{
    unsigned char k, b, c;
    unsigned char *e;

    if (!TST(obd_sf, 13))
        return;
    k = Get_DTC_StatusBits((unsigned char)id);
    if (k >= 4)
        return;
    e = ENTRY(LIST_A, k);
    b = ENTRY(LIST_B, k)[FLAGS];
    c = ENTRY(LIST_C, k)[FLAGS];
    if (ZS_U8(mis_a_obd_ctr) < 3 && !(e[FLAGS] & 0x40) && !pending(b) && !pending(c))
        return;
    if (e[FLAGS] & 0x10)
        return;
    process(id, e, 0xCA68, pending(b) || pending(c), 1);
}

void DTC_Status_Proc_2(unsigned id)
{
    unsigned char k;
    unsigned char *e;

    if (!TST(obd_sf, 13))
        return;
    k = Get_DTC_StatusBits((unsigned char)id);
    if (k >= 4)
        return;
    if (TST(lv_er_carb_b4, 3)) {
        if (ZS_U8(mis_b4_obd_ctr) < 4)
            return;
        e = ENTRY(LIST_C, k);
    } else {
        e = ENTRY(LIST_B, k);
    }
    if (e[FLAGS] & 0x10)
        return;
    process(id, e, 0xCA6C, 0, 1);
}

void DTC_Status_Proc_3(unsigned id)
{
    unsigned char k;
    unsigned char *e;

    dtc_status_work = REC((unsigned char)id)[0];
    if (!TST(dtc_status_work, 5))
        return;
    k = Get_DTC_StatusBits((unsigned char)id) - 4;
    if (k >= 2)
        return;
    e = ENTRY(LIST_D, k);
    if (e[FLAGS] & 0x10)
        return;
    process(id, e, 0xC952, 0, 0);
}

void Eval_DTC_Status(unsigned id)
{
    unsigned char i = id, k;
    unsigned char *r = REC(i);

    if (r[0] & 0x20)
        return;
    r[0] |= 0x20;
    if (!(((const unsigned char *)0x522EU)[22U * i] & 0x60))
        return;
    k = Get_DTC_StatusBits(i);
    if (k < 4) {
        ENTRY(LIST_A, k)[FLAGS] |= 0x20;
        ENTRY(LIST_B, k)[FLAGS] |= 0x20;
        ENTRY(LIST_C, k)[FLAGS] |= 0x20;
    } else {
        k = Get_DTC_StatusBits(i) - 4;
        if (k < 2)
            ENTRY(LIST_D, k)[FLAGS] |= 0x20;
    }
}

_Bool Calc_Mis_Rate_FromFault(unsigned id)
{
    unsigned char k = Get_DTC_StatusBits((unsigned char)id);

    return k < 4 && (ENTRY(LIST_A, k)[FLAGS] & 0x10);
}
