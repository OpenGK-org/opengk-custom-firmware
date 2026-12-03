/*
 * KWP application handlers (sub-functions 6, 7 and 8): the tester's
 * output tests and adjustments. Each returns the negative response code
 * (0 accepted, 22h conditions not correct, 31h out of range, 79h wrong
 * length); id is the local identifier, d the first data byte. The output
 * tests need the tester (can_fd58 bit 9), most of them the engine at
 * standstill (lv_cdn_diag_maf_dif_ch_int bit 11) or idle (bit 14) and no
 * test of all outputs (state_out_req bit 0) running; an accepted request
 * sets lv_maf_trim bit 8. Replaces ti_maf.a66. Callers read only RL4
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

unsigned char KWP_App_Handler_0e4644(unsigned id, const unsigned char *d) __asm__("KWP_APP_HANDLER_0E4644");
unsigned char KWP_App_Handler_0e46bc(unsigned id, const unsigned char *d) __asm__("KWP_APP_HANDLER_0E46BC");
unsigned char KWP_App_Handler_0e4d00(unsigned id, const unsigned char *d) __asm__("KWP_APP_HANDLER_0E4D00");

void Reset_lv_conf_mis_59c(void) __asm__("RESET_LV_CONF_MIS_59C");
void Reset_lv_conf_mis_69a(void) __asm__("RESET_LV_CONF_MIS_69A");
void Calc_VS(void) __asm__("CALC_VS");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define OK 0x00
#define COND 0x22
#define RANGE 0x31
#define LEN 0x79
#define MSG_LEN ZS_U16(kwp_msg_len)
#define TESTER TST(can_fd58, 9)
#define STAND TST(lv_cdn_diag_maf_dif_ch_int, 11)
#define IDLE TST(lv_cdn_diag_maf_dif_ch_int, 14)
#define ALL_OUT TST(state_out_req, 0)

/* an output request: w.n follows d (a macro: _putbit's bit is a constant) */
#define OUT_REQ(w, n) do { \
        if (!TESTER || !STAND || ALL_OUT) \
            return COND; \
        if (*d) { \
            _putbit(1, lv_maf_trim, 8); \
            _putbit(1, w, n); \
        } else { \
            _putbit(0, w, n); \
        } \
        return OK; \
    } while (0)

/* an injection valve's inhibition (inh_iv_as bit) */
#define INH_REQ(bit) do { \
        if (!TESTER || !IDLE) \
            return COND; \
        if (*d == 0xFF) { \
            inh_iv_as |= (bit); \
            if (inh_iv_as != 0) { \
                _putbit(0, lv_asr_req, 3); \
                _putbit(1, lv_maf_trim, 8); \
                _putbit(1, lv_maf_trim, 9); \
            } \
        } else { \
            inh_iv_as &= ~(bit); \
            if (inh_iv_as == 0) \
                _putbit(0, lv_maf_trim, 9); \
        } \
        return OK; \
    } while (0)

unsigned char KWP_App_Handler_0e4644(unsigned id, const unsigned char *d)
{
    unsigned char c;

    if (MSG_LEN != 4)
        return LEN;
    if ((unsigned char)id != 0x95 && (unsigned char)id != 0x96)
        return RANGE;
    c = *d;
    if ((c & 0xFE) || !(c & 1))
        return RANGE;
    if (!TESTER || STAND)
        return COND;
    if ((unsigned char)id == 0x95)
        eol_state_diagcp = 1;
    else
        _putbit(1, lv_diag_trip_avl_ivvt, 9);
    return OK;
}

/* the paired valve tests (12h, 14h): state_out_req bit 4 until both off */
#define PAIR_REQ(mine, other) do { \
        if (!TESTER || !STAND || ALL_OUT) \
            return COND; \
        if (*d) { \
            _putbit(1, lv_maf_trim, 8); \
            _putbit(1, state_out_req, 4); \
            _putbit(1, lv_maf_trim, mine); \
        } else { \
            _putbit(0, lv_maf_trim, mine); \
            if (!TST(lv_maf_trim, other)) \
                _putbit(0, state_out_req, 4); \
        } \
        return OK; \
    } while (0)

static unsigned char outputs(unsigned char id, const unsigned char *d)
{
    switch (id) {
    case 0x10:
        if (!TST(lv_conf_mis, 6))
            return RANGE;
        OUT_REQ(state_out_req, 6);
    case 0x11:
        OUT_REQ(lv_maf_trim, 12);
    case 0x12:
        PAIR_REQ(14, 13);
    case 0x13:
        if (!TST(lv_conf_mis, 13))
            return RANGE;
        OUT_REQ(state_out_req, 2);
    case 0x14:
        PAIR_REQ(13, 14);
    case 0x15:
        if (!TST(lv_conf_mis, 8))
            return RANGE;
        OUT_REQ(state_out_req, 10);
    case 0x16:
        OUT_REQ(state_out_req, 9);
    case 0x1A:
        OUT_REQ(state_out_req, 3);
    case 0x1B:
        OUT_REQ(state_out_req, 1);
    case 0x1C:                                  /* all outputs */
        if (!TESTER || !STAND)
            return COND;
        if (*d) {
            _putbit(1, lv_maf_trim, 8);
            _putbit(1, state_out_req, 0);
        } else {
            _putbit(0, state_out_req, 0);
        }
        return OK;
    case 0x20:
        if (conf_cp == 0)
            return RANGE;
        OUT_REQ(state_out_req, 8);
    case 0x23:
        OUT_REQ(state_out_req, 7);
    case 0x24:
        OUT_REQ(state_out_req, 11);
    case 0x31:
        OUT_REQ(lv_maf_trim, 10);
    case 0x32:
        OUT_REQ(lv_maf_trim, 11);
    case 0x39:
        INH_REQ(0x01);
    case 0x3A:
        INH_REQ(0x08);
    case 0x3B:
        INH_REQ(0x02);
    case 0x3C:
        INH_REQ(0x04);
    default:
        return RANGE + 1;                       /* not an output test */
    }
}

