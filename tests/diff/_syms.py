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
