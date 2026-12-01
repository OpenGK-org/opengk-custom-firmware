/*
 * The catalyst-damage misfire flag lv_er_carb_b4 bit 8 (kept in the NVM
 * block at 578H, its xor_routine sum at 57AH) and bit 9. Replaces
 * mis_b4.a66. NVM_Save_s578 writes the flag byte and the sum from words
 * on the user stack, which the elevated write only records
 * (bl_exec_src_ptr); where the C keeps them may differ (compiler issue
 * 36). Callers read no registers afterwards beyond R8 (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"
#include "nvm.h"

void ClrBits_lv_er_carb_b4_c7c(void) __asm__("CLRBITS_LV_ER_CARB_B4_C7C");
void Set_lv_er_carb_b4(void) __asm__("SET_LV_ER_CARB_B4");
void NVM_Restore_s578(void) __asm__("NVM_RESTORE_S578");
void NVM_Save_s578(void) __asm__("NVM_SAVE_S578");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define b4 lv_er_carb_b4

void ClrBits_lv_er_carb_b4_c7c(void)
{
    _putbit(0, b4, 9);
}

/* bit 8 clears after 300 (t_ast) with lv_pl bit 9; bit 9 says it was set */
void Set_lv_er_carb_b4(void)
{
    if (!TST(can_fd58, 9))
        return;
    if (!TST(b4, 8)) {
        _putbit(1, b4, 9);
        return;
    }
    if (!TST(lv_pl, 9) || t_ast < 300)
        return;
    _putbit(0, b4, 8);
    _putbit(1, b4, 9);
}

void NVM_Restore_s578(void)
{
    if (TST(can_fd58, 2) || NVM_U16(0x57A) != nvm_sum(0x578, 2)) {
        _putbit(1, b4, 8);
        return;
    }
    _putbit(NVM_U8(0x578) != 0, b4, 8);
}

void NVM_Save_s578(void)
{
    volatile unsigned char flag;
    volatile unsigned sum;

    flag = TST(b4, 8);
    nvm_write(0x578, (unsigned)&flag, 1);
    sum = nvm_sum(0x578, 2);
    nvm_write(0x57A, (unsigned)&sum, 2);
}
