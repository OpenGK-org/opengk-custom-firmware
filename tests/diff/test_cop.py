"""asw/cop.c against the assembly it replaced (cop.a66).

Component protection: the flag word lv_iga_dif_max_er (bits 11-13) and
lv_pl bits 0/2/4 drawn so every state runs; speed, air mass, coolant and
ignition around their limits (the limits set in calibration). The ECU
self-diagnosis: the calibration's identification bytes (90008H) equal to
the program's (0A0056H) or one of them changed, and the byte at 0A004CH
A8h or not. The NVM block (nvm_blk_off/f892) in RAM at 0D400H for
Set_Conf_VS's conf_vs (as test_diag_trt); it runs its callees on random
RAM. Sched_Diag_Tasks isn't run: on random RAM one of its 39 callees runs
into the bootloader (08835AH). Its calls, in order, and the two
lv_conf_mis conditions were compared with the assembly's (identical).
The NVM block runs past 0D7FFH into the bootloader's code mirrored there:
that window gets the same random bytes in both images first
(_syms.mirror).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal, mirror                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "3eab2b8"     # last commit with the assembly version

REPO = os.path.join(os.path.dirname(__file__), "..", "..")
FLASH = open(os.path.join(REPO, "build", "out", "opengk01.bin"), "rb").read()  # at 80000H
ID_PRG = FLASH[0x20056:0x2005C]
BLK = 0xD400


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def flags(rng, on=(), p=0.5):
    x = rng.getrandbits(16)
    for n in on:
        x = x | 1 << n if rng.random() < p else x & ~(1 << n)
    return w(x)


def inputs(rng):
    vmin, vhys, imin, mhys = (rng.getrandbits(8) for _ in range(4))
    ident = bytearray(ID_PRG)
    if rng.random() < 0.4:
        ident[rng.randrange(6)] ^= 1 << rng.randrange(8)
    near = lambda x: (x + rng.randint(-2, 2)) & 0xFF if rng.random() < 0.6 else rng.getrandbits(8)  # noqa: E731
    v = {**mirror(rng), ram("lv_iga_dif_max_er"): flags(rng, (11, 12, 13), 0.5),
         ram("lv_pl"): flags(rng, (0, 2, 4), 0.5),
         ram("lv_cdn_diag_maf_dif_ch_int"): flags(rng, (11,), 0.2),
         ram("abs_def"): w(rng.getrandbits(16)),
         ram("vs"): b(rng.choice((near(vmin), near(vmin - vhys), rng.getrandbits(8)))),
         ram("iga_cop"): b(rng.getrandbits(8)),
         ram("iga_mv_adj_knk"): b(rng.choice((near(imin), rng.getrandbits(8)))),
         ram("iga_bas_temp_cor"): b(rng.choice((0, rng.randint(-8, 8), rng.getrandbits(8)))),
         ram("maf_word_byte_1_"): b(rng.getrandbits(8)),
         ram("n_32"): b(rng.getrandbits(8)), ram("tco"): b(rng.getrandbits(8)),
         ram("tco_st"): b(rng.getrandbits(8)),
         ram("ti_cop"): w(rng.choice((0, 1, 0x7F0, 0x800, rng.getrandbits(12), rng.getrandbits(16)))),
         ram("lv_conf_mis"): w(rng.getrandbits(16)), ram("lv_ecu_stat"): w(rng.getrandbits(16)),
         ram("nvm_blk_off"): w(BLK & 0x3FFF), ram("nvm_blk_pag"): w(3),
         BLK + 0x641: b(rng.getrandbits(8)),
         "cal": {cal("c_vs_min_cop"): b(vmin), cal("c_vs_hys_cop"): b(vhys),
                 cal("c_iga_min_cop"): b(imin), cal("c_maf_min_hys_cop"): b(mhys),
                 cal("c_ti_cop_inc"): w(rng.choice((1, 0x40, rng.getrandbits(12)))),
                 cal("c_conf_mis"): b(rng.choice((1, 0, rng.getrandbits(8)))),
                 0x90008: bytes(ident), 0xA004C: b(rng.choice((0xA8, 0xA8, rng.getrandbits(8))))}}
    return v


TESTS = [Case("Calc_COP_IGA_TI", inputs, returns=(), runs=10000),
         Case("Calc_ECU_Diag_SF", inputs, returns=(), runs=2000),
         Case("Set_Conf_VS", inputs, returns=(), runs=500)]
