/*
 * Torque losses, the start friction torque and the canister-purge torque
 * reserve. Replaces tqfr.a66.
 *
 * The maps are offset by 8000h (stored unsigned, used signed). Callers read
 * no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "tables.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "bits.h"

   /* tpspwm.c */

#define loss_2 ZS_S16(tq_loss_2)

/* descriptors in page 28H */
#define IP_TQFR_ST_INI  IP2D(ip2d_tqfr_st__near)    /* over tco_st */
#define IP_TQFR_ST_DEC  IP2D(ip2d_tqfr_dec_st__near)    /* over tco_st */
#define IP_TQFR_ADD     IP3D(ip3d_tqfr_add__near)    /* over tco, toil */
#define IP_TQ_C672      IP3D(ip3d_tq_loss_lim__near)    /* over n_eng, tco */

/* a map value without its 8000h offset */
static inline __attribute__((always_inline)) int ofs(unsigned v)
{
    return (int)(v + 0x8000U);
}

/* tq_add_cp filters toward the map value over cl_mmv while the purge runs
   (cp_state 4, enabled, the condition bit 14), toward 0 otherwise */
void Calc_TQ_ADD_CP(void)
{
    int t = 0;

    if ((lv_cdn_diag_maf_dif_ch_int & BIT(14)) && cp_state == 4 &&
        lc_tq_add_cp_ena != 0) {
        Get_IP_Word_Y_Axis(CAL_AT(ldp_cl_mmv), cl_mmv);
        t = ofs(Get_IP_Word_2D_Table(CAL_AT(ip_tq_add_cp__cl_mmv)));
    }
    tq_add_cp = Interp_S16(tq_add_cp, t, (unsigned)c_crlc_tq_add_cp << 8);
}

void Calc_TQFR_St(void)
{
    tqfr_st = ofs(Get_IP_Word_2D_Table_DWord_YByte(IP_TQFR_ST_INI, tco_st));
}

void Calc_TQ_Loss_Sum(void)
{
    Calc_TQ_Loss_Trans();
    tq_loss_1 = Sat_Add_S16(tqfr_bas, tq_loss_add);
    tq_loss = loss_2 > tq_loss_1 ? loss_2 : tq_loss_1;
}

/* The friction map over n and the cylinder air mass gives tqfr; with the
   additive terms, tqfr_bas. The same map at the reference air mass (when
   calibrated) gives tqfr_mec and the loss the clutch request filters
   toward. Bit 15 of lv_act_cle_slv_ivvt: tq_loss_1 below the minimum
   loss map. */
void Calc_TQ_Loss(void)
{
    int add, t;

    Get_IP_Word_Y_Axis(CAL_AT(ldpm_n_100), n_eng);
    Get_IP_Word_X_Axis(CAL_AT(ldp_maf_cyl__tqfr), maf_cyl_stk);
    tqfr = ofs(Get_IP_Word_3D_Table(CAL_AT(ip_tqfr)));
    add = Sat_Add_S16(Sat_Add_S16(tqfr_add, tqfr_st), tq_dif_is_ad);
    tqfr_bas = Sat_Add_S16(tqfr, add);
    if (c_maf_cyl_stk_ref == 0) {
        t = Sat_Add_S16(tqfr_bas, tq_loss_add);
    } else {
        Get_IP_Word_X_Axis(CAL_AT(ldp_maf_cyl__tqfr), c_maf_cyl_stk_ref);
        tqfr_mec = ofs(Get_IP_Word_3D_Table(CAL_AT(ip_tqfr)));
        t = Sat_Add_S16(Sat_Add_S16(tqfr_mec, add), tq_loss_add);
    }
    tq_loss_req_clu = Interp_S16(tq_loss_req_clu, t,
                                 (unsigned)c_crlc_tq_loss_req_clu << 8);
    loss_2 = ofs(Get_IP_Word_3D_Table_DWord_XByte_YWord(IP_TQ_C672, n_eng, tco));
    _putbit(tq_loss_1 < loss_2, lv_act_cle_slv_ivvt, 15);
}

/* While cranking (lv_pl bit 9), tqfr_st steps by the map over tco_st: to
   0 when the step is above it, minus the step otherwise (as the assembly
   compares) */
void Calc_TQ_FR_St(void)
{
    int d;

    if (tqfr_st == 0 || !(lv_pl & BIT(9)))
        return;
    d = ofs(Get_IP_Word_2D_Table_DWord_YByte(IP_TQFR_ST_DEC, tco_st));
    if (d < tqfr_st)
        tqfr_st = 0;
    else
        tqfr_st = (int)((unsigned)tqfr_st - (unsigned)d);   /* wraps */
}

void Calc_TQFR_Add(void)
{
    tqfr_add = ofs(Get_IP_Word_3D_Table_DWord_XByte_YByte(IP_TQFR_ADD, tco, toil));
}
