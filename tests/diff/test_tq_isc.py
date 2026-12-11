"""asw/tq/tq_isc.c against the assembly it replaced (tq_isc.a66).

The three state machines in every state (and past them); the controller's
flags (lv_dc_rbm), standstill, idle, part load and the gear bit random;
the inhibit switches mostly off; the I term and its accumulator near the
calibrated limits (set in calibration, in a fifth of the runs
the wrong way round) and the passive value, the P-D
term, the ramps and the speed gradients from 0 to saturating. The tables
are the calibration's. Targeted: the P-D term's activation at its minimum
(its factor 0), the reserve's tolerance used up.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "bb7f3f5"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def sword(rng):
    return rng.choice((0, 1, -1, 2, -2, 0x7FFF, -0x8000, rng.randint(-300, 300), rng.getrandbits(16)))


def inputs(rng):
    tol, bol, pas, pacc = (rng.randint(-2000, 2000) for _ in range(4))
    if rng.random() < 0.8:
        tol, bol = max(tol, bol), min(tol, bol)
    lims = (tol, bol, pas, pacc)
    near = lambda: rng.choice(lims) + rng.randint(-2, 2)   # noqa: E731
    sw = lambda: b(0 if rng.random() < 0.85 else 1)         # noqa: E731
    v = {ram("state_p_d_isc"): b(rng.choice((0, 1, 2, 3, rng.getrandbits(8)))),
         ram("state_i_isc"): b(rng.choice((0, 1, 2, 3, 4, rng.getrandbits(8)))),
         ram("state_req_isc"): b(rng.choice((0, 1, 2, 3, 4, rng.getrandbits(8)))),
         ram("lv_dc_rbm"): w(rng.getrandbits(16)), ram("lv_cdn_diag_maf_dif_ch_int"): w(rng.getrandbits(16)),
         ram("lv_ch"): w(rng.getrandbits(16)), ram("lv_pl"): w(rng.getrandbits(16)),
         ram("state_out_fault"): w(rng.getrandbits(16)),
         ram("tq_dif_i_is"): w(rng.choice((near(), sword(rng)))),
         ram("st_tqi_dif_i_is"): w(rng.choice((near(), sword(rng)))),
         ram("st_tqi_dif_i_is_lo"): w(rng.getrandbits(16)), ram("tqi_dif_i_is"): w(near()),
         ram("tq_dif_i_tgt_is"): w(near()), ram("tq_dif_i_lim_is"): w(near()),
         ram("tq_add_i_ramp"): w(sword(rng)), ram("tq_add_p_d_ramp"): w(sword(rng)),
         ram("tq_dif_p_d_is"): w(sword(rng)), ram("n_grd_fil_isc"): w(sword(rng)),
         ram("n_grd"): b(rng.choice((0, 1, 0xFF, 0x7F, 0x80, rng.getrandbits(8)))),
         ram("n_dif_cor"): w(sword(rng)), ram("gr_mt"): b(rng.getrandbits(3)),
         ram("tco"): b(rng.getrandbits(8)), ram("t_ast"): w(rng.getrandbits(16)),
         ram("tq_add_ch"): w(sword(rng)), ram("st_isc_req"): w(sword(rng)),
         ram("n_grd_fil_isc_act_ast"): b(rng.choice((0, 1, 0xFF, rng.getrandbits(8)))),
         ram("n_sp_is"): w(rng.getrandbits(16)), ram("n_C93C"): w(rng.getrandbits(16)),
         ram("t_dly_isc_act_pu"): w(rng.choice((0, 1, 2, rng.getrandbits(16)))),
         ram("vs"): b(rng.choice((0, rng.getrandbits(8)))), ram("n_dif"): w(sword(rng)),
         ram("tq_add_is_bol"): w(sword(rng)), ram("tqi_req_tra"): w(rng.getrandbits(16)),
         ram("tqi_add_max_tol"): w(sword(rng)),
         "cal": {cal("c_tq_tol_i_is"): w(tol), cal("c_tq_tol_i_dt_is"): w(tol),
                 cal("c_tq_bol_i_is"): w(bol), cal("c_tq_bol_i_dt_is"): w(bol),
                 cal("c_tq_pas_i_is"): w(pas), cal("c_tq_pas_i_acc_is"): w(pacc),
                 cal("c_t_ramp_lim_i_is"): w(rng.randint(1, 50)), cal("c_t_ramp_lim_i_dt_is"): w(rng.randint(1, 50)),
                 cal("c_t_ramp_lim_p_d_is"): w(rng.randint(1, 50)),
                 cal("c_t_ramp_lim_p_d_dt_is"): w(rng.randint(1, 50)),
                 cal("c_tq_min_p_d_act"): w(sword(rng)), cal("c_tq_dif_add_is_tol"): w(rng.randint(-10, 2000)),
                 cal("c_t_dly_isc_act_pu"): w(rng.choice((0, 1, rng.getrandbits(8)))),
                 cal("c_n_dif_isc_act_ast"): w(sword(rng)),
                 cal("c_crlc_n_grd"): w(rng.getrandbits(16)),
                 cal("c_crlc_n_grd_fil_isc_act_ast"): w(rng.getrandbits(16)),
                 cal("c_tq_add_is_bol_crlc"): b(rng.getrandbits(8)),
                 cal("lc_isc_act_cdn_swi"): b(rng.choice((0, 1, 1))), cal("lc_isc_act_ast_cdn_swi"): sw(),
                 cal("lc_isc_inh"): sw(), cal("lc_tq_dif_p_d_inh_as"): sw(), cal("lc_tq_dif_i_inh_as"): sw(),
                 cal("lc_tq_add_i_inh_as"): sw(), cal("lc_tq_p_d_slow_inh_as"): sw(),
                 cal("lc_n_grd_fil_p_d_inh_as"): b(rng.getrandbits(1)),
                 cal("lc_n_grd_fil_i_inh_as"): b(rng.getrandbits(1))}}
    r = rng.random()
    if r < 0.15:
        # the P-D term's activation exactly at its minimum: factor 0
        v["cal"].update({cal("id_fac_p_d_dt_is"): w(0), cal("c_tq_min_p_d_act"): w(rng.choice((0, 0, -1, 1)))})
        v[ram("tq_dif_p_d_is")] = w(rng.choice((0, 1, 5)))
        # active (idle, the request switch off), in a gear, bit 9 clear
        v.update({ram("state_p_d_isc"): b(1), ram("lv_cdn_diag_maf_dif_ch_int"): w(0x4000),
                  ram("lv_ch"): w(0x40), ram("lv_dc_rbm"): w(rng.getrandbits(16) & ~0x200)})
        v["cal"].update({cal("lc_isc_act_cdn_swi"): b(0), cal("lc_isc_inh"): b(0),
                         cal("lc_tq_dif_p_d_inh_as"): b(0)})
    elif r < 0.3:
        # the reserve's tolerance exactly used up (the sum saturating)
        v.update({ram("tqi_req_tra"): w(0x7FFF), ram("tqi_add_max_tol"): w(rng.choice((0x7FFF, 0x7FFE))),
                  ram("tq_add_is_bol"): w(-0x8000)})
        v["cal"][cal("c_tq_dif_add_is_tol")] = w(rng.randint(-10, 10))
    return v


TESTS = [Case("Calc_TQ_DIF_P_D_IS", inputs, returns=(), runs=6000),
         Case("Calc_TQ_DIF_I_IS", inputs, returns=(), runs=8000),
         Case("Calc_ISC_StateReq", inputs, returns=(), runs=4000),
         Case("Calc_TQ_Add_IS_Pred", inputs, returns=(), runs=4000),
         Case("Init_ISC_State", inputs, returns=(), runs=300),
         Case("ClrBits_lv_dc_rbm_5d0", inputs, returns=(), runs=100)]
