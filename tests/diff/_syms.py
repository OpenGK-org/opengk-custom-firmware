"""Addresses for the differential tests, by name: RAM variables and flag
words from firmware/inc/zone_syms.inc, calibration labels from
firmware/cal/cal.inc (linear addresses, for "cal" inputs). Import with

    import os, sys; sys.path.insert(0, os.path.dirname(__file__))
    from _syms import ram, cal
"""
import os
import re

_REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def _read(path):
    out = {}
    for line in open(os.path.join(_REPO, path), errors="replace"):
        m = re.match(r"(\w+)\s+(?:EQU|DEFA)\s+0?([0-9A-Fa-f]+)H\b", line)
        if m:
            out[m.group(1).lower()] = int(m.group(2), 16)
    return out


_RAM = _read("firmware/inc/zone_syms.inc")
_CAL = _read("firmware/cal/cal.inc")


def ram(name):
    return _RAM[name.lower()]


def cal(name):
    return _CAL[name.lower()]


# 0D800H-0DFFFH (through DPP3) isn't RAM: it is the flash, the bootloader's code
# at 08D800H mirrored. Fault-memory and shadow-table records past the end of
# XRAM2, and the records of "empty" (FFh) slots and ids, are read from there,
# in the ECU as well. The bootloader differs between the images since its
# rewrite started (Phase 4), so a test whose function reads there gives both
# images the same random bytes in this window as its first input. Writing
# goes through to the bootloader at 08D800H: only for functions that don't run
# the bootloader's code there (each call starts from the snapshot again).
MIRROR, MIRROR_END = 0xD800, 0xE000


def mirror(rng):
    """{0D800H: random bytes for the window}: put it first in a run's inputs"""
    return {MIRROR: bytes(rng.getrandbits(8) for _ in range(MIRROR_END - MIRROR))}
