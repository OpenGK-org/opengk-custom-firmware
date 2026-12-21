PYTHON ?= python3

.PHONY: all build check reloc difftest kwp kwpcan ccp headers tools clang seedkey clean

all: build

build:
	$(PYTHON) tools/build.py

# validate the A2L with a2ltool (fetched on first use, pinned + hash-checked)
check: build tools
	$(PYTHON) tools/check_a2l.py build/out/opengk01.a2l

# numeric references into movable code, the application's and the bootloader's
# (both should report 'open: none')
reloc:
	$(PYTHON) tools/reloc_scan.py
	$(PYTHON) tools/reloc_scan.py --boot

# a scripted KWP session (bootloader and application) on the simulated board;
# KWP_REF=<image> compares against another build (default: the image itself)
KWP_REF ?= build/out/opengk01.bin
kwp:
	$(PYTHON) tools/kwp_session.py --ref $(KWP_REF) --new build/out/opengk01.bin

# KWP2000 on CAN (ISO 15765 transport, timeouts, functional requests, session 90h)
# in the simulator; KWP_REF=<image> also compares against another build
kwpcan:
	$(PYTHON) tools/kwp_can.py --ref $(KWP_REF) --new build/out/opengk01.bin

# the A2L's CCP DAQ lists and checksum against the firmware, in the simulator
ccp:
	$(PYTHON) tools/ccp_daq.py

# differential tests of rewritten functions in the simulator (tests/diff/)
# JOBS test files at a time (one process each)
JOBS ?= 4
difftest: build
	$(PYTHON) tools/difftest.py --jobs $(JOBS)

# C headers from zone_syms.inc / cal.inc (build/gen/include; the build does this itself)
headers:
	$(PYTHON) tools/gen_c_headers.py

tools:
	tools/fetch_a2ltool.sh

# the C166 clang for the C modules (pinned + hash-checked, into build/tools/c166-clang)
clang:
	tools/fetch_clang.sh

# CCP seed & key DLLs (x64 + x86) for the A2L; needs MinGW-w64
seedkey:
	$(MAKE) -C tools/seedkey

clean:
	rm -rf build/out
