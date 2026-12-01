"""asw/crc.c against the assembly it replaced (crc.a66).

crc_status is random, often with few bits; the bootloader's handler (its
pointer at 27EH in page 0) runs as it is, called through ___c166_icall in
the C. The freeze-frame list (0C3DBH) stays below 60h entries of the DTC
table (see comm_record). Left out: the handler's checksums over flash
(cks_crc_ecu, cks_crc_boot, cks_crc_cal at 0C17AH-0C17FH) and the copy
of cks_crc_cal in diag_cdc0, since the two images' flash differs.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "7e8c67b"     # last commit with the assembly version


def inputs(rng):
    s = rng.getrandbits(16)
    if rng.random() < 0.5:
        s &= rng.choice((0x2000, 0x0100, 0x0008, 0x6400, 0x0320, 0x0019, 0x18C6)) | rng.getrandbits(16)
    return {ram("crc_status"): s.to_bytes(2, "little"),
            0xC3DB: bytes(rng.randrange(0, 0x60) for _ in range(5))}


CKS = [(0xC17A, 0xC180), (0xCDC0, 0xCDC2)]

TESTS = [Case("Diag_CRC16", inputs, returns=(), runs=2000, ram_mask=CKS),
         Case("Reset_Dc2b6_e9a", inputs, returns=(), runs=100)]
