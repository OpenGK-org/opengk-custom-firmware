/*
 * The stored DTC list: removing an entry, and finding one by its code.
 * Replaces diag_by.a66. Callers read RL4 from Count_DTC_By_Status and
 * nothing else (tools/callers.py).
 *
 * The list has 10 entries: a pair of bytes each at CE8DH (the first is the
 * DTC's index in the DTC table, FFh for a free entry) and a 14-byte record
 * each at CE00H. Count_DTC_By_Status reads a "DTC table" of 16H-byte
 * entries with three codes each from 5230H through DPP1 (page 28H, 0A5230H):
 * in this image, as in the OEM's, that address holds the code of
 * sys/sys_output.a66 (Reset_ODP7_230), not a table, so the codes it
 * compares are instruction bytes. Kept as it is; to look at separately.
 */
#include "zone_syms.h"

void Find_DTC_By_Status(unsigned code) __asm__("FIND_DTC_BY_STATUS");
unsigned Count_DTC_By_Status(unsigned code) __asm__("COUNT_DTC_BY_STATUS");

#define N_DTC     10
#define DTC_IDX(i) (((unsigned char *)0xCE8DU)[2 * (i)])
#define DTC_REC(i) ((unsigned char *)0xCE00U + 14 * (i))
#define DTC_TAB   ((const unsigned *)0x5230U)     /* 0BH words an entry */
#define stored    ZS_U8(diag_c35f)                /* number of stored DTCs */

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
