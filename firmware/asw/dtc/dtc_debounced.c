/*
 * The DTC records' debounced updates. A record (14 bytes): status
 * (bit 5 debounced, 6 active, 7 healed), the debounce counter, the
 * occurrence counter, a scratch byte (28h), the environment bytes (copied
 * through the descriptor's pointers at +8..+0EH), the temperature bytes,
 * +0AH the flags (bit 5 tested this cycle, 4 the cycle's result, 0/1 the
 * after-start state, 2/3 confirmed), +0BH the readiness counter, +0CH the
 * 2-bit trip counter, +0DH the first result. The descriptor is 22 bytes
 * in the table at 522EH (page 28H); its index selects the pending bit at
 * 0F854H and the activation words (+2/+4/+6 by the result's bits 1/2) for
 * the freeze-frame lists. Replaces dtc_debounced.a66. Callers read no
 * registers afterwards beyond R6-R9 (tools/callers.py; the RH1 and RH4
 * found after DTC_Update_Debounced are BL_Set_ExecMagic_NVM's and C
 * callers' own loads).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"

void DTC_Update_Status_MIL(unsigned char *rec, const unsigned char *desc) __asm__("DTC_UPDATE_STATUS_MIL");
void DTC_Update_Debounced(unsigned char *rec, const unsigned char *desc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED");
void DTC_Debounce_Core(unsigned char *rec, const unsigned char *desc) __asm__("DTC_DEBOUNCE_CORE");
void DTC_Update_Debounced_OBD(unsigned char *rec, const unsigned char *desc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED_OBD");
void DTC_Update_Imm_V2(unsigned char *rec, const unsigned char *desc) __asm__("DTC_UPDATE_IMM_V2");

void DTC_Capture_FreezeFrame(void) __asm__("DTC_CAPTURE_FREEZEFRAME");
void OBD_Readiness_Grp2(unsigned id) __asm__("OBD_READINESS_GRP2");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define result ZS_U8(dtc_test_result)
#define ST dtc_status_work
#define FF(i) B(0xC3DBU + (i))
#define SFF(i) B(0xC441U + (i))

static unsigned id_of(const unsigned char *desc)
{
    return ((unsigned)desc - 0x522EU) / 22U;
}

/* the DTC's pending bit cleared */
static void clr_pend(unsigned char id)
{
    W(0xF854U + 2U * (id >> 4)) &= ~(1U << (id & 15));
}

/* the descriptor's activation word for the fault id, by the result */
static unsigned act(unsigned char id)
{
    unsigned a = 0x5230U + 22U * id;

    if (result & 2)
        return W(a + 2);
    if (result & 4)
        return W(a + 4);
    return W(a);
}

static void copy_env(unsigned char *rec, const unsigned char *desc)
{
    const unsigned *p = (const unsigned *)(desc + 8);

    rec[4] = B(p[0]);
    rec[5] = B(p[1]);
    rec[6] = B(p[2]);
    rec[7] = B(p[3]);
}

/* the cycle's flags and the trip counter (mil: DTC_Update_Status_MIL's
   first result, readiness and DTC 58h) */
static void trip(unsigned char *rec, const unsigned char *desc, int mil)
{
    unsigned char f = rec[0x0A];

    if (f & 0x10) {
        if (f & 0x20)
            f |= TST(lv_ast, 0) ? 1 : 2;
    } else if (f & 0x20) {
        f |= TST(lv_ast, 0) ? 1 : 2;
        if (desc[0] & 0x0F) {
            unsigned char c = rec[0x0C];
            unsigned char id = id_of(desc);

            f |= 0x10;
            if (c == 3) {
                clr_pend(id);
            } else {
                if (mil && !(f & 4) && c == 0)
                    rec[0x0D] = result;
                if (TST(lv_conf_mis, 7) && (desc[0] & 4))
                    c = 1;
                if (mil && id == 0x58)
                    c = 1;
                else
                    c |= (unsigned char)(c + 1);
                if (c == 3) {
                    f |= 0x0C;
                    if (mil)
                        OBD_Readiness_Grp2(id);
                    clr_pend(id);
                }
            }
            rec[0x0C] = c;
        } else if (desc[0] == 0) {
            f |= 0x10;
        }
    }
    rec[0x0A] = f;
}

void DTC_Update_Status_MIL(unsigned char *rec, const unsigned char *desc)
{
    trip(rec, desc, 1);
}

void DTC_Debounce_Core(unsigned char *rec, const unsigned char *desc)
{
    trip(rec, desc, 0);
}

/* the readiness: tested once its counter reaches max (OBD), or at once */
static void readiness(unsigned char *rec, const unsigned char *desc, unsigned char inc, unsigned char max)
{
    unsigned char f = rec[0x0A];

    if ((f & 0x20) || max == 0)
        return;
    if (TST(obd_sf, 13) && (desc[0] & 0x0F)) {
        unsigned char c = rec[0x0B];

        if (c < max) {
            c = Sat_Add_U8(c, inc);
            if (c >= max)
                f |= 0x20;
            rec[0x0B] = c;
        } else {
            f |= 0x20;
        }
    } else if (desc[0] == 0) {
        f |= 0x20;
    }
    rec[0x0A] = f;
}

