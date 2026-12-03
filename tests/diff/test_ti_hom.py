"""asw/ti/ti_hom.c against the assembly it replaced (ti_hom.a66).

The gates (catalyst-heating bit 11, the start lv_pl bit 4, the A/C,
after-start, catalyst-heating, roughness, idle and full-load flags, the
injection pattern mostly 0) random; the correction limits c_ti_cop_cor
and c_ti_vs_max_cor on and next to each other; the injection time
against c_ti_min and ti_as_min; cam error mostly 0, the speed against
c_eoi_n_max; seg_nr 0-3 (it indexes the four cylinders' words at 0FA1AH).
The routines called on the way, and EngOut_Scheduler (trap 67H), run as
they are on random RAM; the scheduler's inj_ic_cyl0..3 are even 0-18, as
the firmware keeps them (byte offsets into its ten-word jump tables at
0A2526H; anything else jumps off into data). The scheduler reads timers
T0 and T1, which count the instructions the call took to get to the trap:
T0 is stopped (T01CON 0) at a random value; T1 keeps counting in the
simulator all the same (compiler issue 40), so the scheduler's register
bank (0FC16H..0FC35H), where its T1 readings and the times it derives
from them land, is left out. What the C hands it (soi, eoi, ti_hom_bas_1,
...) is compared as RAM.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "e68e3a2"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def word(rng):
    return rng.choice((0, 1, 0x7FFF, 0x8000, 0xFFFF, rng.getrandbits(8), rng.getrandbits(12), rng.getrandbits(16)))


def inputs(rng):
    cop = rng.getrandbits(12)
    tmin = rng.getrandbits(12)
    n32 = rng.getrandbits(8)
    v = {ram("tco"): b(rng.getrandbits(8)), ram("tco_st"): b(rng.getrandbits(8)), ram("n_32"): b(n32),
         ram("vb"): b(rng.getrandbits(8)), ram("seg_nr"): b(rng.randrange(4)),
         0xFA1A: b"".join(w(rng.choice((0xBFFF, 0xC000, rng.getrandbits(16)))) for _ in range(4)),
         ram("cycnr_st_ast"): w(rng.choice((0xFFFF, 0xFFFE, rng.getrandbits(16)))),
         ram("msk_inj_cyl_ok"): b(rng.choice((0, 0, 0, rng.getrandbits(8)))),
         ram("lv_inj_pattern"): w(rng.choice((0, 0, rng.getrandbits(16)))),
         ram("cam_err_lih"): b(rng.choice((0, 0, 0, rng.getrandbits(8)))),
         ram("t_max_rest"): w(rng.choice((0, rng.getrandbits(16)))),
         ram("pwl_dly_ctr"): b(rng.choice((0, 1, rng.getrandbits(8)))),
         ram("ti1"): w(rng.choice((tmin, rng.getrandbits(16)))),
         ram("ti_as_min_base"): w(rng.getrandbits(16)),
         ram("soi_as"): b(rng.getrandbits(8)), ram("soi_cam_cor"): b(rng.getrandbits(8)),
         ram("ivvt_in_1_struct_pos_ivvt_cam"): b(rng.getrandbits(8)),
         "cal": {cal("c_ti_cop_cor"): w(cop),
                 cal("c_ti_vs_max_cor"): w(rng.choice((cop, cop - 1, cop + 1, rng.getrandbits(12)))),
                 cal("c_ti_min"): w(tmin), cal("c_eoi_n_max"): b(rng.choice((n32, n32 - 1, rng.getrandbits(8)))),
                 cal("c_tco_max_tipr_seq"): b(rng.getrandbits(8)), cal("c_tipr_end"): b(rng.choice((0, 1))),
                 cal("c_soi_cam_diag"): b(rng.getrandbits(8)), cal("c_cam_ini_in"): b(rng.getrandbits(8))}}
    v[0xFF50] = w(0)                            # T01CON, through the bus
    v["T0"] = rng.getrandbits(16)
    for n in ("inj_ic_cyl0", "inj_ic_cyl1", "inj_ic_cyl2", "inj_ic_cyl3"):
        v[ram(n)] = b(2 * rng.randrange(10))
    for n in ("tib", "wf_sync_fac0", "wf_sync_fac1", "ti_ch", "ti_er_ad", "ti_fac_mis", "ti_co_is", "n_C93C",
              "lam_bank_1_lam_up_ti_ad_add_mmv_rel", "ti_add_ad_cp_1", "ti_add_ad_diagcp", "ti_add_wf",
              "ti_add_wf_vo", "ti_fl", "ti_cop", "ti_cast", "ti_wup", "ti_rfu", "ti_mv_add"):
        v[ram(n)] = w(word(rng))
    for n in ("lv_cdn_diag_maf_dif_ch_int", "lv_pl", "lv_act_aj", "lv_ast", "lv_ch", "lv_carb_err",
              "lv_iga_dif_max_er", "lv_n_max_isa_err", "lv_dc_rbm", "lv_conf_mis", "lv_maf_trim", "lv_ct"):
        v[ram(n)] = w(rng.getrandbits(16))
    if rng.random() < 0.8:
        v[ram("lv_cdn_diag_maf_dif_ch_int")] = w(int.from_bytes(v[ram("lv_cdn_diag_maf_dif_ch_int")], "little")
                                                 & ~0x800)
    return v


TESTS = [Case("Calc_TI_Inj_SOI_EOI", inputs, returns=(), runs=8000, ram_mask=[(0xFC16, 0xFC36)]),
         Case("Calc_TI_Hom_Base", inputs, returns=(), runs=300),
         Case("Calc_AST_Enrich", inputs, returns=(), runs=1000),
         Case("Calc_TI_Pos_WallFilm", inputs, returns=(), runs=1000),
         Case("Calc_TI_ADD_DLY_VB", inputs, returns=(), runs=500)]
