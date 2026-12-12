"""asw/crc.c against the assembly it replaced (crc.a66).

crc_status is random, often with few bits; the bootloader's handler (its
pointer at 27EH in page 0) runs as it is, called through ___c166_icall in
the C. The freeze-frame list (0C3DBH) stays below 60h entries of the DTC
table (see comm_record). Left out: the handler's checksums over flash
(cks_crc_ecu, cks_crc_boot, cks_crc_cal at 0C17AH-0C17FH) and the copy
of cks_crc_cal in cvn_cal, since the two images' flash differs. The
handler's program-flash check walks the block table in the image header
(0A0010H: expected sum, block count, start/end addresses; 0A0496H: where
the start value is), which differs between images as the code moves: the
test points it at one block of calibration (90000H-900FFH), the same in
both, so the handler steps the same way and Diag_CRC16 sees the same
results; the check's block index (crc_ecu_blk, used when crc_status says
it is under way) is 0, within that one-block table (a random index read
the page-28H tables past it, whose code addresses differ). The handler also calls the hooks at 0A0462H and 0A0466H (the
asw's Nop_Flash_Hook_Pre and Nop_Flash_Hook_Post, bare RETS) around its RAM routine, which then
sees their address in R4:R5; that moves with the layout (a different
outcome from 2026-12-04's diagcp_intr.c on), so both images get a bare RETS
in RAM at 0C5F0H there (the bootloader's at 889ECH, used before, moved
with its port to C). The boot check's walk (crc_status 0800H: under way)
starts at its first zone's first byte (0C184H, crc_boot_blk 0): from the
snapshot's point, the new image's, the reference finished the walk over
its own bootloader, and found the CRC wrong.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "7e8c67b"     # last commit with the assembly version
RETS = 0xC5F0       # a bare RETS in RAM for the handler's hooks


def inputs(rng):
    s = rng.getrandbits(16)
    if rng.random() < 0.5:
        s &= rng.choice((0x2000, 0x0100, 0x0008, 0x6400, 0x0320, 0x0019, 0x18C6)) | rng.getrandbits(16)
    lin = lambda a: (a & 0xFFFF).to_bytes(2, "little") + (a >> 16).to_bytes(2, "little")  # noqa: E731
    table = (rng.getrandbits(16).to_bytes(2, "little") + (1).to_bytes(2, "little") +
             lin(0x90000) + lin(0x90100))
    return {ram("crc_status"): s.to_bytes(2, "little"),
            0xC190: bytes([0]),                                  # crc_ecu_blk (bootloader.a66)
            0xC184: bytes(4), 0xC18F: bytes([0]),                # the boot walk at its start
            0xC3DB: bytes(rng.randrange(0, 0x60) for _ in range(5)),
            RETS: b"\xdb\x00",
            "cal": {0xA0010: table, 0xA0496: lin(0x90100), 0xA0462: lin(RETS), 0xA0466: lin(RETS)}}


CKS = [(0xC17A, 0xC180), (0xCDC0, 0xCDC2)]

TESTS = [Case("Diag_CRC16", inputs, returns=(), runs=2000, ram_mask=CKS),
         Case("Init_CRC_Checks", inputs, returns=(), runs=100)]
