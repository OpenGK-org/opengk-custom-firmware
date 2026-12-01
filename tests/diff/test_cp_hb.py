"""asw/cp/cp_hb.c against the assembly it replaced (cp_hb.a66): the
diagnosis reset over random RAM, the MAF set point copy, the empty
functions."""
from difftest import Case

REF = "b2d4414"     # last commit with the assembly version

TESTS = [
    Case("Diag_VS_Purge_Cond", returns=(), runs=300),
    Case("Calc_maf_sp_hb", returns=(), runs=300),
] + [Case(n, returns=(), runs=20) for n in ("Nop_cb6c0", "Nop_cb6c2", "Nop_cb6c4", "Nop_cb6c8", "Nop_cb6ca")]
