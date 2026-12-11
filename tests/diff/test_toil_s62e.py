"""asw/toil/toil_s62e.c against the assembly it replaced (toil_s62e.a66).

The NVM block (nvm_blk_off/f892) is in RAM (page 3, 0D400H): the stop
temperature at 62EH and at 630H mostly its xor_routine sum (see
test_mem_cppwm). The ADC word adc_toil is random; the maps are the image's.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "7e8c67b"     # last commit with the assembly version

BLK = 0xD400


def inputs(rng):
    v = {ram("nvm_blk_off"): ((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))).to_bytes(2, "little"),
         ram("nvm_blk_pag"): (3).to_bytes(2, "little")}
    data = bytes(rng.getrandbits(8) for _ in range(2))
    s = crc(data) if rng.random() < 0.7 else rng.getrandbits(16)
    v[BLK + 0x62E] = data + s.to_bytes(2, "little")
    for n in ("lv_pl", "lv_ecu_stat"):
        v[ram(n)] = (rng.getrandbits(16) & rng.getrandbits(16)).to_bytes(2, "little")
    v[ram("conf_ad_rst")] = bytes([rng.choice((0, 1, rng.getrandbits(8)))])
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("NVM_Restore_s62e", 3000), ("NVM_Save_s62e", 300), ("Acq_TOIL", 2000),
          ("Set_TOIL_Stop", 50))]
