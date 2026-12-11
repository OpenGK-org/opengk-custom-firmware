"""asw/backup.c against the assembly it replaced (backup.a66).

The NVM block (nvm_blk_off/f892) is in RAM (page 3, 0D400H; the offset's bits 14/15
either way): the adaptation backup at 474H..4A1H mostly with its xor_routine sum at
4A2H (see test_mem_cppwm), the knock gains' flags at 5D2H 0 or not, the reset
request random. The adaptations and their backups random or on their initial values
(0, 80H, the calibrated ones); the DTC shadow table's index bytes 0-9 or random. The
saves compare every elevated write (watch, with the sums in their stack words;
bl_exec_src_ptr is left out: the C's stack frame is not the assembly's). The block
runs past 0D7FFH, into the bootloader's code mirrored there: that window gets the
same random bytes in both images first (_syms.mirror), then the block's inputs.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal, mirror                                     # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "05666d0"     # last commit with the assembly version

BLK = 0xD400


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


WORDS = ("fac_thd_ad_er", "lam_bank_1_lam_up_ti_ad_add_mmv", "lam_bank_1_lam_up_ti_ad_fac_mmv",
         "lam_bank_1_lam_dly_t_dly_i_ad", "ar_red_ad_add", "ar_red_ad_fac", "amp_ad", "tq_dif_is_ad",
         "tq_dif_is_ad_conv", "tq_dif_is_ad_acc", "cppwm_ad_mem", "lamb_er_ad_mem", "cam_ref_ivvt_in_1",
         "cam_ad_ivvt_in_1", "tps_ad_mmv_is")
BYTES = ("maf_fac_alti_mmv", "lam_bank_1_cat_eff_struct_cat_diag_clc", "iga_er_ad_mem")


def inputs(rng):
    data = bytes(rng.getrandbits(8) for _ in range(0x2E))
    s = crc(data) if rng.random() < 0.8 else rng.getrandbits(16)
    crk, amp = rng.getrandbits(12), rng.getrandbits(16)
    v = {**mirror(rng), ram("nvm_blk_off"): w((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))), ram("nvm_blk_pag"): w(3),
         BLK + 0x474: data + w(s),
         BLK + 0x5D2: bytes(rng.choice((0, 0, rng.getrandbits(8))) for _ in range(4)),
         BLK + 0x3DA: bytes(rng.getrandbits(8) for _ in range(0x98)),
         ram("lv_ecu_stat"): w(rng.getrandbits(16)),
         0xF818: b"".join(w(rng.choice((0, rng.getrandbits(16)))) for _ in range(4)),
         0xF7A0: bytes(rng.getrandbits(8) for _ in range(0x22)),
         0xC300: bytes(rng.getrandbits(8) for _ in range(8)),
         0xF4BE: bytes(rng.getrandbits(8) for _ in range(5)),
         0xCEA0: bytes(rng.getrandbits(8) for _ in range(6)),
         ram("cat_diag_clc_1_backup"): b(rng.getrandbits(8)),
         0xCE00: bytes(rng.getrandbits(8) for _ in range(140))
         + b"".join(bytes([rng.choice((rng.randrange(10), rng.randrange(10), rng.getrandbits(8))),
                           rng.choice((0xFF, rng.getrandbits(8)))]) for _ in range(10)),
         ram("nr_dtc_stored"): b(rng.getrandbits(8)), ram("g_c362"): b(rng.getrandbits(8)),
         "cal": {cal("c_crk_dif_max_er"): w(crk), cal("c_amp_ini"): w(amp)}}
    for n in WORDS:
        v[ram(n)] = w(rng.choice((0, rng.getrandbits(16), rng.getrandbits(16))))
    for n in BYTES:
        v[ram(n)] = b(rng.choice((0, 0x80, rng.getrandbits(8))))
    if rng.random() < 0.3:
        v[ram("fac_thd_ad_er")] = w(crk << 4)
    if rng.random() < 0.3:
        v[ram("amp_ad")] = w(amp)
    return v


M = [(0xE7A4, 0xE7A6)]
EW = (("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15", "bytes"),)
TESTS = [Case("NVM_Save_s3da", inputs, returns=(), runs=200, ram_mask=M, watch=EW),
         Case("Backup_ER_Adapt_Seg", inputs, returns=(), runs=2000),
         Case("Backup_ER_Adapt", inputs, returns=(), runs=300, ram_mask=M, watch=EW),
         Case("Init_DTC_Shadow_Table", inputs, returns=(), runs=100)]
