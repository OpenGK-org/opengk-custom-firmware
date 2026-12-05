/*
 * The CCP data acquisition: the scheduler of DAQ list 0-5 (its entry at
 * 0E50CH + 8 k: +0 the state, 1 running; +1 the last ODT, +2 the next;
 * the ODT table's base from the code flash at 4F56H + 6 k), sending
 * from the next ODT on as many as CCP_DAQ_BuildDTO takes and wrapping
 * to ODT 0 after the last (result 1: done, not running or busy
 * reprogramming; 0: more to send); the tasks that run it (A: the
 * cylinder's list, its pending bit in ccp_cf0a set while more remain;
 * B: list 4; C: list 5's entry at 0E534H, one ODT a call; D: the highest
 * pending list, its bit cleared when done); the ODT buffer's fill (each
 * 16-byte ODT: its number, PID 0, seven words 4C94H); and the copy of a
 * list of (page offset, page, length) blocks into a buffer (the count
 * copied in R4).
 *
 * All far; the tasks are entries of the task table at 0A22B4H. Callers
 * read RL4 (the results) and R9, which is saved (tools/callers.py; its
 * "R7 on entry" of CCP_DAQ_BuildDTO is the push). Replaces comm_daq.a66.
 */
#include <c166.h>
#include "zone_syms.h"

unsigned CCP_DAQ_Scheduler(unsigned k) __asm__("CCP_DAQ_SCHEDULER");
void CCP_DAQ_Task_A(void) __asm__("CCP_DAQ_TASK_A");
void CCP_DAQ_Task_B(void) __asm__("CCP_DAQ_TASK_B");
void CCP_DAQ_Task_C(void) __asm__("CCP_DAQ_TASK_C");
void CCP_DAQ_Task_D(void) __asm__("CCP_DAQ_TASK_D");
void Advance_Buffer_Ptr(unsigned char *p, unsigned n, unsigned odt) __asm__("ADVANCE_BUFFER_PTR");
void Advance_Buffer_Ptr_C966(unsigned char *p, unsigned n, unsigned odt) __asm__("ADVANCE_BUFFER_PTR_C966");
unsigned Flash_Compare_Block(unsigned char *dst, const unsigned *blk) __asm__("FLASH_COMPARE_BLOCK");
unsigned char CCP_DAQ_BuildDTO(unsigned odt, unsigned k, unsigned n) __asm__("CCP_DAQ_BUILDDTO");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define LIST(k) ((unsigned char *)0xE50CU + 8U * (k))
#define ODT_BASE(k) (*(const unsigned *)(0x4F56U + 6U * (k)))  /* page 28H, DPP1 */
#define ODT_BASE5 (*(const unsigned *)0x4F74U)
#define PENDING ZS_U16(ccp_cf0a)

unsigned CCP_DAQ_Scheduler(unsigned k)
{
    unsigned char *e;
    unsigned n, left;

    k = (unsigned char)k;
    if (TST(kwp_prog_flags, 8) || k >= 6)
        return 1;
    e = LIST(k);
    if (e[0] != 1)
        return 1;
    n = e[1] - e[2] + 1;
    left = n - CCP_DAQ_BuildDTO(ODT_BASE(k) + 16U * e[2], k, n);
    if (e[1] < e[2] + left) {
        e[2] = 0;
        return 1;
    }
    e[2] += (unsigned char)left;
    return 0;
}

void CCP_DAQ_Task_A(void)
{
    if ((unsigned char)CCP_DAQ_Scheduler(seg_nr) == 0)
        PENDING |= 0x8000U >> (seg_nr & 15);
}

void CCP_DAQ_Task_B(void)
{
    if ((unsigned char)CCP_DAQ_Scheduler(4) == 0)
        PENDING |= 0x0800;
}

void CCP_DAQ_Task_C(void)
{
    unsigned char *e = LIST(5);

    if (TST(kwp_prog_flags, 8) || e[0] != 1)
        return;
    CCP_DAQ_BuildDTO(ODT_BASE5 + 16U * e[2], 5, 1);
    if (e[1] < e[2] + 1)
        e[2] = 0;
    else
        e[2]++;
}

void CCP_DAQ_Task_D(void)
{
    if (PENDING == 0)
        return;
    if ((unsigned char)CCP_DAQ_Scheduler(_prior(PENDING)) != 0)
        PENDING &= ~(0x8000U >> _prior(PENDING));
}

static void fill(unsigned char *p, unsigned n, unsigned odt)
{
    while (n-- != 0) {
        unsigned *a = (unsigned *)p;

        p[1] = (unsigned char)odt++;
        p[0] = 0;
        a[7] = 0x4C94;
        a[6] = 0x4C94;
        a[5] = 0x4C94;
        a[4] = 0x4C94;
        a[3] = 0x4C94;
        a[2] = 0x4C94;
        a[1] = 0x4C94;
        p += 16;
    }
}

void Advance_Buffer_Ptr(unsigned char *p, unsigned n, unsigned odt)
{
    fill(p, n, odt);
}

void Advance_Buffer_Ptr_C966(unsigned char *p, unsigned n, unsigned odt)
{
    fill(p, n, odt);
}

unsigned Flash_Compare_Block(unsigned char *dst, const unsigned *blk)
{
    unsigned cnt = 0;

    for (; blk[2] != 0; blk += 3) {
        unsigned pof = blk[0], pag = blk[1], n = blk[2];

        for (; n != 0; n--, cnt++)
            *dst++ = *(const unsigned char _far *)_mkfp(pof++, pag);
    }
    return cnt;
}
