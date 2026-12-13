/*
 * KWP application handlers for SID 30h, by the ISO 14230-3 control
 * parameter: 06 executeControlOption (KWP_IO_Execute_Option: 95h the
 * purge diagnosis's end-of-line test, 96h the IVVT diagnosis), 07
 * shortTermAdjustment (KWP_IO_Short_Term_Adj: the output tests 10h-3Ch,
 * the injection and idle adjustments) and 08 longTermAdjustment
 * (KWP_IO_Long_Term_Adj: the idle offsets 90h/91h, the TCU, TCS and
 * vehicle speed coding resets 40h-42h). Each returns the negative response code
 * (0 accepted, 22h conditions not correct, 31h out of range, 79h wrong
 * length); id is the local identifier, d the first data byte. The output
 * tests need the ignition on (lv_ecu_stat bit 9), most of them the engine at
 * standstill (lv_cdn_diag_maf_dif_ch_int bit 11) or idle (bit 14) and no
 * main relay test (state_out_req bit 0) running; an accepted request
 * sets lv_maf_trim bit 8. Replaces ti_maf.a66. Callers read only RL4
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "kwp_ids.h"
#include "cal.h"
#include "rt.h"
#include "asw/comm/comm.h"
#include "asw/tcu/tcu.h"
#include "asw/ti/ti.h"
#include "asw/tps/tps.h"
#include "bits.h"

#define OK 0x00                              /* a positive response */
#define COND KWP_NRC_CONDITIONS_NOT_CORRECT
#define RANGE KWP_NRC_REQUEST_OUT_OF_RANGE
#define LEN KWP_NRC_WRONG_LENGTH
#define MSG_LEN ZS_U16(kwp_msg_len)
#define IGN FLAG(lv_igk)
#define STAND FLAG(lv_es)
#define IDLE FLAG(lv_is)
#define MAIN_RLY TST(state_out_req, 0)           /* the main relay test (1Ch) */

/* an output request: w.n follows d (a macro: _putbit's bit is a constant) */
#define OUT_REQ(w, n) do { \
        if (!IGN || !STAND || MAIN_RLY) \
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
        if (!IGN || !IDLE) \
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

unsigned char KWP_IO_Execute_Option(unsigned id, const unsigned char *d)
{
    unsigned char c;

    if (MSG_LEN != 4)
        return LEN;
    if ((unsigned char)id != 0x95 && (unsigned char)id != 0x96)
        return RANGE;
    c = *d;
    if ((c & 0xFE) || !(c & 1))
        return RANGE;
    if (!IGN || STAND)
        return COND;
    if ((unsigned char)id == 0x95)
        eol_state_diagcp = 1;
    else
        PUTFLAG(1, lv_ivvt_diag_ext_adj);
    return OK;
}

/* the paired valve tests (12h, 14h): state_out_req bit 4 until both off */
#define PAIR_REQ(mine, other) do { \
        if (!IGN || !STAND || MAIN_RLY) \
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
        if (!FLAG(conf_mil_on))
            return RANGE;
        OUT_REQ(state_out_req, 6);
    case 0x11:
        OUT_REQ(lv_maf_trim, 12);
    case 0x12:
        PAIR_REQ(14, 13);
    case 0x13:
        if (!FLAG(lv_conf_acc))
            return RANGE;
        OUT_REQ(state_out_req, 2);
    case 0x14:
        PAIR_REQ(13, 14);
    case 0x15:
        if (!FLAG(lv_conf_imob))
            return RANGE;
        OUT_REQ(state_out_req, 10);
    case 0x16:
        OUT_REQ(state_out_req, 9);
    case 0x1A:
        OUT_REQ(state_out_req, 3);
    case 0x1B:
        OUT_REQ(state_out_req, 1);
    case 0x1C:                                  /* the main relay */
        if (!IGN || !STAND)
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

unsigned char KWP_IO_Short_Term_Adj(unsigned id, const unsigned char *d)
{
    unsigned char i = id, r;

    if (MSG_LEN != 4)
        return LEN;
    r = outputs(i, d);
    if (r != RANGE + 1)
        return r;
    switch (i) {
    case 0x70:                                  /* all injection times */
        if (!IGN)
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
        if (!IGN)
            return COND;
        _putbit(1, lv_asr_req, 3);
        ((unsigned char *)(ti_as_0___addr - 0x71U))[i] = *d;      /* ti_as_0_.. by the id */
        return OK;
    case 0x79:
        if (!IGN)
            return COND;
        _putbit(1, lv_asr_req, 3);
        soi_as = *d;
        return OK;
    case 0x7A:
        if (!IGN)
            return COND;
        _putbit(1, lv_asr_req, 3);
        _putbit(0, lv_maf_trim, 9);
        inh_iv_as = *d;
        ZS_U8(msk_inj_cyl_ok) = inh_iv_as | ZS_U8(imob_inj_cut);
        return OK;
    case 0x8F:
        if (!IGN)
            return COND;
        PUTFLAG(1, lv_opg_sp_isa_ext_adj);
        ZS_U16(opg_sp_isa_ext_adj) = *d;
        return OK;
    case 0x90:                                  /* idle injection offset */
        if (FLAG(conf_lam_fitted))
            return RANGE;
        if (!IGN || !IDLE || vs != 0 || tco <= c_tco_min_co_is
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
        if (!IGN || !IDLE || tco <= c_tco_min_n_asa)
            return COND;
        if (*d == 0)
            n_sp_is_adj_asa = Sat_Sub_U8(n_sp_is_adj_asa, 1);
        else
            n_sp_is_adj_asa = Sat_Add_U8(n_sp_is_adj_asa, 1);
        return OK;
    case 0xA0:
        if (!IGN)
            return COND;
        if (*d == 0)
            ZS_U8(kwp_dtc_mem_sel) = 0;
        else if (*d == 1)
            ZS_U8(kwp_dtc_mem_sel) = 1;
        return OK;
    default:
        return RANGE;
    }
}

/* a reset or configuration request: d 0 does it, 1 does nothing */
#define DO_REQ(fn) do { \
        if (MSG_LEN != 4) \
            return LEN; \
        if (!IGN) \
            return COND; \
        if (*d == 0) \
            fn; \
        else if (*d != 1) \
            return RANGE; \
        return OK; \
    } while (0)

unsigned char KWP_IO_Long_Term_Adj(unsigned id, const unsigned char *d)
{
    switch ((unsigned char)id) {
    case 0x90:
        if (FLAG(conf_lam_fitted))
            return RANGE;
        if (MSG_LEN != 3)
            return LEN;
        if (!IGN)
            return COND;
        ZS_U16(ti_co_is_save) = ti_co_is;
        return OK;
    case 0x91:
        if (MSG_LEN != 3)
            return LEN;
        if (!IGN || !IDLE || tco <= c_tco_min_n_asa)
            return COND;
        ZS_U8(n_sp_is_adj_asa_save) = n_sp_is_adj_asa;
        return OK;
    case 0x40:
        DO_REQ(Reset_Conf_TCU());
    case 0x41:
        DO_REQ(Reset_Conf_TCS());
    case 0x42:
        if (MSG_LEN != 4)
            return LEN;
        if (!IGN || c_conf_vs == 0)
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
