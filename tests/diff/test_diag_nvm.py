"""asw/diag/diag_nvm.c against the assembly it replaced (diag_nvm.a66).

The NVM block (nvm_blk_off/f892) is in RAM (page 3, 0D400H), as in
test_diag_s5c6. The elevated write only records its arguments
(bl_exec_*), the last call's; the saves that write a sum from a word on
the user stack record a source address that differs in C (the C's stack
frame is not the assembly's), so bl_exec_src_ptr is left out of those;
the sum it points at is compared. trt_word and the counter at ctr_nvm_saves
drawn at their wrap points; the configuration bytes 1, 0 or random.
Parse_Serial_Nibbles is near (R4).

Calc_ECU_Diag_SF_2 isn't run: on random RAM one of its saves doesn't
return. Its calls, in order, the lv_sched_diag_inh and lv_ecu_stat conditions,
DTC_Calc_Activation_MIL's argument and its stores were compared with the
assembly's: identical, except that the C inlines Inc_Ctr_NVM_Saves (the
32-bit increment and its one elevated write, tested on their own here).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "2827c72"     # last commit with the assembly version

BLK = 0xD400


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def inputs(rng):
    v = {ram("nvm_blk_off"): w((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))),
         ram("nvm_blk_pag"): w(3),
         ram("trt_word"): w(rng.choice((0, 0xFFFE, 0xFFFF, rng.getrandbits(16)))),
         ram("ctr_nvm_saves"): w(rng.choice((0xFFFF, 0xFFFE, rng.getrandbits(16)))),
         ram("ctr_nvm_saves_hi"): w(rng.choice((0xFFFF, 0, rng.getrandbits(16)))),
         ram("lv_ecu_stat"): w(rng.getrandbits(16)), ram("lv_pl"): w(rng.getrandbits(16)),
         BLK: bytes(rng.getrandbits(8) for _ in range(16)),
         BLK + 0x56A: bytes(rng.getrandbits(8) for _ in range(4)),
         "cal": {cal("c_conf_nvmy_rst"): bytes([rng.choice((1, 0, rng.getrandbits(8)))]),
                 cal("c_conf_ad_rst"): bytes([rng.getrandbits(8)])}}
    if rng.random() < 0.3:      # another serial in the header
        v["cal"][0xA0050] = bytes(rng.getrandbits(8) for _ in range(4))
    return v


M = [(0xE7A4, 0xE7A6)]
TESTS = [Case("NVM_Save_s00c", inputs, returns=(), runs=500, ram_mask=M, watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15", "bytes"),)),
         Case("Store_TRT_NVM", inputs, returns=(), runs=500, watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15", "bytes"),)),
         Case("Inc_Ctr_NVM_Saves", inputs, returns=(), runs=500, watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15", "bytes"),)),
         Case("NVM_Save_s56a", inputs, returns=(), runs=500, ram_mask=M, watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15", "bytes"),)),
         Case("Set_PL_Flags", inputs, returns=(), runs=200),
         Case("Set_Conf_Ad_Rst", inputs, returns=(), runs=100),
         Case("Parse_Serial_Nibbles", inputs, returns=("R4",), runs=300, near=True)]
