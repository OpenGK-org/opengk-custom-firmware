/*
 * OBD system flags from the fault memory (obd_sf bits 8, 10-15, the MIL
 * output state_out_fault/diag bit 12), the low-priority event queue
 * entries 2CH and 2EH, the crankshaft oscillation misfire detection
 * (drv0_er_sum_osc against its per-segment threshold, lv_carb_err bits
 * 9/10) and the roughness adaptation state and memory (bits 11-14).
 * Replaces osc.a66. Calc_ER_Adapt_Precond and Check_ER_Adapt_State return
 * in USR0 (_Bool). drv0_er is a 32-bit value (drv0_er, er_drv0_carry)
 * whose sign change since the last call (g_ca02/g_ca04) restarts the sum.
 * Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void OBD_Set_SysFlags(void) __asm__("OBD_SET_SYSFLAGS");
void Log_Event_f62d_b(void) __asm__("LOG_EVENT_F62D_B");
void Calc_Drv0_Er_Osc(void) __asm__("CALC_DRV0_ER_OSC");
void Calc_ER_Adapt_Mem(void) __asm__("CALC_ER_ADAPT_MEM");
void Calc_ER_Adapt_State(void) __asm__("CALC_ER_ADAPT_STATE");
void Log_Event_f96c(void) __asm__("LOG_EVENT_F96C");
void ClrBits_lv_carb_err_0ba(void) __asm__("CLRBITS_LV_CARB_ERR_0BA");
_Bool Calc_ER_Adapt_Precond(void) __asm__("CALC_ER_ADAPT_PRECOND");
_Bool Check_ER_Adapt_State(void) __asm__("CHECK_ER_ADAPT_STATE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define carb lv_carb_err
#define FF(i) (*(unsigned char *)(0xC3DBU + (i)))                  /* the fault memory list */
#define REC(idx, k) (*(unsigned char *)(0xD0D0U + 14U * (idx) + (k)))  /* the DTC records */
#define TAB(idx, k) (0x5230U + 22U * (idx) + (k))                    /* the DTC table, DPP1 */
#define THD(seg) (*(unsigned *)(0xC9F8U + 2U * (seg)))               /* per-segment thresholds */
#define tcu ZS_U8(can_tcu_obd_status)

/* the MIL output (state_out_fault/diag bit 12) */
static void mil(int on)
{
    _putbit(on, state_out_fault, 12);
    if (!TST(state_out_req, 6))
        _putbit(on, state_out_diag, 12);
}

void OBD_Set_SysFlags(void)
{
    unsigned char acc = 0;
    int i;

    _putbit(0, carb, 7);
    _putbit(0, carb, 8);
    _putbit(1, obd_sf, 11);
    for (i = fmy_f_anz - 1; i >= 0; i--) {
        unsigned char idx = FF(i);

        dtc_status_work = REC(idx, 0);
        if (TST(dtc_status_work, 6)) {
            if (TST(dtc_status_work, 4))
                _putbit(1, carb, 7);
            else
                _putbit(1, carb, 8);
        }
        if (**(unsigned char **)TAB(idx, 0x12) != 0)
            continue;
        if (TST(lv_conf_mis, 4))
            acc |= REC(idx, 0x0A);
        else if (TST(dtc_status_work, 6))
            acc = 1;
        if (*(const unsigned char *)TAB(idx, -2) != 0)
            _putbit(0, obd_sf, 11);
    }
    if (!TST(lv_conf_mis, 6))
        return;

    if (TST(lv_conf_mis, 4))
        _putbit((acc & 8) || TST(obd_sf, 3) || (tcu & 8) || TST(lv_er_carb_b4, 4), obd_sf, 8);
    else
        _putbit(0, obd_sf, 8);
    _putbit(0, obd_sf, 14);
    if (!TST(can_fd58, 9)) {
        mil(0);
        _putbit(0, obd_sf, 12);
    } else if (TST(lv_cdn_diag_maf_dif_ch_int, 11)) {
        mil(1);
        _putbit(1, obd_sf, 14);
        _putbit(1, obd_sf, 12);
    } else {
        _putbit(0, obd_sf, 12);
        if (!TST(lv_conf_mis, 4)) {
            if (acc != 0 || (tcu & 8)) {
                mil(1);
                _putbit(1, obd_sf, 14);
            } else {
                mil(0);
            }
        } else if (TST(obd_sf, 3) || (tcu & 0x10)) {
            /* blinking */
            mil(!TST(state_out_fault, 12));
            _putbit(1, obd_sf, 14);
            _putbit(1, obd_sf, 15);
        } else {
            _putbit(0, obd_sf, 15);
            if ((acc & 8) || (tcu & 8) || TST(lv_er_carb_b4, 4)) {
                mil(1);
                _putbit(1, obd_sf, 14);
            } else {
                mil(0);
            }
        }
    }
    _putbit(1, obd_sf, 10);
}

/* an event into the low-priority queue (32 entries at 0F66EH); a full
   queue drops its oldest and says so (sched_flags bit 3) */
static void enqueue(unsigned char ev)
{
    ((unsigned char *)0xF66EU)[ZS_U8(tq_lo_wr)] = ev;
    ZS_U8(tq_lo_wr) = (ZS_U8(tq_lo_wr) + 1) & 0x1F;
    if (ZS_U8(tq_lo_wr) == ZS_U8(tq_lo_rd)) {
        _putbit(1, sched_flags, 3);
        ZS_U8(tq_lo_rd) = (ZS_U8(tq_lo_rd) + 1) & 0x1F;
    }
}

