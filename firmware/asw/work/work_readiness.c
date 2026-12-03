/*
 * The OBD drive cycle's end for the stored faults: each DTC in the list
 * at 0C3DBH, its entry at 0D0D0H + 14 id (+0AH the status, +0CH the trip
 * counter). Grouped DTCs (misfire, catalyst: Get_DTC_StatusBits) age
 * their 8-byte entries in the lists at 0D69AH/0D6BAH/0D6DAH (groups 0-3)
 * or 0D6FAH (groups 4-5): +4 the flags, +5 the 2-bit counter, +6 the
 * healing timer; a cycle in the same conditions (Sort3_Bytes against
 * 0D672H, the load/speed band in obd_sf bits 0/1) counts down a
 * confirmed fault or clears a pending one, else the timer runs out. The
 * others count their trip counter down. OBD_Readiness_Grp4 starts a new
 * cycle. Replaces work_readiness.a66. Callers read no registers
 * afterwards beyond R6-R9 (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"

void OBD_Readiness_DTC(void) __asm__("OBD_READINESS_DTC");
void OBD_Readiness_Grp4(void) __asm__("OBD_READINESS_GRP4");

unsigned char Get_DTC_StatusBits(unsigned id) __asm__("GET_DTC_STATUSBITS");
_Bool Sort3_Bytes(const unsigned char *a, const unsigned char *b) __asm__("SORT3_BYTES");
void Nop_db00c(unsigned char *e) __asm__("NOP_DB00C");
void Diag_DTC_dd4a4(void) __asm__("DIAG_DTC_DD4A4");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define ST dtc_status_work
#define FF ((unsigned char *)0xC3DBU)
#define ENTRY(id) ((unsigned char *)0xD0D0U + 14U * (id))
#define DESC0(id) (((const unsigned char *)0x522EU)[22U * (id)])
#define GRP(list, k) ((unsigned char *)(list) + 8U * (k))
#define LIST_A 0xD69AU
#define LIST_B 0xD6BAU
#define LIST_C 0xD6DAU
#define LIST_D 0xD6FAU
#define BAND ((const unsigned char *)0xD672U)
#define FLAGS 4
#define CTR 5
#define TMR 6

/* the cycle in the entry's band (Sort3_Bytes) and its load range
   (obd_sf bit 0, or bit 1 for flag bit 1) */
static int same_cycle(unsigned char *e)
{
    if (!Sort3_Bytes(BAND, e))
        return 0;
    return TST(ST, 1) ? TST(obd_sf, 1) : TST(obd_sf, 0);
}

/* a group entry's cycle; late: the timer counts down before the
   confirmed bit's test (the 4-5 list) */
static void age(unsigned char *e, int late)
{
    ST = e[FLAGS];
    if (!(ST & 0x40) || !TST(ST, 5) || TST(ST, 4))
        return;
    if (TST(ST, 3)) {
        if (same_cycle(e)) {
            unsigned char o = e[CTR];

            e[CTR] = o - 1;
            e[CTR] = (unsigned char)(o - 1) & 3;
            if (e[CTR] == 0)
                ST &= ~0x08U;
        }
    } else if (same_cycle(e)) {
        e[CTR] = 0;
        if (!TST(ST, 2)) {
            Nop_db00c(e);
            ST = e[FLAGS];
        }
    } else if (late) {
        e[TMR]--;
        if (!TST(ST, 2) && e[TMR] == 0) {
            Nop_db00c(e);
            ST = e[FLAGS];
        }
    } else if (!TST(ST, 2)) {
        if (--e[TMR] == 0) {
            Nop_db00c(e);
            ST = e[FLAGS];
        }
    }
    e[FLAGS] = ST;
}

/* the record's status from its groups' confirmed bits, healed (bit 7
   cleared) unless confirmed */
static void record(unsigned char *r, unsigned char conf, unsigned char ctr)
{
    ST = r[0x0A];
    ST &= 0xFFF3;
    ST |= conf & 0x0C;
    r[0x0C] = ctr;
    if (!TST(ST, 2))
        ST &= ~0x80U;
    r[0x0A] = ST;
}

void OBD_Readiness_DTC(void)
{
    unsigned char i;

    for (i = 0; i < fmy_f_anz; i++) {
        unsigned char id = FF[i];
        unsigned char *r = ENTRY(id);
        unsigned char k;

        if (DESC0(id) & 0x0F) {                 /* ungrouped: the trip counter */
            ST = r[0x0A];
            if (!TST(ST, 5) || TST(ST, 4))
                continue;
            if (id == 0x43 && !(crc_status & 0x2108))
                continue;
            if (TST(ST, 3)) {
                r[0x0C]--;
                if (r[0x0C] == 0)
                    ST &= ~0x08U;
            } else {
                r[0x0C] = 0;
                if (!TST(ST, 2))
                    ST &= ~0x80U;
            }
            r[0x0A] = ST;
        } else if (DESC0(id) & 0x20) {          /* groups 0-3 */
            unsigned char *a, *b, *c, n;

            k = Get_DTC_StatusBits(id);
            if (k >= 4)
                continue;
            a = GRP(LIST_A, k);
            b = GRP(LIST_B, k);
            c = GRP(LIST_C, k);
            age(a, 0);
            age(b, 0);
            if (ZS_U8(diag_c4ab) == 0 || ZS_U8(diag_c4ab) >= 4)
                age(c, 0);
            n = a[CTR] > b[CTR] ? a[CTR] : b[CTR];
            if (n < c[CTR])
                n = c[CTR];
            record(r, a[FLAGS] | b[FLAGS] | c[FLAGS], n);
        } else if (DESC0(id) & 0x40) {          /* groups 4-5 */
            unsigned char *d;

            k = Get_DTC_StatusBits(id) - 4;
            if (k >= 2)
                continue;
            d = GRP(LIST_D, k);
            age(d, 1);
            record(r, d[FLAGS], d[CTR]);
        }
    }
    _putbit(0, obd_sf, 13);
    ZS_U8(diag_c4ab) = 0;
}

void OBD_Readiness_Grp4(void)
{
    unsigned char i;

    _putbit(0, obd_sf, 13);
    for (i = 0; i < 0x66; i++) {
        unsigned char *r = ENTRY(i) + 0x0A;

        r[0] &= 0xCF;
        r[1] = 0;
    }
    for (i = 0; i < 4; i++) {
        GRP(LIST_A, i)[FLAGS] &= 0xCF;
        GRP(LIST_B, i)[FLAGS] &= 0xCF;
        GRP(LIST_C, i)[FLAGS] &= 0xCF;
    }
    for (i = 0; i < 2; i++)
        GRP(LIST_D, i)[FLAGS] &= 0xCF;
    Diag_DTC_dd4a4();
}
