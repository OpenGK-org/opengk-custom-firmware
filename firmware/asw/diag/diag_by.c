/*
 * The stored DTC list: removing an entry, and finding one by its code.
 * Replaces diag_by.a66. Callers read RL4 from Count_DTC_By_Status and
 * nothing else (tools/callers.py).
 *
 * The list has 10 entries: a pair of bytes each at CE8DH (the first is the
 * DTC's index in the DTC table, FFh for a free entry) and a 14-byte record
 * each at CE00H. Count_DTC_By_Status finds the entry whose DTC has the
 * code asked for: 5230H through DPP1 (28H) is 0A1230H, the DTC descriptors
 * at 0A122EH (22 bytes each) from their +2, so an entry's three words are
 * the descriptor's codes (BCD: 0123H is P0123; dtc_activation.c).
 */
#include "tables.h"
#include "zone_syms.h"
#include "asw/diag/diag.h"

#define N_DTC     10
#define DTC_IDX(i) (((unsigned char *)(fmy_rec_bk_idx__addr + 1U))[2 * (i)])
#define DTC_REC(i) ((unsigned char *)fmy_rec_bk__addr + 14 * (i))
#define DTC_TAB   ((const unsigned *)(dtc_desc__near + 0x2U))     /* the descriptors' codes, 0BH words an entry */
#define stored    ZS_U8(nr_dtc_stored)                /* number of stored DTCs */

/* the entry whose index byte is code's low byte (the first one) is
   removed: the ones after it move up until a free one, the last one used
   is freed and its record cleared, and the count goes down */
void Find_DTC_By_Status(unsigned code)
{
    unsigned char i, j;

    for (i = 0; i < N_DTC && DTC_IDX(i) != (unsigned char)code; i++)
        ;
    if (i == N_DTC)
        return;
    stored = stored - 1;
    for (; DTC_IDX(i + 1) != 0xFF && i < 9; i++) {
        DTC_IDX(i) = DTC_IDX(i + 1);
        for (j = 0; j < 14; j++)
            DTC_REC(i)[j] = DTC_REC(i)[14 + j];
    }
    DTC_IDX(i) = 0xFF;
    for (j = 0; j < 14; j++)
        DTC_REC(i)[j] = 0;
}

/* RL4: the first list entry whose DTC has code as one of its three codes,
   FFh when none of the 10 does */
unsigned Count_DTC_By_Status(unsigned code)
{
    unsigned char i;
    const unsigned *e;

    for (i = 0;; i++) {
        e = DTC_TAB + DTC_IDX(i) * 0x0B;
        if (e[1] == code || e[0] == code || e[2] == code)
            return i;
        if (i >= 9)
            return 0xFF;
    }
}