void Log_Event_f62d_b(void)
{
    enqueue(0x2C);
    ZS_U16(g_f968) = 5;
}

void Log_Event_f96c(void)
{
    ZS_U16(g_f96c) = 1;
    enqueue(0x2E);
}

/* |drv0_er|, limited to 16 bits */
static unsigned abs_er(void)
{
    unsigned long v = (unsigned long)ZS_U16(er_drv0_carry) << 16 | ZS_U16(drv0_er);

    if ((long)v < 0)
        v = -v;
    return Sel_Ovf_U16((unsigned)v, (unsigned)(v >> 16));
}

void Calc_Drv0_Er_Osc(void)
{
    unsigned char seg = 1U << (seg_nr_er & 15);

    if (TST(lv_cdn_diag_maf_dif_ch_int, 11))
        return;

    /* a misfire on an active cylinder opens the window */
    if (!(iv_off_er & seg) && (mis_state_er & seg)) {
        _putbit(1, carb, 10);
        crk_mis_seg_max_osc = c_crk_mis_seg_max_osc;
    } else if (TST(carb, 10)) {
        if (crk_mis_seg_max_osc != 0)
            crk_mis_seg_max_osc--;
        else
            _putbit(0, carb, 10);
    }

    if (n_32 >= c_crk_n_max_osc || TST(lv_cam_err, 8) || TST(lv_cam_err, 7) ||
        crk_vs_n_ratio_osc <= c_crk_vs_n_ratio_osc) {
        drv0_er_sum_osc = 0;
        THD(seg_nr_er) = 0xFFFF;
        drv0_er_thd_osc_sam = 0xFFFF;
        crk_seg_sum_frq_osc = 0;
    } else {
        if ((ZS_U16(er_drv0_carry) ^ ZS_U16(g_ca04)) & 0x8000) {
            Get_IP_Byte_Y_Axis(CAL_AT(ldp_n_32_crk_seg_min_frq_osc), n_32);
            crk_seg_sum_frq_osc = Get_IP_Byte_2D_Table(CAL_AT(ip_crk_seg_min_frq_osc__n_32));
            drv0_er_sum_osc = abs_er();
        } else {
            if (crk_seg_sum_frq_osc != 0)
                crk_seg_sum_frq_osc--;
            drv0_er_sum_osc = Sat_Add_U16_FFFF(drv0_er_sum_osc, abs_er());
        }
        drv0_er_thd_osc_sam = THD(seg_nr_er);
        if (crk_seg_sum_frq_osc != 0 && drv0_er_sum_osc > drv0_er_thd_osc_sam && TST(carb, 10)) {
            _putbit(1, carb, 9);
            ZS_U8(g_c27d) = c_crk_seg_act_osc;
        }
        Get_IP_Byte_Y_Axis(CAL_AT(ldp_n_32_drv0_er_thd_osc), n_32);
        Get_IP_Word_X_Axis(CAL_AT(ldp_maf_drv0_er_thd_osc), maf_word);
        THD(seg_nr_er) = Get_IP_Word_3D_Table(CAL_AT(ip_drv0_er_thd_osc__n_32__maf));
    }
    if (TST(carb, 9)) {
        if (ZS_U8(g_c27d) != 0)
            ZS_U8(g_c27d)--;
        else
            _putbit(0, carb, 9);
    }
    ZS_U16(g_ca02) = ZS_U16(drv0_er);
    ZS_U16(g_ca04) = ZS_U16(er_drv0_carry);
}

void Calc_ER_Adapt_Mem(void)
{
    _putbit(Calc_ER_Adapt_Precond(), carb, 11);
    _putbit(Check_ER_Adapt_State(), carb, 12);
    iga_er_ad_mem = iga_er_ad_clc;
    lamb_er_ad_mem = lamb_er_ad_clc;
    if (!TST(carb, 12)) {
        _putbit(0, carb, 13);
        _putbit(0, carb, 14);
        _putbit(0, carb, 11);
    }
    if (!TST(carb, 12) && !TST(carb, 13) && !TST(carb, 14))
        ZS_U16(g_f96c) = 0;
}

/* the adaptation state from the catalyst heating (lv_lam_fd2c bit 15,
   lv_ch bit 4) and the precondition; a change clears the memory */
void Calc_ER_Adapt_State(void)
{
    int heat, ch;

    ZS_U16(g_f96c) = 1;
    er_ad_state_lst = er_ad_state;
    _putbit(1, carb, 12);
    _putbit(Calc_ER_Adapt_Precond(), carb, 11);
    heat = TST(lv_lam_fd2c, 15);
    ch = TST(lv_ch, 4);
    if (!heat && !ch) {
        er_ad_state = TST(carb, 11) ? 3 : 0;
        _putbit(0, carb, 13);
        _putbit(TST(carb, 11), carb, 14);
    } else if (heat) {
        er_ad_state = ch ? 2 : 1;
        _putbit(1, carb, 13);
        _putbit(ch, carb, 14);
    }
    if (er_ad_state_lst != er_ad_state) {
        iga_er_ad_mem = 0;
        lamb_er_ad_mem = 0;
    }
}

void ClrBits_lv_carb_err_0ba(void)
{
    _putbit(0, carb, 12);
    _putbit(0, carb, 11);
    _putbit(0, carb, 13);
    _putbit(0, carb, 14);
}
