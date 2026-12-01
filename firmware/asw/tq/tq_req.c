/*
 * Clutch torque request and the torque request factor. Replaces
 * tq_req.a66. Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"

void Calc_TQ_Req_Clu(void) __asm__("CALC_TQ_REQ_CLU");
void Calc_Fac_TQ_Req(void) __asm__("CALC_FAC_TQ_REQ");

#define BIT(n) (1U << (n))
#define tq_f744 ZS_U16(lv_tq_f744)     /* a factor limit (compared with fac_tq_req_driv) */
#define tq_f752 ZS_U16(lv_tq_f752)

/* fac_tq_req, at most 8000h (1.0), places the clutch torque request between
   the minimum and maximum clutch torque; tqi_min_req is the minimum less
   the losses, 0 when negative or when lv_ch bit 6 is set */
void Calc_TQ_Req_Clu(void)
{
    int r;

    fac_tq_req_clu = fac_tq_req < 0x8000U ? fac_tq_req : 0x8000U;
    tq_req_clu = Sat_Add_S16(Mul_Q15_Sat_Signed(Sat_Sub_S16(tq_max_clu, tq_min_clu), fac_tq_req_clu),
                             tq_min_clu);
    r = Sat_Sub_S16(tq_min_clu, tq_loss);
    tqi_min_req = r < 0 || (lv_ch & BIT(6)) ? 0 : (unsigned)r;
}

/* fac_tq_cru_sub: the driver's factor, or the (larger) limit at F744H when
   lv_lam_fd2c bit 11 enables it; fac_tq_req: that, or the (smaller) limit
   at F752H when bit 12 enables it. lv_fcut_fast bits 2-4 say which won.
   The flags go through _putbit (BSET/BCLR): compiler issue 33. */
void Calc_Fac_TQ_Req(void)
{
    unsigned t;
    int lim;

    if (lv_lam_fd2c & BIT(11)) {
        t = tq_f744;
        if (t > fac_tq_req_driv) {
            fac_tq_cru_sub = t;
            lv_fcut_fast |= BIT(2);
            lv_fcut_fast |= BIT(4);
        } else {
            fac_tq_cru_sub = fac_tq_req_driv;
            lv_fcut_fast &= ~BIT(4);
            _putbit(tq_f744 == fac_tq_req_driv, lv_fcut_fast, 2);
        }
    } else {
        fac_tq_cru_sub = fac_tq_req_driv;
        lv_fcut_fast &= ~BIT(2);
        lv_fcut_fast &= ~BIT(4);
    }
    t = tq_f752;
    lim = (lv_lam_fd2c & BIT(12)) && t < fac_tq_cru_sub;
    fac_tq_req = lim ? t : fac_tq_cru_sub;
    _putbit(lim, lv_fcut_fast, 3);
}
