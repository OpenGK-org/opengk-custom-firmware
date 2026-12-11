"""asw/ar/ar_amp.c against the assembly it replaced (asw/ar/ar_amp.a66).

The functions only copy and halve RAM words: the random RAM is the input,
plus the calibrated start value of the adapted ambient pressure.
"""
from difftest import Case

REF = "11357b7"     # last commit with the assembly version


def cal(rng):
    return {"cal": {0x904B4: rng.randbytes(2)}}     # c_amp_ini


TESTS = [Case(f, cal, returns=(), runs=300) for f in
         ("Reset_amp_ad_00c", "Reset_amp_mdl_026", "Reset_ar_red_ad_add_048",
          "Store_AR_Red_Ad_Prev", "Nop_c4080")]
