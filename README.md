# opengk-custom-firmware

Custom firmware for the Siemens **SIMK43** engine ECU (Hyundai/Kia, Infineon C167CR),
software **OPENGK01**, written in C, with some C166 assembly (Keil A166 syntax), and
built with [openc166](https://github.com/dante383/openc166) and its C compiler
([openc166-llvm](https://github.com/Dante383/openc166-llvm), Clang with a C166 back
end).

The firmware began as the OEM binary, disassembled and reverse engineered, and was
then rewritten module by module in C ([how](docs/c-migration.md)). The `.c` and `.a66`
files under `firmware/` are the source. Edit them directly; the build produces a
complete 512 KB flash image with all checksums fixed, and an ASAP2 (A2L) description
of it for INCA/CANape/CCP tools. The 1 MiB flash image and Intel HEX files are padded
for the CPU address space.

## New Features

- **Extend the airflow capability to 2048kg/h.** For forced induction applications,
  this enables larger MAF sensors to be used with a matching sensor calibration.
  See [airflow range details](docs/firmware/custom-airflow.md).
- **CCP DAQ measurement.** The A2L declares the firmware's DAQ lists (10 ms and
  crankshaft synchronous) and its checksum, so INCA/CANape can measure by DAQ
  instead of polling. Checked in the simulator, not yet on an ECU. See [A2L](#a2l).
- **Estimated boost pressure for logging.** Estimate manifold pressure and
  positive boost from the existing airflow model, without changing engine
  control. See [signals and limitations](docs/firmware/custom-boost-estimate.md).

## Quick start

```bash
pip install -r requirements.txt          # openc166, pinned
make clang                               # C166 clang, pinned (Linux x86-64; else set C166_CLANG)
make                                     # -> build/out/opengk01.bin + .a2l + .dbc + .hex
```

| Command | What it does |
|---|---|
| `make` / `make build` | compile, assemble and link everything, fix checksums, write the image |
| `make check` | `build`, then validate the A2L with a2ltool (see below) |
| `make reloc` | list numeric references into movable code (should say `open: none`) |
| `make difftest` | `build`, then compare the C functions with the assembly they replaced, in the simulator |
| `make ccp` | the A2L's CCP DAQ lists and checksum against the firmware in the simulator: each list's size and first PID, the 10 ms lists' CAN IDs and rates, BUILD_CHKSUM against the image's CRC |
| `make kwp` | a scripted KWP2000 session (bootloader, application, a full flash) in the simulator; `KWP_REF=<image>` compares the answers with another build |
| `make kwpcan` | KWP2000 on CAN in the simulator: single and multi-frame messages, the flow control (block size, STmin), the ISO 15765-4 time-outs, functional requests, session 90h and its P3 time-out; `KWP_REF=<image>` compares the answers with another build |
| `make seedkey` | build the CCP seed & key DLLs (needs MinGW-w64) |
| `make clean` | remove `build/out/` |
| `python3 tools/build.py -v` | build, printing every assembler warning |
| `python3 tools/checksum.py <image> [--fix]` | check (or fix) the checksums of any image |
| `python3 tools/gen_a2l.py [-o file]` | regenerate only the A2L |
| `python3 tools/gen_dbc.py [-o file]` | regenerate only the DBC (the CAN frames; `make` also checks them against the image) |
| `python3 tools/build.py --layout F -o out.bin` | build with another module layout |
| `python3 tools/layout_shuffle.py` | write a scrambled layout (relocation test) |

## Releases

`.github/workflows/build.yml` builds on pushes to `main`, branches matching
`test-*[0-9][0-9]-u[0-9]*` (for example `test-oct26-u1`), and every pull
request: it installs the pinned openc166 from `requirements.txt` and the C166
clang (`tools/fetch_clang.sh`), runs `make`, builds the seed & key DLLs,
verifies the checksums, checks for references into movable code (`make reloc`),
runs the differential tests, validates the A2L with a2ltool, checks its DAQ lists
and checksum against the firmware (`make ccp`), runs KWP on CAN in the simulator (`make kwpcan`), validates the DBC with cantools and uploads `opengk01-<commit>.bin` /
`.a2l` / `.dbc`, `opengk01-<commit>_8mbit.bin` / `.hex`,
`opengk_seedkey.dll` / `opengk_seedkey_x86.dll` plus `SHA256SUMS` as a workflow
artifact.

Successful branch pushes increment the patch number of the highest `vMAJOR.MINOR.PATCH`
tag and publish a release for the built commit. A branch push that a newer push has replaced
by the time its build ends gets no release (the newer run publishes one). For example, `v0.1.0` becomes
`v0.1.1`, titled `OPENGK01 v0.1.1`. Both main and test branches use this sequence.
Without an existing version tag, the first release is `v0.0.1`.

Pushing an explicit `v*` tag publishes that tag without incrementing it.
Pull requests and manual runs build artifacts without publishing releases.

The build is deterministic: the same commit produces the same image and A2L
locally and in CI.

## Layout

The top level uses Siemens' section names:

| Name | Meaning | Here |
|---|---|---|
| **bsw** | boot software | `firmware/bsw/` |
| **asw** | application software | `firmware/asw/` |
| **rsw** | reprogramming software | not present |
| **cal** | calibration | `firmware/cal/` |

```
firmware/
  bsw/
    boot_low.a66      0x00000  interrupt/trap vector table + runtime helpers
    boot_info.a66     0x03E00  IDs, Boot checksum table
    bootloader.a66    0x88000  seg-8 bootloader: cstart, self-tests and what stays in
                               assembly; linked with the bootloader's C (boot_*.c, placed
                               by boot_layout.txt), boot_icall.a66 and the boot2
                               extensions custom/kwp_program_rx.a66 and
                               custom/kwp_compression.a66. Its PUBLIC entry points
                               become build/gen/inc/boot_syms.inc (and boot_syms.h) for
                               boot_low and the application
    boot_*.c                   the bootloader in C: KWP2000 on K-line and CAN, security
                               access, flash programming, the application check
    boot.h, boot_page.h        what the bootloader's modules call of each other
  asw/                0xA0000  application, one file per module (.c, a few .a66)
    ivvt/ knk/ lam/ maf/ iga/ ...   engine functions, a directory per subsystem
    comm/                           KWP2000, CCP, OBD
    sys/                            OS, interrupt handlers, drivers
    rt/                             runtime library (map interpolation, saturating math)
    <dir>/<dir>.h                   the functions of <dir>/ that other modules call
    *.c, asw.h                      subsystems with a single module, and their header
    asw_header.a66                  ASW ID block + Program checksum table
  cal/
    opengk01.dat      0x90000  calibration image, 64 KB
    cal.inc                    every calibration label + description + ;@a2l annotation
  custom/                      new modules (linked with asw, except the two boot2 ones)
  layout.txt                   where each application module goes (the linker script)
  boot_layout.txt              where the bootloader's C modules go
  ids.txt                      ECU identification: chassis, calibration, ASW and boot versions
  inc/
    REG167.INC                 C167 SFRs (from openc166, MIT)
    zone_syms.inc              shared RAM/SFR/bit names for asw (+ ;@a2l measurements)
    a2l.inc                    A2L project data, memory segments, CCP, conversions
    tables.inc                 the constant tables in page 28H that the C reads (tables.h)
    rt.h, nvm.h, evlog.h, ...  C headers shared by all modules: the runtime library,
                               the NVM block, the event rings, bit helpers (bits.h)
a2l/
  ccp.aml                      CCP A2ML interface description (ASAM CCP 2.1)
tests/diff/                    differential tests: each C function against its assembly
tools/
  build.py  checksum.py
  ids.py                       writes the firmware/ids.txt strings into the image
  layout.py                    module placement (layout.txt) + near-reference check
  reloc_scan.py                finds numeric references into movable code
  layout_shuffle.py            scrambled layout for relocation tests
  cc.py                        compiles the C modules
  fetch_clang.sh               fetches the pinned C166 clang (make clang)
  gen_c_headers.py             zone_syms.h / cal.h / tables.h from the .inc files
  difftest.py                  differential tests in the simulator (tests/diff/)
  callers.py                   what callers read after a call, and a function on entry
  kwp_session.py               scripted KWP2000 sessions in the simulator (make kwp)
  ccp_daq.py                   the A2L's DAQ lists and checksum against the firmware's CCP (make ccp)
  gen_a2l.py                   A2L generator (reads the ;@a2l annotations)
build/                         outputs (not committed)
```

The application is split along the original source-module boundaries (recovered from
how the linker laid the code out). Many file names are still placeholders
(`ivvt_cam_2.c`, `comm_can2_nm_2.c`, ...); rename files freely (and their line in
`layout.txt`), the build globs `firmware/asw/**/*.c` and `*.a66`.

### Flash map

512 KB flash, mirrored across the 1 MB address space: file offset = `address & 0x7FFFF`.

| Address | File | Content | Source |
|---|---|---|---|
| 0x00000-0x02085 | 0x00000 | vectors, runtime helpers | `bsw/boot_low.a66` |
| 0x03E00-0x03FFF | 0x03E00 | boot info, Boot checksum table | `bsw/boot_info.a66` |
| 0x88000-0x8FFFF | 0x08000 | bootloader | `bsw/bootloader.a66`, `bsw/boot_*.c` |
| 0x90000-0x9FFFF | 0x10000 | calibration | `cal/opengk01.dat` |
| 0xA0000-0xA3F19 | 0x20000 | header, vector trampolines, constant tables (fixed) | `asw/**` |
| 0xA3F1A-0xFE1FF | 0x23F1A | application modules, per `layout.txt` (regions A-F; the build prints how full each is, and E and F have most of the room) | `asw/**`; `custom/**` lands at the `*` entry |
| 0xFE200-0xFFF33 | 0x7E200 | runtime library | `asw/rt/`, `asw/sys/` |

Module addresses follow from `layout.txt` and the modules' sizes, so edits move code
around (see [Module layout](#module-layout)). Segment A keeps the OEM's erased gap
before 0xAD900 (an `@` entry in `layout.txt`), and about 27 KB are erased at the end
of calibration (0x996CE-0x9FFFF).

## How the build works

`tools/build.py` builds three link units separately:

1. **bsw**: `boot_low.a66` and `boot_info.a66` are assembled on their own; the
   bootloader (`bootloader.a66`, `boot_icall.a66`, the boot2 extensions and the
   C in `firmware/bsw/*.c`, placed by `firmware/boot_layout.txt`) is linked as one
   unit.
2. **asw**: every `firmware/asw/**` and `firmware/custom/**` module, `.c` and
   `.a66`, is linked in one openc166 run. `tools/cc.py` compiles each C file to an
   A166 module first. `EXTERN` names resolve to `PUBLIC` ones across files, as with
   Keil's L166. Each module's address comes from `firmware/layout.txt`; then every
   near call/jump is checked to stay in its 64 KB segment.
3. **cal**: `opengk01.dat` is copied to 0x90000.

Bytes nobody writes stay 0xFF. The build fails if two units write the same byte, if
two sections overlap (openc166 warning OC1), if a layout region overflows, or if a
near reference crosses a segment. It writes `build/out/opengk01.map` (module
addresses). Then the identification strings from `firmware/ids.txt` are written in
(see [Identification](#identification)), the Program checksum zones are set from the layout (one per 64 KB
segment, from its first to its last non-erased application byte) and the three
region checksums are recomputed (`tools/checksum.py`):

| Region | Table | CRC init | Zones |
|---|---|---|---|
| Boot | 0x3EEC | 0x3FE4 | 0x00000-0x02085, 0x88000 to the bootloader's end |
| Calibration | 0x97EE0 | 0x9000C | 0x90000-0x96BE9, 0x98000-0x996CD |
| Program | 0xA0010 | 0xA0052 | one per segment, from the layout (stock: 0xA0210-0xE5E0B, 0xFE200-0xFFF33, 6 zones; room for 7) |

The CRC is CRC-16 with polynomial 0x8005, reflected, and no final XOR. Each zone
continues from the previous zone's CRC. The stored value is little-endian. This is the
same scheme as gkflasher's "4mbit (FL2)". The CRC init values sit inside the ID
strings, so changing an ID changes the checksum too; the build takes care of it.

Module sizes are cached in `build/cache/` (keyed by source and include files), so a
build assembles the application once.

openc166 emits some warnings the inherited code triggers (for example `RETS`/`RETI`
outside a `PROC`, or SFR accesses around `EXTR`). The build only counts them.

## Identification

Diagnostic tools identify the firmware by four strings (KWP2000 `ReadEcuIdentification`,
SID 0x1A). They are set in one place, `firmware/ids.txt`:

```
chassis      GK20G4GC
calibration  OGC001
asw          OGA0.1.1
boot         OGB0.1.0
```

`tools/build.py` writes them into the image after linking, over whatever the sources and
`opengk01.dat` hold at those addresses, and the checksums are fixed afterwards. Don't
edit the strings in `boot_info.a66`, `asw_header.a66` or the calibration file: the
build overwrites them.

| Field | Length | Written to | KWP 0x1A | Change it when |
|---|---|---|---|---|
| `chassis` | 8 | 0x90000, 0x9004C | 0x8E "Calibration version" | the firmware targets another platform: chassis, displacement, engine (GK, 2.0, G4GC) |
| `calibration` | 6 | 0x90008, 0xA0056 | 0x8F | the calibration layout changes so that old calibrations don't fit (a map moves or changes size); not for new values |
| `asw` | 10 | 0xA005C | 0x8D "Program code version" | the application changes |
| `boot` | 10 | 0x3FDA | 0x8C "Bootloader version" | anything in `firmware/bsw/` changes |

A value shorter than its field is padded with `-`, as in the OEM strings; a longer one
fails the build. Use printable ASCII without spaces.

The `calibration` value is a compatibility check: the application compares the 6
characters at 0x90008 (calibration) with its own copy at 0xA0056 (`Calc_ECU_Diag_SF`)
and sets an ECU error and the MIL when they differ. Both copies come from the same line,
so a build always matches itself. Only a calibration from an older build, flashed on its
own, trips the check, and that is the point of bumping it.

The A2L's EPK (0x90000) is `chassis` + `calibration`, also taken from `ids.txt`.

The versions are not tied to the GitHub releases: bump them by hand in the commit that
makes the change. Releases keep their own `vX.Y.Z` tags.

Other strings in these blocks (the coherence parts `111OG001…`, the hardware number
5WY1A83A, the VIN template) are not version numbers and stay in the sources.

## A2L

`make` also writes `build/out/opengk01.a2l` (ASAP2 1.71, UTF-8 with BOM). It is generated from
the code: every A2L object is a `;@a2l` annotation on the symbol it describes, and
its address is that symbol's value as the assembler computes it.

```asm
;@a2l MAP UBYTE conv=cv_degcrk_6 fmt=5.1 x=ldpm_n_32__iga_temp y=ldpm_maf_hb__iga_temp "Basis for temperatur correction of IGA_BAS"
ip_iga_bas_temp__n_32__maf_hb   EQU  095ADDH

;@a2l AXIS UBYTE n=8 conv=cv_rpm input=n_32 "axis: N_32"
ldpm_n_32__iga_temp             EQU  090C31H

;@a2l MEASUREMENT UBYTE conv=cv_rpm fmt=4.0
n_32                            EQU  0C24BH
```

| Annotation | Becomes | Keys |
|---|---|---|
| `VALUE` / `CURVE` / `MAP` *dtype* | `CHARACTERISTIC` | `conv=`, `fmt=`, `x=` / `y=` (axis symbols) |
| `AXIS` *dtype* | `AXIS_PTS`, `[count][points]` | `n=` points, `conv=`, `input=` (measurement) |
| `MEASUREMENT` *dtype* | `MEASUREMENT` | `conv=`, `fmt=`, `mask=` (bit field) |

*dtype* is `UBYTE SBYTE UWORD SWORD ULONG SLONG`; `fmt=5.1` means `"%5.1"`; a quoted
string at the end is the description; `name=` sets the A2L name when the code can't
use it (`n_eng` is `n` in the A2L, because `N` is a PSW flag in A166). Since `%` starts
a macro call in A166 even inside comments, annotations write it as `&pct;`.

`firmware/inc/a2l.inc` holds what isn't attached to a symbol: project and module
names, EPK, memory segments, the CCP parameters and the conversions
(`;@a2l CONV cv_rpm LINEAR 32 0 "rpm"`, `VTAB`, `VTAB_RANGE`, `TAB`). Scales are
exact (`260/17` is allowed) and become exact rational `COEFFS`.

What's annotated today: 2,160 calibration objects, 474 axes and 2,133 RAM variables
(500 of them bit fields), all with Siemens' names, types, conversions, units and
formats; 732 groups follow Siemens' function sections. Maps are `FNC_VALUES
COLUMN_DIR` with rows along the first DAMOS input (`ip_<map>__<first>__<second>`).
Byte axes start with a count byte, word axes with a count word. 11 axes have no known
conversion and show raw values (their annotation says so).

**New parameters and variables:** annotate them where you define them, in any
module. The build passes the link's symbol table to the generator, so a label in a
relocatable section works:

```asm
CUSTOM_CAL SECTION CODE
;@a2l VALUE UWORD conv=cv_none_4 fmt=6.3 "My gain"
my_gain:    DW 0100H
CUSTOM_CAL ENDS
```

**Validation:** `make check` runs [a2ltool](https://github.com/DanielT/a2ltool) on the
A2L: `--check --strict` (grammar, cross-references, consistency) plus a check that
every `IF_DATA` block parses against the A2ML. `tools/fetch_a2ltool.sh` downloads the
pinned version (3.4.2) into `build/tools/` and refuses it unless its SHA-256 matches;
CI runs the same check before packaging, so an invalid A2L never reaches a release.

**CCP:** station 0x01, CRO 0x6A0, DTO 0x6A1, 500 kbit/s (from the CAN message-object
table at 0xA2378, which also has DAQ IDs 0x6A2-0x6A4). The slave's command
processor is `firmware/asw/comm/comm_cmd01.c` (`CCP_Dispatch`, one `CCP_<command>`
per command of CCP 2.1), the DAQ lists' sending `comm_daq.c`. **EPK:** at 0x90000, the
`chassis` and `calibration` fields of `firmware/ids.txt` (`GK20G4GCOGC001`).

**DAQ lists:** the A2L declares the six the firmware has (`CCP_DAQ`/`CCP_RASTER` in
`firmware/inc/a2l.inc`), each with its own event channel. The channel number is the
list number, because START_STOP refuses any other. The layout and the names follow
the Siemens MS45's A2L, whose CCP has the same lists (one per cylinder, 30 and 31):

| List | Event | ODTs | First PID | DTO ID |
|---|---|---|---|---|
| 1-4 | crankshaft synchronous, segment 0-3 (each once per 720°) | 9 | 00H, 10H, 20H, 30H | 0x6A2 |
| 30 | 10 ms, the whole list | 9 | 60H | 0x6A3 |
| 31 | 10 ms, one ODT per event in turn | 8 | 70H | 0x6A4 |

An ODT takes up to 7 bytes, in elements of 1, 2 or 4 bytes, from RAM (address
extension 0). The firmware ignores the prescaler, so `REDUCTION_ALLOWED` isn't
declared. On list 31 each ODT comes every 10 ms × the number of ODTs in use. `make ccp`
checks the declaration against the firmware in the simulator: each list's size and
first PID, and lists 30 and 31 streaming. The segment lists need a turning engine,
so for them it checks only the size.

**Checksum:** BUILD_CHKSUM answers the CRC-16 (polynomial 0x1021, start 0xFFFF, MSB
first, CRC-16/CCITT-FALSE) of at most 0x80 bytes from MTA0, low byte first, in RAM,
the calibration or the external EEPROM window, with any privilege unlocked. The A2L
declares it as `CHECKSUM_PARAM 0x9001 0x80 ACTIVE_PAGE`. 0x9001 is the procedure the
MS45's and a Continental CCP A2L give their CRC-16. `ACTIVE_PAGE` because both pages
are at 0x90000. `make ccp` compares the answers with the CRC of the image and checks
that a longer block is refused (0x32). Whether INCA's 0x9001 is exactly this CRC is
still to be confirmed on an ECU.

**Calibration pages:** two pages, both at 0x90000 (64 KB), declared with `CCP_PAGE`:
page 1 "Working page" (RAM, initialised by the ECU, flash-back) and page 2
"Reference page" (flash, default). The working page is the RAM on chip select CS2,
which the firmware maps over the calibration flash with `ADDRSEL2 = 0x0904`
(`exec.a66`, `bootloader.a66`). CS2 is not populated on retail boards, so online
calibration needs that RAM fitted. The `OPTIONAL_CMD` list (incl. GET_SEED 0x12 and
UNLOCK 0x13) is the set OEM A2Ls of this Siemens CCP stack declare.

**SET_S_STATUS at power-down:** with CAL unlocked, STORE (0x40) makes the power-down
(`CCP_Flash_Store`, `comm_ccp_5.a66`) erase the calibration sector at 0x90000 and write
the working page there, read from the CS2 window, and RESUME (0x04) does the same and
also erases the sector at 0x88000 to save the DAQ set-up in it. On this flash
(am29f400bb) 0x88000-0x8FFFF is one 32 KB sector, the bootloader's: a RESUME erases the
bootloader. Both need CAL, which is offered only when the start-up test found the RAM
on CS2 (`bl_selftest` bit 14 clear): a production ECU has none and offers DAQ only
(resources 02H), so STORE and RESUME do nothing there. A development unit with the SRAM
(the simulator's `5wy19_dev`, resources 43H) does them; check its flash map before RESUME.

**Seed & key:** the A2L's CCP block names `opengk_seedkey.dll` for the CAL, DAQ and
PGM privileges. The firmware sends a fixed seed and accepts any key, so the DLL
(`tools/seedkey/opengk_seedkey.c`) returns the seed as the key. It exports the
standard CCP function `ASAP1A_CCP_ComputeKeyFromSeed` (`__cdecl`, undecorated).
Releases ship two builds; put the one matching your tool next to the A2L:

| File | For |
|---|---|
| `opengk_seedkey.dll` | 64-bit tools (current CANape) |
| `opengk_seedkey_x86.dll` | 32-bit tools: rename it to `opengk_seedkey.dll` |

## Writing code

Most modules are C. A new one goes in `firmware/custom/` (or anywhere under `asw/`),
and unlisted modules land at the `*` entry of `layout.txt`, in the free flash:

```c
/*
 * What the module does, and who calls it (custom/boost_estimate.c is a
 * complete example).
 */
#include <c166.h>
#include "zone_syms.h"     /* RAM variables by name, typed from their ;@a2l annotation */
#include "cal.h"           /* calibration labels: c_* values, ip_* maps and axes */
#include "tables.h"        /* the constant tables in page 28H: dtc_desc__near ... */
#include "rt.h"            /* the runtime library: map lookups (CAL_AT(ip_x)), saturating math */
#include "asw/ivvt/ivvt.h" /* what it calls in ivvt/ */
#include "custom/custom.h" /* its own functions, declared there */
#include "bits.h"          /* BIT(n), TST(w, n) */

void My_Feature(void)
{
    if (TST(lv_cam_err, 10))
        _putbit(1, lv_n_max_isa_err, 7);
    Calc_IVVT_Delay();
}
```

- **Names.** A function's link name is its upper-case name (A166 without `$CASE`):
  every function another module calls is declared once, in its directory's header
  (`custom/custom.h`: `void My_Feature(void) __asm__("MY_FEATURE");`), and the
  defining file includes that header too, so a declaration can't drift from its
  definition. Functions only the module uses are `static`.
- **No raw addresses.** Reach memory by name: RAM through `zone_syms.h`
  (`ZS_U8(name)`, `name__addr` for an array), the calibration through `cal.h`
  (`CAL_U8(name)`, `name__near`), and the application's constant tables through
  `tables.h` (`name__near`, through DPP1). A new table gets a label in
  `asw/sys/data_0xa0500.a66` and a line in `firmware/inc/tables.inc`. After the
  link the build checks that the two agree. Left as numbers: hardware registers
  without a name in `REG167.INC`, and some of the bootloader's own RAM.
- **RAM names.** A name in `zone_syms.inc` with an `;@a2l` line above it is the
  OEM's and is in the A2L; keep it. Names that end in an address (`g_xxxx`,
  `imob_xxxx`, `lv_maf_xxxx`) are placeholders from the disassembly: rename one
  when its use shows what it is, with `tools/rename_sym.py OLD NEW` (it also renames
  a function's link name and lists a renamed function in `tests/diff/renamed.txt`
  for the reference images). The image and the A2L must not change. The conventions
  so far: the software timers (0F93CH-0F994H) are `tmr_*`; a DTC record's fields are
  `dtc_rec_`, `dtc_abc_` (+1, the debounce counter), `dtc_done_` (+0AH, the flags)
  and `dtc_trip_` (+0CH) with the record's calibration name or its code
  (`dtc_done_p0140`); a word's high byte is `<word>_byte_1_`, as in the A2L; a
  value from the last call ends in `_prev`, a filter's input or output one and two
  steps back in `_z1` and `_z2`; the halves of a 32-bit value in `_lo` and `_hi`;
  a value read from a calibration table or counted to a limit takes the
  calibration's name (`ti_deac_cst` from `ip_ti_deac_cst__cycnr__tco`,
  `ctr_dly_is_ad` up to `c_dly_is_ad`); words of an array are `<name>_0_` ...
  as in the A2L.
- **Calls.** The convention is TASKING Classic: arguments in R12-R15, the result in
  R4 (R4:R5), R6-R9 callee-saved, R0 the user stack. `_near` makes a function
  `CALLA`/`RET` (callers in the same 64 KB segment only); the rest are far.
  A parameter in another register is `__attribute__((c166_regparam("R8")))`.
- **Flag bits** (0FD00H-0FDFFH, shared with the interrupts) are written with
  `_putbit(cond, word, bit)`, one `BSET`/`BCLR` each.
- **Limits** (`tools/cc.py` checks them): code only, no variables or constants of a
  module's own (RAM variables are the fixed-address ones in `zone_syms.h`); no calls
  into the C runtime (`___udivsi3` ...: use `_divu32()` and friends from
  `<c166.h>`); interrupt functions only as `_interrupt(-1)` without a stack.
- **Checking a change.** `tools/difftest.py` calls a function in two images in the
  simulator from the same random state and compares registers, RAM and the calls it
  makes; `tests/diff/` holds a test per module, run against the assembly each C
  module replaced. `tools/callers.py` says what a function's callers read after it
  returns (`--entry NAME`: what it reads on entry), which is what a change of
  registers or results must respect.

The compiler is pinned (`make clang`; `C166_CLANG` points the build at another
one). Problems found in it are written up in
[compiler-issues.md](docs/compiler-issues.md).

### Assembly modules

What stays assembly (the vector table, the page-28h trampolines and tables, the
interrupt handlers that switch register banks, the bootloader's cstart, see
[c-migration.md](docs/c-migration.md#stays-in-assembly)) is A166:

```asm
$MOD167
$SEGMENTED
$INCLUDE (REG167.INC)
$INCLUDE (zone_syms.inc)          ; RAM variables by name: state_ivvt, ...
$INCLUDE (cal.inc)                ; calibration labels: c_*, ip_*, ...
PUBLIC  My_Feature
EXTERN  Calc_IVVT_Delay:NEAR

S_MY_FEATURE SECTION CODE         ; one code section per module, placed by layout.txt
My_Feature:
        CALLS   SEG Calc_IVVT_Delay, SOF Calc_IVVT_Delay
        RETS
S_MY_FEATURE ENDS
        END
```

Code is relocatable: edit any module freely, add or remove instructions, and the
build moves whatever follows.

A short register or bit operand (`BSET CC25IC.07H`, `CMP T7,CC24`) names an extended
SFR only in an `EXTR` sequence; outside one the same address reaches the SFR 0E00H
above. openc166 warns about either mix-up (A110, A111) and the build prints them. As a
16-bit memory operand an ESFR needs its address-suffixed alias (`T7_F050`), or the
assembler picks the short form.

### Module layout

`firmware/layout.txt` lists the modules per 64 KB segment (regions A-F, RT) in
placement order; the build packs them back to back. `@0xADDR` jumps forward (the
stock layout has two such gaps), `*` is where unlisted modules go. If a module grows
and its region overflows, the build says by how much: move a module to another region
(F is empty). Two things tie modules to a segment:

- **Near calls and jumps** (`CALLA`, `JMPA`, `JMPR`, jump tables, offset-only
  pointers such as the interrupt handlers' resume addresses) reach only inside the
  current segment. 18 small groups of modules are joined this way (the comm/flash
  dispatcher and its commands, the EVAP diagnosis states, ...) and must share a
  segment. The build checks every near reference after linking (openc166 itself
  doesn't check this across modules).
- **Page 28h** (0xA0000-0xA3FFF) is reached through DPP1 with plain 16-bit addresses,
  so the modules there (header, vector trampolines, constant/jump tables, a few
  drivers) keep a fixed `AT` and aren't in `layout.txt`.

`make reloc` (`tools/reloc_scan.py`) lists numeric operands and data that point into
movable code: far pointers in data, segment/page immediates paired with an offset,
`JMPI` dispatches without a symbolic table, numeric pages. Everything has been made
symbolic (`SOF`/`SEG`/`POF`/`PAG` and labels); the few look-alikes that are really
constants carry `;@reloc-ok <why>`. Keep it at `open: none`: a numeric address into
code assembles fine and crashes on the car once the code moves.

`tools/layout_shuffle.py` writes a scrambled layout (every region reversed, some
modules moved to segment F) for testing that a build really relocates:
`python3 tools/build.py --layout build/test/layout_shuffled.txt -o build/test/opengk01_reloc.bin`.

- **`#DATA16`** forces the 4-byte immediate form where a 2-byte one would fit; the
  inherited code uses it everywhere because that kept its size. It no longer matters
  for addresses; new code doesn't need it. Use `#SOF label` (not `#DATA16 SOF label`)
  for a code offset: openc166 rejects `DATA16` with a relocatable label.

Other things to know:

- **Calibration and other paged data** is reached through a data page pointer (DPP).
  In C, `cal.h` gives each label as a value (`c_tia_max_diag`) and as a page:offset
  pair (`CAL_AT(ip_x)` from `rt.h`). In assembly, `cal.inc` holds physical
  addresses, and code names the page register explicitly:
  `MOVBZ R5, DPP0:c_n_di_cam_ctl_end_psn_ivvt`. In most of the application
  DPP0 = page 24h (0x90000, calibration), but some functions run with DPP0 = page 3
  (internal RAM). Check the DPP setup of the code you hook into.
- **Maps and axes** are passed to the runtime (`Get_IP_*`) as a page:offset pair,
  `R12` = offset, `R13` = page; in C
  `Get_IP_Byte_Y_Axis(CAL_AT(ip_maf_tps_diag_x), n_32)` and
  `Get_IP_Word_2D_Table(CAL_AT(ip_maf_tps_diag))`, in assembly:
  ```asm
          MOV R12,#DATA16 POF ip_maf_tps_diag_x   ; axis object
          MOV R13,#DATA16 PAG ip_maf_tps_diag_x
          MOVBZ R14,n_32                          ; axis input
          CALLS SEG Get_IP_Byte_Y_Axis, SOF Get_IP_Byte_Y_Axis
          MOV R12,#DATA16 POF ip_maf_tps_diag     ; curve / map data
          MOV R13,#DATA16 PAG ip_maf_tps_diag
          CALLS SEG Get_IP_Word_2D_Table, SOF Get_IP_Word_2D_Table
  ```
  An axis object is `[length N][N breakpoints]`. Axis labels are `<map>_x` / `<map>_y`
  when one map uses the axis (x/y in DAMOS input order `ip_<map>__<first>__<second>`),
  `ax_<DAMOS name>` or `ax_<input>_<addr>` when shared. `cal.inc` lists which maps use
  each axis. The routine named `Get_IP_*_Y_Axis` feeds the *first* map input (and
  every curve); `*_X_Axis` feeds the second.
- **Version strings** are bumped in `firmware/ids.txt`, not in the sources (see
  [Identification](#identification)). The CRC init values sit inside the ID strings, so
  the build's checksum fix takes care of any change.
- **Names are case-insensitive** in A166. A section named `MY_FEATURE` clashes with
  a label `My_Feature` (a C module's section is named after its file:
  `boost_estimate.c` -> `BOOST_ESTIMATE_PR`, so file names must be unique).
- **`%` starts an MPL macro call**, even inside a comment. Write `pct`.
- **Use `CALLS`/`JMPS` with `SEG x, SOF x`** to reach code in another 64 KB segment.
  `CALLA`/`JMPA` only work within the same segment (the build checks).
- **Checksums:** the Program zones follow the layout, so code anywhere in the
  application, including `custom/`, is covered by the ECU's checksum.

## Roadmap

- Custom calibration parameters in the free calibration space.
- Choose real file names; KWP/comm is probably split too finely (41 modules in `asw/comm/`).
- The calibration labels still named by an address in `cal/cal.inc`. Nothing
  references them, so the code can't say what they are; an A2L for this ECU could.
- The RAM variables still named by an address (`zone_syms.inc` comments each: most
  are only written or cleared).
- Confirm the DAQ lists and the checksum procedure (0x9001) in INCA on an ECU.

## K-Line performance

Diagnostic-session selector `0x05` requests 125000 baud on the 24 MHz C167.
The application ASC0 receive interrupt advances valid high-speed KWP response
payload echoes directly; headers, incoming requests, response checksums,
SMARTRA traffic and error handling keep the existing implementation.
`firmware/custom/kwp_fast_rx.a66` contains the handler. Its end symbol extends
the existing program checksum zone to protect the appended code.

With GKFlasher's echo-paced serial requests and negotiated 10 ms P3 floor,
three consecutive 64 KiB calibration reads on the OpenGK firmware completed 
in about 13.0 seconds (5050 B/s), matching the GK FL1 performance.
The firmware change is required; a host baudrate override alone does not make
the original 115200-baud preset generate 125000 baud.

Selector `0x06` accepts an unsigned, big-endian 24-bit baudrate. The custom
bootloader corrects the inherited high-byte/sign-extension bug without moving
its pinned code addresses. The existing achievable-rate calculation and request
limit remain. On the 24 MHz C167 with BRS=0, exact higher rates include 150000,
187500, 250000, 375000 and 750000 baud; 750000 is the UART divider's maximum.
Selector `0x05` remains 125000, including the GUI default.

With this custom firmware installed, GKFlasher's CLI can use the higher rate:

```powershell
python gkflasher.py --protocol kline --interface COM69 --desired-baudrate 0x06 --session-baudrate 750000 --read-calibration
```

Calibration reads on the OpenGK firmware complete in about 6.8 seconds (9,200 B/s) 
via a regular k-line FTDI adapter. Calibration writes complete in about 2.8 seconds (10,200 B/s).

The faster UART does not remove KWP's request pacing, per-frame turnaround or application 
scheduling, so its throughput still falls short of MTOS streaming, around (45,000 B/s).

`firmware/custom/kwp_program_rx.a66` accelerates incoming programming payloads in
protected boot2, so it remains available while the program region is erased.
It accelerates only high-speed TransferData (SID 0x36, active baudrate >= 107000).
At ordinary baudrates, and for diagnostics or MTOS RAM uploads, it keeps the
original receiver so boot housekeeping continues between bytes. During fast
TransferData it receives the flowing burst directly, then yields when input pauses. 
The existing header parser, frame checksum and flash driver remain in use. 
The boot checksum includes this extension. Its baud gate uses the active
32-bit diagnostic rate, so a UART divider value cannot enable the fast path
at an ordinary session speed.

The application publishes the `OGKKWP06` capability marker. GKFlasher samples
it before erase, while that region is readable, and uses paced headers followed
by one echo-confirmed USB burst for the rest of the frame. The paced prefix
is checked for excessive gaps before the payload and checksum are sent. A lost
TransferData acknowledgement is reported rather than blindly replaying a block
that may already have advanced the write cursor.
These changes are built into the custom firmware.

MTOS uses its own UART settings. GKFlasher's `--mtos-mode read-calibration`
streams at 750000 baud with CRC16 and returns to diagnostics automatically.
The same mode is available in the GUI MTOS dropdown. Its reader calculates CRC
while ASC0 transmits each byte, then drains the echo before continuing. This
overlap needs no extra RAM and preserves the CRC and flow-control protocol.

On this benchmark, two 64 KiB reads reached approximately 44-45 kB/s, versus
approximately 36 kB/s (before compression was introduced).

### Optional compressed KWP transfers

`firmware/custom/kwp_compression.a66` extends the existing SID 0x23, 0x34 and
0x36 handlers. Ordinary requests still use the original handlers. The application
publishes `OGKLZS01` at 0x0E5E14; compatible GKFlasher discovers it before erase.
The wrappers and codec live in protected boot2 and are included in its checksum.

Extended SID 0x23 requests carry address (3 bytes, big-endian), maximum decoded
length (2 bytes, big-endian) and `LZ`. Existing address/security tables validate
the entire range. Replies use six header bytes: `L`, codec (0 raw / 1 LZSS),
decoded length and CRC16/Modbus (both little-endian, CRC seed 0xFFFF), then data.
The firmware encodes at most 2048 input bytes into one ordinary KWP reply.

SID 0x34's vendor compression nibble 0xF explicitly selects the same block
format for SID 0x36. Bounded decode and CRC validation complete before invoking
the existing programming handler. Logical download counters, flash driver,
erase and final verification remain unchanged. Programming requires the already
enabled extended XRAM at 0xC400; otherwise the host falls back to raw download.

`firmware/custom/lzss_codec.inc` is a vendored copy of the core in GKFlasher's
`assets/lzss_codec.a66`, allowing each repository to build independently. Keep
the codec bodies identical when changing the format. Decode supports a 1 KiB
history; the ECU encoder bounds its search to 64 bytes to limit CPU work.
