/*
 * The speed/load window of a diagnosis and the IV combustion task.
 * Replaces iga_window.a66.
 *
 * Check_N_Window widens a 4-byte window (0 n low, 1 load low, 2 n high,
 * 3 load high) to n_32 and lv_iga_cc2b; an empty one (n high 0) starts at
 * them. Reset_trt_word_40c and Task_IV_Combustion are pointer-table
 * targets. Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"

void Reset_trt_word_40c(void) __asm__("RESET_TRT_WORD_40C");
void Check_N_Window(unsigned char *w) __asm__("CHECK_N_WINDOW");
void Task_IV_Combustion(void) __asm__("TASK_IV_COMBUSTION");
void Diag_IV_Combustion(void) __asm__("DIAG_IV_COMBUSTION");
void SpinHalt_a3d48(void) __asm__("SPINHALT_A3D48");
void ProgSession_StateMachine_VbGated(void) __asm__("PROGSESSION_STATEMACHINE_VBGATED");

#define load ZS_U8(lv_iga_cc2b)

void Reset_trt_word_40c(void)
{
    trt_word++;
    ZS_U16(crank_tim_13) = 0x168;
}

void Check_N_Window(unsigned char *w)
{
    if (w[2] == 0) {
        w[2] = n_32;
        w[0] = w[2];
        w[3] = load;
        w[1] = w[3];
        return;
    }
    if (w[2] < n_32)
        w[2] = n_32;
    else if (w[0] > n_32)
        w[0] = n_32;
    if (w[3] < load)
        w[3] = load;
    else if (w[1] > load)
        w[1] = load;
}

void Task_IV_Combustion(void)
{
    if (state_out_act & (1U << 14))
        _putbit(0, state_out_act, 14);
    else
        Diag_IV_Combustion();
    SpinHalt_a3d48();
    ProgSession_StateMachine_VbGated();
}
