/*
 * DTC record and freeze-frame reads: the code word of a stored fault, by
 * its status, from the DTC table; and the shift of a fault list.
 * Replaces comm_record.a66.
 *
 * The DTC table is the one diag_by.c reads: 0BH words an entry at 5230H
 * through DPP1, the first three words the codes for a status (low nibble)
 * of 1 or 8, of 2, and of anything else. The fault memory has 14-byte
 * entries; with kwp_c360 = 1 the entry's own DTC index is at 0CE8DH, two
 * bytes an entry. With kwp_c360 neither 0 nor 1 the record functions
 * return what came in R13, as the assembly (which left R13 alone); the
 * callers read R4 (tools/callers.py). The byte arguments come as words
 * (only their low byte counts, as in the assembly).
 */
#include "zone_syms.h"

unsigned Get_DTC_Record_1(unsigned i, unsigned r13) __asm__("GET_DTC_RECORD_1");
unsigned Read_FreezeFrame_2(unsigned i) __asm__("READ_FREEZEFRAME_2");
unsigned Get_DTC_Record_2(unsigned i, unsigned r13) __asm__("GET_DTC_RECORD_2");
void Delay_Loop_da664(unsigned char *buf, unsigned n, unsigned from)
    __asm__("DELAY_LOOP_DA664");
void Nop_da69e(void) __asm__("NOP_DA69E");

#define DTC_TAB   ((const unsigned *)0x5230U)
#define FM_A      ((const unsigned char *)0xD0D0U)   /* 14-byte entries */
#define FM_B      ((const unsigned char *)0xCE00U)
#define FM_B_IDX  ((const unsigned char *)0xCE8DU)   /* 2 bytes an entry */
#define FF_LIST   ((const unsigned char *)0xC3DBU)

/* the code of DTC k for the status byte s */
static unsigned dtc_code(unsigned char k, unsigned char s)
{
    const unsigned *e = DTC_TAB + 11U * k;

    s &= 0x0F;
    if (s == 1 || s == 8)
        return e[0];
    if (s == 2)
        return e[1];
    return e[2];
}

/* by the status at byte 0 of the entry */
unsigned Get_DTC_Record_1(unsigned i, unsigned r13)
{
    i &= 0xFF;
    if (ZS_U8(kwp_c360) == 0)
        return dtc_code(i, FM_A[14U * i]);
    if (ZS_U8(kwp_c360) == 1)
        return dtc_code(FM_B_IDX[2U * i], FM_B[14U * i]);
    return r13;
}

/* by the status at byte 0DH of the entry */
unsigned Get_DTC_Record_2(unsigned i, unsigned r13)
{
    i &= 0xFF;
    if (ZS_U8(kwp_c360) == 0)
        return dtc_code(i, FM_A[14U * i + 0x0D]);
    if (ZS_U8(kwp_c360) == 1)
        return dtc_code(FM_B_IDX[2U * i], FM_B[14U * i + 0x0D]);
    return r13;
}

/* the same for the i-th DTC of the freeze-frame list */
unsigned Read_FreezeFrame_2(unsigned i)
{
    unsigned char k = FF_LIST[i & 0xFF];

    return dtc_code(k, FM_A[14U * k + 0x0D]);
}

/* buf[from + 1 .. n - 1] one byte down (from counts in a byte), then 0 to
   buf[n - 1]: an entry taken out of a list of n */
void Delay_Loop_da664(unsigned char *buf, unsigned n, unsigned from)
{
    unsigned char i;

    for (i = (unsigned char)(from + 1); i < (unsigned char)n; i++)
        buf[i - 1U] = buf[i];
    buf[(unsigned char)n - 1U] = 0;
}

void Nop_da69e(void)
{
}
