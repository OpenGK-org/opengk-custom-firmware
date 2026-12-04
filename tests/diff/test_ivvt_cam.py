"""asw/ivvt/ivvt_cam.c against the assembly it replaced (ivvt_cam.a66).

Calc_IVVT_CamAd_Pos (far; ivvt_cam_3.c calls it with the record in R12).
p_ivvt_cam_m at a record at 0E200H (at 0CADAH in some runs, the first
cam's, whose +0 and +1FH are the inhibit byte and the adaptation counter) and p_ivvt_cam_s at one at 0E100H (at 0CBCAH in some runs, where the
integrator is written out); the record's pointers at 0E300H-0E306H, the
R12 record at 0E310H pointing at the reference, band and copy bytes
(0E320H-0E322H). state_ivvt 0-4 or random and the transition 1, 3, 5, 7,
0Ch, 0Eh or random (both as words), the last transition equal or not;
the mode 0, 1 or random; the start and steady counters around their
limits (the steady count's map constant in most runs); the positions,
the map's byte, the copy and the previous outputs around each other and
their hystereses; the integrator's byte 80h in some runs; the adaptation
index and counter around their limits; the coolant around the start
temperature; the flag words random; the edges: the offset near 7FFFH,
the reference near 0 and 0FFh with the map's byte 0 or 0FFh, the steady
limit 0FFh, the set point on the reference request's threshold.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "69e7151"     # last commit with the assembly version

PTR, REC, VAL = 0xE300, 0xE310, 0xE320


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def near(rng, x, d=0):
    return (rng.choice((x - d - 1, x - d, x - d + 1, x + d - 1, x + d, x + d + 1)) & 0xFF
            if rng.random() < 0.8 else rng.getrandbits(8))


def inputs(rng):
    c = {}
    M = 0xCADA if rng.random() < 0.3 else 0xE200
    S = 0xCBCA if rng.random() < 0.4 else 0xE100
    m = bytearray(rng.getrandbits(8) for _ in range(0x36))
    s = bytearray(rng.getrandbits(8) for _ in range(0x22))
    raw, ref = rng.getrandbits(8), rng.choice((1, 2, 0xFD, 0xFE, rng.getrandbits(8), rng.getrandbits(8)))
    hys, hysr, band, copy = (rng.getrandbits(rng.choice((3, 5, 8))) for _ in range(4))
    lim = rng.choice((0xFF, rng.getrandbits(2), rng.getrandbits(4), rng.getrandbits(8)))
    if rng.random() < 0.8:
        c[cal("id_sum_cam_ad_ivvt")] = b(lim) * 6
    m[0x02] = raw
    m[0x03] = rng.choice((0, 0, 1, 1, rng.getrandbits(8)))
    m[0x08:0x0A] = w(PTR)
    m[0x0A:0x0C] = w(PTR + 2)
    m[0x10:0x12] = w(PTR + 4)
    m[0x22:0x24] = w(0xE330)           # the copy flag
    m[0x0E:0x10] = w(rng.choice((0, hysr, -hysr, ref - raw, 0x7FFF, 0x7FF0, rng.getrandbits(16))))
    if rng.random() < 0.15:
        m[0x13] = 0x80
    m[0x15] = rng.choice((0, 1, rng.getrandbits(8)))
    m[0x16] = near(rng, raw, band)
    m[0x19] = near(rng, m[0x14], rng.getrandbits(3))
    m[0x1B] = near(rng, raw, rng.getrandbits(3))
    m[0x1A] = near(rng, raw, rng.getrandbits(3))
    m[0x1D] = rng.choice((0, 1, 2, 3, rng.getrandbits(8)))
    m[0x1F] = rng.choice((0, 0, 1, lim, lim + 1, lim - 1, 0xFF, 0xFE, rng.getrandbits(8))) & 0xFF
    m[0x20] = rng.choice((0, 1))
    m[0x21] = rng.choice((0, 0, 1, rng.getrandbits(8)))
    m[0x34:0x36] = w(rng.choice((1, 2, 0, rng.getrandbits(16))))
    tran = rng.choice((1, 3, 5, 5, 7, 12, 12, 14, rng.getrandbits(8)))
    m[0x1E] = rng.choice((tran, tran, rng.getrandbits(8))) & 0xFF
    maph = rng.choice((near(rng, ref, hysr), near(rng, ref, hysr), 0, 0xFF))
    mapb = near(rng, maph, copy)
    s[0x04] = near(rng, max(ref - hys, 0))
    idx = rng.choice((0x40, 0x41, 0x42, 0x43, 0xFF, 0xFE, rng.getrandbits(8)))
    tst = rng.getrandbits(8)
    sp = rng.getrandbits(8)
    c[cal("c_cam_ini_in")] = b(rng.choice((sp + hys, sp + hys + 1, rng.getrandbits(8))))
    inh = rng.choice((0, 0, 1))
    ctr = rng.choice((lim, lim + 1, lim + 2, 0, rng.getrandbits(8))) & 0xFF
    if M == 0xCADA:
        # the first cam's record: its +0 is the inhibit byte, +1FH the counter
        m[0x00] = inh
        m[0x1F] = ctr
    v = {M: bytes(m), S: bytes(s), ram("p_ivvt_cam_m"): w(M), ram("p_ivvt_cam_s"): w(S),
         PTR: w(rng.getrandbits(8) | maph << 8) + w(rng.getrandbits(8) | mapb << 8) + w(rng.getrandbits(16)), 0xE330: b(rng.choice((0, 1, rng.getrandbits(8)))),
         REC: w(VAL) + w(VAL + 1) + w(VAL + 2), VAL: bytes([ref, band, rng.choice((0, copy))]), "R12": REC,
         ram("state_ivvt"): w(rng.choice((0, 1, 2, 2, 3, 4, 4, 4, 0x104, rng.getrandbits(16)))),
         ram("state_ivvt_tran"): w(tran),
         ram("lv_cam_ad_avl_dc_ivvt"): b(rng.choice((0, 1, rng.getrandbits(8)))),
         ram("idx_cam_ad_ivvt"): b(idx), ram("tco_st"): b(tst),
         ram("tco"): b(rng.choice((tst, tst + 1, tst - 1, tst + 2, tst - 2, rng.getrandbits(8)))),
         ram("toil"): b(rng.getrandbits(8)),
         ram("ivvt_in_struct_sp_ivvt_cam_sp_ivvt"): b(sp)}
    for k in ("lv_cam_ad_di_ivvt", "lv_dc_rbm", "lv_diag_trip_avl_ivvt", "lv_cam_err", "lv_err_tps_det",
              "lv_cam_ad_avl_nvmy_ivvt"):
        v[ram(k)] = w(rng.getrandbits(16))
    c[cal("c_cam_hys_ad_ivvt")] = b(hys)
    c[cal("c_cam_hys_ref_ivvt")] = b(hysr)
    c[cal("c_tco_add_cam_ref_ivvt")] = b(rng.choice((0, 1, 2, rng.getrandbits(8))))
    c[cal("c_t_min_ref_req_ivvt")] = b(rng.choice((0, 1, rng.getrandbits(8))))
    for k in ("c_cam_grd_ad_max_ivvt", "c_cam_grd_ad_max_st_ivvt", "c_cam_raw_grd_max_ivvt"):
        c[cal(k)] = b(rng.choice((0, 1, 2, 4, rng.getrandbits(8))))
    if M != 0xCADA:
        v[ram("ivvt_in_1_struct_ivvt_lv_inh_ivvt")] = b(inh)
        v[ram("ivvt_in_1_struct_pos_ivvt_ctr_cam_ad_ivvt")] = b(ctr)
    v["cal"] = c
    return v


TESTS = [Case("Calc_IVVT_CamAd_Pos", inputs, returns=(), runs=8000)]
