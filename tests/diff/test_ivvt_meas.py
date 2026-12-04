"""asw/ivvt/ivvt_meas.c against the assembly it replaced (ivvt_elec.a66 and ivvt_meas.a66).

p_ivvt_cam_m at a record at 0E200H and p_ivvt_cam_s at one at 0E100H;
the dispatcher's record (R12) at 0E300H pointing at the position, its
end, the target and the reference bytes and the time limit word
(0E310H-0E316H); +0DEH of the cam record points at 0E400H. state_ivvt 1,
2, 4 or random and state_trip_ivvt 5 or not (both as words), the
sub-state (+0E0H) 0-6 or random, the trip and inhibit bits either way;
the measured position (+14H) around the band (+4 of the other record)
and the position, target and end with their hystereses, the in-band time
(+14H) around 1770h and its limit map (constant in some runs), the integrals (+0D8H/+0DAH) around their limit, the
sub-state's time around the record's limit, the measured position at the
watched sub-state's edge in most runs.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "8220a52"     # last commit with the assembly version

M, S, REC, P, OUT = 0xE200, 0xE100, 0xE300, 0xE310, 0xE400


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def around(rng, x, d=0):
    return (rng.choice((x - d - 1, x - d, x - d + 1, x + d - 1, x + d, x + d + 1)) & 0xFF
            if rng.random() < 0.8 else rng.getrandbits(8))


def inputs(rng):
    m = bytearray(rng.getrandbits(8) for _ in range(0xF0))
    s = bytearray(rng.getrandbits(8) for _ in range(0x20))
    pos, ref, tgt, end = (rng.getrandbits(8) for _ in range(4))
    hys, hint, hend = rng.getrandbits(4), rng.getrandbits(4), rng.getrandbits(4)
    tmax, t0 = rng.getrandbits(rng.choice((4, 8, 16))), rng.getrandbits(16)
    now = (t0 + rng.choice((tmax - 1, tmax, tmax + 1, rng.randint(0, tmax), rng.randint(0, tmax),
                            rng.getrandbits(16)))) & 0xFFFF
    meas = max(pos - ref, 0)
    s[4] = around(rng, meas)
    s[0x0C] = rng.choice((0, 0, rng.getrandbits(8)))
    cyc = rng.getrandbits(rng.choice((8, 12)))
    s[0x14:0x16] = w(rng.choice((0x1770, 0x176F, 0, cyc, cyc - 1, rng.getrandbits(8), rng.getrandbits(16))))
    sub = rng.choice((0, 1, 2, 3, 4, 5, 6, rng.getrandbits(16)))
    which = rng.random()
    if sub in (1, 3) and which < 0.6:
        m[0x14] = around(rng, pos - hys) if pos >= hys else rng.getrandbits(8)
    elif sub == 2 and which < 0.6:
        m[0x14] = around(rng, min(tgt + hys, 0xFF))
    elif which < 0.3:
        m[0x14] = around(rng, s[4], hint)
    elif which < 0.55:
        m[0x14] = around(rng, pos, hys)
    elif which < 0.75:
        m[0x14] = around(rng, tgt, hys)
    else:
        m[0x14] = around(rng, max(pos - end, 0), hend)
    lim = rng.getrandbits(rng.choice((8, 16)))
    for k in (0xD8, 0xDA):
        m[k:k + 2] = w(rng.choice((lim, lim - 1, 0, rng.getrandbits(16))))
    m[0xDC:0xDE] = w(t0)
    m[0xDE:0xE0] = w(OUT)
    m[0xE0:0xE2] = w(sub)
    m[0xE4] = rng.choice((0, 1))
    m[0xE8] = rng.choice((0, 0, 0, 1))
    v = {M: bytes(m), S: bytes(s), ram("p_ivvt_cam_m"): w(M), ram("p_ivvt_cam_s"): w(S),
         REC: w(P) + w(P + 1) + w(P + 2) + w(P + 4) + w(P + 6),
         P: bytes([pos, end, tgt, 0]) + w(tmax) + b(ref), OUT: w(rng.getrandbits(16)), "R12": REC,
         ram("state_ivvt"): w(rng.choice((1, 2, 2, 2, 4, 4, 0x102, rng.getrandbits(16)))),
         ram("ivvt_in_1_struct_diag_mec_ivvt_state_trip_ivvt"): w(rng.choice((5, 5, 0x105, rng.getrandbits(16)))),
         ram("t_dly_mes_ivvt"): w(now), ram("t_seg_av"): w(rng.getrandbits(16)),
         ram("n_32"): b(rng.getrandbits(8)), ram("toil"): b(rng.getrandbits(8)),
         ram("lv_diag_trip_avl_ivvt"): w(rng.getrandbits(16)), ram("lv_cam_ad_di_ivvt"): w(rng.getrandbits(16)),
         "cal": {cal("c_cam_hys_ad_ivvt"): b(hys), cal("c_cam_hys_int_rst_diag_ivvt"): b(hint),
                 cal("c_cam_hys_end_act_ivvt"): b(hend), cal("c_cam_dif_int_max_diag_ivvt"): w(lim)}}
    if rng.random() < 0.5:
        # the in-band time's limit map constant (its value cyc above)
        v["cal"][cal("ip_cyc_min_adh_ivvt")] = w(cyc) * 16
    return v


TESTS = [Case("IVVT_CamMeas_Dispatch", inputs, returns=(), runs=8000)]