/* passed: the pending bit, the counter down, healed at 0 */
static void passed(unsigned char *rec, const unsigned char *desc, unsigned ctr)
{
    unsigned char id = id_of(desc);

    if (B(0xD0DAU + 14U * id) & 0x20)
        clr_pend(id);
    if ((unsigned char)ctr == 0)
        return;
    ctr--;
    if (ctr == 0 && TST(ST, 5)) {
        ST = (ST | 0x80) & ~0x40U;
        rec[0] = ST;
    }
    rec[1] = ctr;
}

void DTC_Update_Debounced(unsigned char *rec, const unsigned char *desc, unsigned inc, unsigned max)
{
    unsigned char in = inc, mx = max;
    unsigned ctr;

    ST = rec[0];
    ctr = rec[1];
    readiness(rec, desc, in, mx);
    if (result == 0) {
        passed(rec, desc, ctr);
        return;
    }
    DTC_Capture_FreezeFrame();
    if (in != 0) {
        if ((unsigned char)ctr < mx) {
            if ((unsigned char)ctr == 0 && !TST(ST, 5) && rec[0] == 0) {   /* a new fault */
                SFF(fmy_s_f_anz) = id_of(desc);
                dtc_act_shadow = act(SFF(fmy_s_f_anz));
                fmy_s_f_anz++;
                copy_env(rec, desc);
                ST = (desc[0] & 0x10) | result;
                rec[0] = ST;
                rec[9] = trt_word;
                rec[8] = ZS_U8(diag_f87f);
            }
            ctr += in;
            if (ctr >= mx) {                    /* debounced */
                ctr = mx;
                if (!TST(ST, 5)) {
                    FF(fmy_f_anz) = id_of(desc);
                    dtc_act = act(FF(fmy_f_anz));
                    fmy_f_anz++;
                    ST |= 0x20;
                    rec[0x0D] = result;
                }
                if (!TST(ST, 6)) {
                    ST |= 0x40;
                    if (rec[2] < 0xFF)
                        rec[2]++;
                }
                if ((ST & 0x0F) != result)
                    copy_env(rec, desc);
                rec[0] = (ST & 0xF0) | result;
                rec[3] = 0x28;
                DTC_Update_Status_MIL(rec, desc);
            }
        } else if (mx != 0) {
            ctr = mx;
            if ((ST & 0x0F) != result)
                copy_env(rec, desc);
            rec[0] = (ST & 0xF0) | result;
            DTC_Update_Status_MIL(rec, desc);
        }
    }
    rec[1] = ctr;
    result = 0;
}

void DTC_Update_Debounced_OBD(unsigned char *rec, const unsigned char *desc, unsigned inc, unsigned max)
{
    unsigned char in = inc, mx = max;
    unsigned ctr;

    if (in == 0) {
        ST = rec[0];
        rec[0x0A] |= 0x20;
        result = 0;
        return;
    }
    ST = rec[0];
    ctr = rec[1];
    readiness(rec, desc, in, mx);
    if (result == 0) {
        passed(rec, desc, ctr);
        return;
    }
    DTC_Capture_FreezeFrame();
    if ((unsigned char)ctr < mx) {
        if ((unsigned char)ctr == 0 && !TST(ST, 5) && rec[0] == 0) {
            ST = (desc[0] & 0x10) | result;
            rec[0] = ST;
            rec[9] = trt_word;
            rec[8] = ZS_U8(diag_f87f);
        }
        ctr += in;
        if (ctr >= mx) {
            ctr = mx;
            ST |= 0x20;
            if (!TST(ST, 6)) {
                ST |= 0x40;
                if (rec[2] < 0xFF)
                    rec[2]++;
            }
            rec[0] = (ST & 0xF0) | result;
            rec[3] = 0x28;
            DTC_Debounce_Core(rec, desc);
        }
    } else if (mx != 0) {
        ctr = mx;
        rec[0] = (ST & 0xF0) | result;
        DTC_Debounce_Core(rec, desc);
    }
    rec[1] = ctr;
    result = 0;
}

void DTC_Update_Imm_V2(unsigned char *rec, const unsigned char *desc)
{
    ST = rec[0];
    if (desc[0] == 0 || ((desc[0] & 0x0F) && TST(obd_sf, 13)))
        rec[0x0A] |= 0x20;
    if (result == 0) {
        unsigned char id = id_of(desc);

        if (B(0xD0DAU + 14U * id) & 0x20)
            clr_pend(id);
        if (TST(ST, 6)) {
            ST = (ST | 0x80) & ~0x40U;
            rec[0] = ST;
            rec[1] = 0;
        }
        return;
    }
    DTC_Capture_FreezeFrame();
    if (TST(ST, 6)) {
        DTC_Debounce_Core(rec, desc);
    } else {
        if (!TST(ST, 5)) {
            copy_env(rec, desc);
            ST = (desc[0] & 0x10) | result | 0x20;
            rec[9] = trt_word;
            rec[8] = ZS_U8(diag_f87f);
        }
        ST |= 0x40;
        rec[0] = ST;
        rec[1] = 0xFF;
        DTC_Debounce_Core(rec, desc);
        rec[3] = 0x28;
        if (rec[2] < 0xFF)
            rec[2]++;
    }
    result = 0;
}
