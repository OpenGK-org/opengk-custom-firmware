/*
 * Rate-based monitor ratios for OBD mode 09 (in-use performance tracking):
 * the counters and, per monitor group, the completion/condition counter
 * pair of the group's member with the lowest ratio. Replaces rbm_tmp.a66.
 *
 * The 19 members are listed at 46C0H in page 28H (through DPP1): a pointer
 * to the member's counter pair (completions, conditions) and its group.
 * The items go out big-endian. The functions return 0 in RL4, as the
 * assembly did (comm_scale.c reads it after OBD_Mode09_Build_IUMPR).
 */
#include "tables.h"
#include "zone_syms.h"
#include "rt.h"
#include "asw/rbm/rbm.h"

unsigned char Calc_RBM_Ratio_Tmp(unsigned grp, unsigned char *dst)
    __asm__("CALC_RBM_RATIO_TMP");
unsigned char Reset_RBM_Ctrs(void) __asm__("RESET_RBM_CTRS");

struct rbm_ctr { unsigned comp, cdn; };
struct rbm_mem { struct rbm_ctr *ctr; unsigned char grp, pad; };
#define RBM_MEM ((const struct rbm_mem *)rbm_mon_tab__near)
#define RBM_N   19

/* the counters' ratio, scaled by 2004h; FFFFh without conditions */
static unsigned ratio(const struct rbm_ctr *c)
{
    if (c->cdn == 0)
        return 0xFFFF;
    return MulDiv_U16_Round_Sat(c->comp, 0x2004, c->cdn);
}

/* a word to dst, big-endian */
static unsigned char *put_be(unsigned char *dst, unsigned w)
{
    dst[0] = (unsigned char)(w >> 8);
    dst[1] = (unsigned char)w;
    return dst + 2;
}

/* The group's member with the lowest ratio (on a tie the one with more
   conditions; members without conditions only when they come first) goes
   to idx_tmp_rbm and ratio_tmp_rbm, its counters to dst (the conditions
   as 0 when the ratio is FFFFh). Four zero bytes when the group has no
   member. */
unsigned char Calc_RBM_Ratio_Tmp(unsigned grp, unsigned char *dst)
{
    const struct rbm_ctr *c;
    unsigned char i, j;
    unsigned r;
    int full;

    for (i = 0; i < RBM_N && RBM_MEM[i].grp != (unsigned char)grp; i++)
        ;
    if (i >= RBM_N) {
        for (j = 0; j < 4; j++)
            dst[j] = 0;
        return 0;
    }
    ratio_tmp_rbm = ratio(RBM_MEM[i].ctr);
    idx_tmp_rbm = i;
    for (j = i + 1; j < RBM_N; j++) {
        c = RBM_MEM[j].ctr;
        if (RBM_MEM[j].grp != (unsigned char)grp || c->cdn == 0)
            continue;
        r = ratio(c);
        if (r < ratio_tmp_rbm) {
            ratio_tmp_rbm = r;
            idx_tmp_rbm = j;
        } else if (r == ratio_tmp_rbm &&
                   c->cdn > RBM_MEM[idx_tmp_rbm].ctr->cdn) {
            idx_tmp_rbm = j;
        }
    }
    c = RBM_MEM[idx_tmp_rbm].ctr;
    full = ratio_tmp_rbm != 0xFFFF;     /* before dst is written, as the assembly */
    dst = put_be(dst, c->comp);
    put_be(dst, full ? c->cdn : 0);
    return 0;
}

/* the 32-byte mode 09 record: the two counters (byte-swapped through rbm_swap_tmp, as the
   assembly), then the four groups at 4, 12, 20 and 28 */
unsigned char OBD_Mode09_Build_IUMPR(unsigned char *dst)
{
    unsigned char i;

    for (i = 0; i < 32; i++)
        dst[i] = 0;
    ZS_U16(rbm_swap_tmp) = ctr_cdn_obd_rbm;
    dst[0] = ZS_U8(rbm_swap_tmp_byte_1_);
    dst[1] = ZS_U8(rbm_swap_tmp);
    ZS_U16(rbm_swap_tmp) = ctr_igk_cyc_rbm;
    dst[2] = ZS_U8(rbm_swap_tmp_byte_1_);
    dst[3] = ZS_U8(rbm_swap_tmp);
    Calc_RBM_Ratio_Tmp(0, dst + 4);
    Calc_RBM_Ratio_Tmp(1, dst + 12);
    Calc_RBM_Ratio_Tmp(3, dst + 20);
    Calc_RBM_Ratio_Tmp(2, dst + 28);
    return 0;
}

unsigned char Reset_RBM_Ctrs(void)
{
    unsigned char i;

    ctr_igk_cyc_rbm = 0;
    ctr_cdn_obd_rbm = 0;
    for (i = 0; i < RBM_N; i++) {
        RBM_MEM[i].ctr->cdn = 0;
        RBM_MEM[i].ctr->comp = 0;
    }
    return 0;
}