unsigned char KWP_App_Handler_0e46bc(unsigned id, const unsigned char *d)
{
    unsigned char i = id, r;

    if (MSG_LEN != 4)
        return LEN;
    r = outputs(i, d);
    if (r != RANGE + 1)
        return r;
    switch (i) {
    case 0x70:                                  /* all injection times */
        if (!TESTER)
            return COND;
        _putbit(1, lv_asr_req, 3);
        r = *d;
        ti_as_0_ = r;
        ti_as_1_ = r;
        ti_as_2_ = r;
        ti_as_3_ = r;
        return OK;
    case 0x71:
    case 0x72:
    case 0x73:
    case 0x74:                                  /* one cylinder's */
        if (!TESTER)
            return COND;
        _putbit(1, lv_asr_req, 3);
        ((unsigned char *)0xF49EU)[i] = *d;      /* ti_as_0_.. */
        return OK;
    case 0x79:
        if (!TESTER)
            return COND;
        _putbit(1, lv_asr_req, 3);
        soi_as = *d;
        return OK;
    case 0x7A:
        if (!TESTER)
            return COND;
        _putbit(1, lv_asr_req, 3);
        _putbit(0, lv_maf_trim, 9);
        inh_iv_as = *d;
        ZS_U8(msk_inj_cyl_ok) = inh_iv_as | ZS_U8(imob_c286);
        return OK;
    case 0x8F:
        if (!TESTER)
            return COND;
        _putbit(1, lv_iga_dif_max_er, 14);
        ZS_U16(opg_sp_isa_ext_adj) = *d;
        return OK;
    case 0x90:                                  /* idle injection offset */
        if (TST(lv_conf_mis, 0))
            return RANGE;
        if (!TESTER || !IDLE || vs != 0 || tco <= c_tco_min_co_is
            || (lv_cam_err & 0x1085) || (lv_dur_igc_0_err & 0x600F))
            return COND;
        if (*d == 0) {
            ti_co_is = (int)((unsigned)ti_co_is - 4);
            if (ti_co_is < -0x200)
                ti_co_is = -0x200;
        } else {
            ti_co_is = (int)((unsigned)ti_co_is + 4);
            if (ti_co_is > 0x1FC)
                ti_co_is = 0x1FC;
        }
        return OK;
    case 0x91:                                  /* idle speed offset */
        if (!TESTER || !IDLE || tco <= c_tco_min_n_asa)
            return COND;
        if (*d == 0)
            n_sp_is_adj_asa = sub_r12_13_ret_r4(n_sp_is_adj_asa, 1);
        else
            n_sp_is_adj_asa = Sat_Add_U8(n_sp_is_adj_asa, 1);
        return OK;
    case 0xA0:
        if (!TESTER)
            return COND;
        if (*d == 0)
            ZS_U8(kwp_c360) = 0;
        else if (*d == 1)
            ZS_U8(kwp_c360) = 1;
        return OK;
    default:
        return RANGE;
    }
}

/* a reset or configuration request: d 0 does it, 1 does nothing */
#define DO_REQ(fn) do { \
        if (MSG_LEN != 4) \
            return LEN; \
        if (!TESTER) \
            return COND; \
        if (*d == 0) \
            fn; \
        else if (*d != 1) \
            return RANGE; \
        return OK; \
    } while (0)

unsigned char KWP_App_Handler_0e4d00(unsigned id, const unsigned char *d)
{
    switch ((unsigned char)id) {
    case 0x90:
        if (TST(lv_conf_mis, 0))
            return RANGE;
        if (MSG_LEN != 3)
            return LEN;
        if (!TESTER)
            return COND;
        ZS_U16(lv_ti_c97a) = ti_co_is;
        return OK;
    case 0x91:
        if (MSG_LEN != 3)
            return LEN;
        if (!TESTER || !IDLE || tco <= c_tco_min_n_asa)
            return COND;
        ZS_U8(kwp_f38f) = n_sp_is_adj_asa;
        return OK;
    case 0x40:
        DO_REQ(Reset_lv_conf_mis_69a());
    case 0x41:
        DO_REQ(Reset_lv_conf_mis_59c());
    case 0x42:
        if (MSG_LEN != 4)
            return LEN;
        if (!TESTER || c_conf_vs == 0)
            return COND;
        if (*d == 0) {
            conf_vs = 3;
            Calc_VS();
        } else if (*d != 1) {
            return RANGE;
        }
        return OK;
    default:
        return RANGE;
    }
}
