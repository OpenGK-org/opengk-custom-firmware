"""asw/ivvt/ivvt_hold.c against the assembly it replaced (ivvt_hold.a66).

The intake cam's structures (0CADAH, 0CBCAH) and the callers' descriptors
(454CH, 4574H: set points and limits in calibration, set here); the
adaptations' flags, counters and states 0, 1 or random; the cam state
(+34H) 2, 3 or random, the controller words small or random, the 32-bit
step and current times equal, close or random; held (state_ivvt 2) and
the oil temperature and speed around their thresholds in most runs.
Targeted runs (the adaptation table at 4554H is 50 throughout): the hold
adaptation integrating and measuring at its time and cycle limits, the
PWM adaptation counting at its hysteresis edges.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "a7eaee6"     # last commit with the assembly version

M, S = 0xCADA, 0xCBCA


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def l(x):
    return (x & 0xFFFFFFFF).to_bytes(4, "little")


def flag(rng):
    return b(rng.choice((0, 0, 1, 1, rng.getrandbits(8))))


def small(rng):
    return w(rng.choice((0, 0, rng.randint(-20, 20), rng.randint(-300, 300), rng.getrandbits(16))))


def inputs(rng):
    toil, n32 = rng.getrandbits(8), rng.getrandbits(8)
    t1 = rng.getrandbits(32)
    t0 = rng.choice((t1, t1 - rng.randint(1, 5000), t1 + rng.randint(1, 5000), rng.getrandbits(32)))
    tnow = rng.getrandbits(16)
    v = {ram("p_ivvt_cam_m"): w(M), ram("p_ivvt_cam_s"): w(S),
         ram("state_ivvt"): w(rng.choice((2, 2, 2, rng.getrandbits(16)))),
         ram("toil"): b(rng.choice((toil, toil + 1, rng.getrandbits(8)))),
         ram("n_32"): b(rng.choice((n32, n32 - 1, rng.getrandbits(8)))),
         ram("t_dly_mes_ivvt"): w(tnow), ram("lv_act_cle_slv_ivvt"): w(rng.getrandbits(16)),
         M + 4: l(t1), M + 0xC6: l(t0), M + 0x14: b(rng.getrandbits(8)),
         M + 0x34: w(rng.choice((2, 3, 3, rng.getrandbits(16)))), M + 0x36: w(rng.choice((0, 0, rng.getrandbits(16)))),
         M + 0x38: small(rng), M + 0x3A: small(rng), M + 0x40: small(rng), M + 0x65: flag(rng),
         M + 0xAC: w(rng.choice((0, 1, rng.getrandbits(6), rng.getrandbits(16)))),
         M + 0xAE: w(rng.choice((tnow, tnow - rng.randint(0, 40), rng.getrandbits(16)))),
         M + 0xB0: w(rng.choice((tnow, tnow - rng.randint(0, 40), rng.getrandbits(16)))),
         M + 0xB2: small(rng), M + 0xB4: small(rng), M + 0xB6: small(rng), M + 0xB8: small(rng),
         M + 0xBA: flag(rng), M + 0xBB: flag(rng), M + 0xBC: b(rng.choice((0, 1, rng.getrandbits(4)))),
         M + 0xBD: flag(rng), M + 0xBE: flag(rng), M + 0xCA: small(rng), M + 0xCC: small(rng),
         M + 0xCE: flag(rng), M + 0xCF: b(rng.choice((0, 0xFE, 0xFF, rng.getrandbits(5)))),
         M + 0xD0: b(rng.getrandbits(8)), M + 0xD1: flag(rng), M + 0xD3: flag(rng), M + 0xE6: flag(rng),
         S + 4: b(rng.getrandbits(8)), S + 0x0C: flag(rng), S + 0x10: b(rng.getrandbits(6)),
         S + 0x11: b(rng.getrandbits(6)),
         "cal": {cal("c_toil_max_ivvthpwm_ad"): b(toil), cal("c_n_32_min_ivvthpwm_ad"): b(n32),
                 0x9012E: b(rng.getrandbits(8)), 0x90135: b(rng.getrandbits(8)), 0x9011C: b(rng.getrandbits(8)),
                 cal("c_cam_hys_rst_adh_ivvt"): b(rng.getrandbits(5)),
                 cal("c_cam_dif_int_adh_rest_ivvt"): w(rng.getrandbits(rng.choice((4, 9, 16)))),
                 cal("lc_ena_adh_rest_ivvt"): b(rng.choice((0, 1))),
                 cal("c_cam_hys_adh_ivvt"): b(rng.choice((0xFF, rng.getrandbits(6)))),
                 cal("c_cyc_max_adh_ivvt"): b(rng.getrandbits(6)),
                 cal("c_cam_hys_ad_ivvt"): b(rng.getrandbits(4))}}
    return v


def held(rng, v, flag_off):
    """enabled (the flag at flag_off set and the conditions met)"""
    v.update({ram("state_ivvt"): w(2), ram("toil"): b(0), M + flag_off: b(1)})


def hold(rng):
    v = inputs(rng)
    v["R12"] = 0x454C
    r = rng.random()
    if r < 0.3:
        # measuring: set point 200, limit 20 (difference 180), the cam
        # inside the hysteresis
        held(rng, v, 0xBE)
        tnow = int.from_bytes(v[ram("t_dly_mes_ivvt")], "little")
        v.update({S + 0x0C: b(1), S + 4: b(100), M + 0xE6: b(0), M + 0x36: w(0), M + 0x38: w(0), M + 0xBD: b(1),
                  M + 0x3A: w(rng.randint(-20, 20))})
        v["cal"].update({0x9012E: b(200), 0x90135: b(20), cal("c_cam_hys_adh_ivvt"): b(0xFF),
                         cal("c_cam_dif_int_adh_rest_ivvt"): w(0xFFFF), cal("c_cyc_max_adh_ivvt"): b(10)})
        if r < 0.15:
            # integrating: the time since the last step around 14h
            v.update({M + 0xBB: b(0), M + 0xB0: w(tnow - rng.choice((0x13, 0x14, 0x15)))})
            v["cal"][cal("lc_ena_adh_rest_ivvt")] = b(1)
        else:
            # measured: the cam near its set point (|d| 1-3), the cycles
            # around their limit (the table's 50 + 10)
            v.update({M + 0xBB: b(1), M + 0xBA: b(0), M + 0x14: b(100 + rng.choice((-3, -2, -1, 1, 2, 3))),
                      M + 0xB2: w(rng.randint(-20, 20)), M + 0xB4: w(rng.choice((0, 0, -1, 1, rng.getrandbits(16)))),
                      M + 0xAC: w(rng.choice((50, 59, 60, 61, 0xFFFF)))})
            # the result's offset table (4560H: 5 words at 98824H, 0 in
            # this calibration) random
            v["cal"][0x98824] = b"".join(w(rng.getrandbits(rng.choice((4, 16)))) for _ in range(5))
    return v


def hpwm(rng):
    v = inputs(rng)
    v["R12"] = 0x4574
    if rng.random() < 0.3:
        # counting: set point 200, limit 20, hysteresis 5; the cam around
        # 175 (set point - (limit + hysteresis))
        held(rng, v, 0xD3)
        v.update({M + 0xCE: b(1), M + 0x34: w(2), M + 0xBA: b(1), M + 0x65: b(rng.choice((0, 0, 1))),
                  M + 0x14: b(rng.choice((174, 175, 176, 196))), S + 4: b(rng.choice((100, 195, 196)))})
        v["cal"].update({0x9012E: b(200), 0x9011C: b(20), cal("c_cam_hys_ad_ivvt"): b(5)})
    return v


TESTS = [Case("Calc_IVVT_CamAd_Hold", hold, returns=(), runs=8000),
         Case("Calc_IVVT_HPWM_Adapt", hpwm, returns=(), runs=8000),
         Case("Set_IVVT_Cam_M_D0", hpwm, returns=(), runs=200),
         Case("IVVT_MesStep_a", hold, returns=(), runs=100),
         Case("IVVT_MesStep_b", hold, returns=(), runs=100)]
