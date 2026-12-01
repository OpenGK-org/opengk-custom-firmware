/*
 * IVVT per-bank RAM structure: the cam adaptation table, its state and the
 * adaptation index. Replaces ivvt_ram.a66.
 *
 * p_ivvt_cam_m points at the current bank's structure (0CADAH is the one
 * ivvt_cam_3.a66 sets up, whose pointers are set here first, as in
 * ivvt_ptrs.c); the word at offset 0C0H of it points at the bank's 16-word
 * cam adaptation table. Every access goes through the pointers, as in the
 * assembly, so a table that overlaps the structure behaves the same.
 * Callers read no registers afterwards (tools/callers.py; R6, which
 * IVVT_Set_RamPtr_1 saved, is callee-saved).
 */
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void IVVT_Set_RamPtr_1(void) __asm__("IVVT_SET_RAMPTR_1");
void IVVT_Set_RamPtr_2(void) __asm__("IVVT_SET_RAMPTR_2");
void IVVT_CamAd_State(void) __asm__("IVVT_CAMAD_STATE");
void Set_Idx_Cam_Ad(unsigned char *const *src) __asm__("SET_IDX_CAM_AD");
void Nop_b4872(void) __asm__("NOP_B4872");

#define cam_m ZS_U16(p_ivvt_cam_m)
#define cam_s ZS_U16(p_ivvt_cam_s)
#define W(p, o) (*(unsigned *)((unsigned char *)(p) + (o)))

/* the table pointer of the structure at 0CADAH */
static inline __attribute__((always_inline)) void set_tab(unsigned char *m)
{
    if ((unsigned)m == 0xCADAU)
        W(m, 0xC0) = 0xF6B0;
}

/* the table to 8000h */
void IVVT_Set_RamPtr_1(void)
{
    unsigned char *m = (unsigned char *)cam_m;
    unsigned char i;

    set_tab(m);
    for (i = 0; i < 16; i++)
        ((unsigned *)W(m, 0xC0))[i] = 0x8000;
}

void IVVT_Set_RamPtr_2(void)
{
    set_tab((unsigned char *)cam_m);
}

/* the table entry at the temperature's breakpoint plus the adaptation in
   word off, within the calibrated limits, once (done flag at byte flag)
   while the adaptation is nonzero */
static void adapt(unsigned char *m, unsigned off, unsigned flag)
{
    unsigned *t;

    if (W(m, off) == 0) {
        m[flag] = 0;
        return;
    }
    if (m[flag] != 0)
        return;
    t = (unsigned *)W(m, 0xC0) + ZS_U8(ip_idx);
    *t = Clamp_U16(Sat_Add_S16_v2(*t, (int)W(m, off)), c_ivvthpwm_ad_min,
                   c_ivvthpwm_ad_max);
    /* the assembly forms the address again after the calls */
    m[flag] = 1;
}

/* While IVVT runs (state 2), the two adaptations of bytes 0B6H and 0CCH are
   added to the table at the breakpoint of tmag_ivvt; the flags 0C2H/0C3H
   are set on entry (0C4H). Otherwise 0C4H is cleared. */
void IVVT_CamAd_State(void)
{
    unsigned char *m = (unsigned char *)cam_m;

    if (ZS_U16(state_ivvt) != 2) {
        m[0xC4] = 0;
        return;
    }
    if (m[0xC4] == 0) {
        m[0xC4] = 1;
        m[0xC3] = 1;
        m[0xC2] = 1;
    }
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tmag_ivvt_1_ivvt), tmag_ivvt);
    adapt(m, 0xB6, 0xC2);
    adapt(m, 0xCC, 0xC3);
}

/* The structure's pointers are set first for 0CADAH (with the word at 12H
   from cam_ad_ivvt_in_1). The difference of **src and byte 1 of the
   variable at pointer 8 goes to word 0EH (and 0CH when p_ivvt_cam_s is
   0CBCAH), **src to the bytes 14H, 16H and 17H and to 20H/21H of
   p_ivvt_cam_s; the adaptation index to 40h. */
void Set_Idx_Cam_Ad(unsigned char *const *src)
{
    unsigned char *m = (unsigned char *)cam_m;
    unsigned char *s = (unsigned char *)cam_s;
    unsigned char b;

    if ((unsigned)m == 0xCADAU) {
        W(m, 0x08) = 0xF6D0;
        W(m, 0x0A) = 0xF6D2;
        W(m, 0x10) = 0xF6D4;
        W(m, 0x12) = ZS_U16(cam_ad_ivvt_in_1);
        W(m, 0x22) = 0xC23A;
    }
    m[0x1E] = 0;
    W(m, 0x0E) = (unsigned)**src - ((unsigned char *)W(m, 0x08))[1];
    if ((unsigned)s == 0xCBCAU)
        W(m, 0x0C) = W(m, 0x0E);
    b = **src;
    s[0x21] = b;
    s[0x20] = b;
    m[0x17] = b;
    m[0x16] = b;
    m[0x14] = b;
    idx_cam_ad_ivvt = 0x40;
}

void Nop_b4872(void)
{
}
