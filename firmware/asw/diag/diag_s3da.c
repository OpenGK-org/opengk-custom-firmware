/*
 * The DTC shadow table (10 slots at 0CE8CH: slot index and DTC id, each
 * slot's 14-byte record at 0CE00H): restored from the NVM block at 3DAH
 * when its checksum holds and c_clr_fmy_backup is 0, else rebuilt; and the
 * shadowing of the stored DTCs (Diag_VS_Plaus: for each entry of the fault
 * memory, the slot it takes by its age, records shifting down).
 *
 * Diag_VS_Plaus keeps the slot it settles on (R12, its low byte) and the
 * slot word being shifted (R13) across its inner loop; both are set before
 * they are read in each pass over the fault memory, so the values its
 * caller leaves there (callers.py: "reads R12L R13 on entry") never
 * matter. They are parameters here all the same. Replaces diag_s3da.a66.
 * Callers read nothing afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "nvm.h"

void NVM_Restore_s3da(void) __asm__("NVM_RESTORE_S3DA");
void Diag_VS_Plaus(unsigned r12, unsigned r13) __asm__("DIAG_VS_PLAUS");
void Init_DTC_Shadow_Table(void) __asm__("INIT_DTC_SHADOW_TABLE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define SLOT(i)  B(0xCE8CU + 2U * (i))      /* the slot's record index */
#define SLOTW(i) W(0xCE8CU + 2U * (i))
#define ID(i)    B(0xCE8DU + 2U * (i))      /* the slot's DTC id */
#define FM(k)    B(0xC3DBU + (k))           /* the fault memory's DTC ids */
#define VS lv_cdn_diag_vs_plaus

void NVM_Restore_s3da(void)
{
    unsigned char i, j;

    if (TST(can_fd58, 2) || nvm_sum(0x3DA, 0x98) != NVM_U16(0x472) || c_clr_fmy_backup != 0) {
        Init_DTC_Shadow_Table();
        return;
    }
    for (i = 0; i < 10; i++) {
        unsigned char *rec;

        SLOT(i) = i;
        ID(i) = NVM_U8(0x3DA + i);
        rec = (unsigned char *)(0xCE00U + 14U * SLOT(i));
        for (j = 0; j < 14; j++)
            rec[j] = NVM_U8(0x3E4 + 14U * i + j);
    }
    ZS_U8(diag_c35f) = NVM_U8(0x470);
}

/* a record's age word, big-endian at +0/+1 (its +8/+9 in the shadow) */
#define AGE(base, id) (B((base) + 14U * (id) + 1U) | (unsigned)B((base) + 14U * (id)) << 8)

void Diag_VS_Plaus(unsigned r12, unsigned r13)
{
    unsigned char k, i, j;

    for (k = 0; k < fmy_f_anz; k++) {
        unsigned age;

        _putbit(0, VS, 3);
        _putbit(0, VS, 2);
        age = AGE(0xD0D8U, FM(k));
        for (i = 0; i < 10 && !TST(VS, 2); i++) {
            if (!TST(VS, 3)) {
                /* the first slot no newer than this entry */
                if (age >= AGE(0xCE08U, SLOT(i))) {
                    if (ID(i) == FM(k)) {
                        _putbit(1, VS, 2);
                    } else {
                        _putbit(1, VS, 3);
                        r13 = SLOTW(i);
                    }
                    r12 = i;
                }
            } else if (ID(i) == FM(k) || ID(i) == 0xFF || i == 9) {
                /* the end of the shift: the freed record to the slot taken */
                SLOT((unsigned char)r12) = SLOT(i);
                SLOTW(i) = r13;
                _putbit(1, VS, 2);
            } else {
                unsigned t = SLOTW(i);

                SLOTW(i) = r13;
                r13 = t;
            }
        }
        if (TST(VS, 3) || TST(VS, 2)) {
            /* both addresses first: a slot index of 0AH or more puts the
               record over the slot table itself, as the assembly copies */
            unsigned char *dst = (unsigned char *)(0xCE00U + 14U * SLOT((unsigned char)r12));
            const unsigned char *src = (const unsigned char *)(0xD0D0U + 14U * FM(k));

            for (j = 0; j < 14; j++)
                dst[j] = src[j];
            ID((unsigned char)r12) = FM(k);
        }
    }
}
