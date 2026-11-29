# Compiler issues found by the C migration

Issues in openc166 and its C compiler (openc166-llvm) that the move to C runs
into; see [c-migration.md](c-migration.md). Each entry: what happens, a minimal
repro, what the firmware does meanwhile, and its state. Found with
openc166 0.6.0 and openc166-llvm at `465c5af` (clang 23.1.6); the states are
checked against openc166 0.7.3 and openc166-llvm 0.2.3, which the build pins.

| # | Issue | State |
|---|-------|-------|
| 1 | Near data assumes DPPn = n | fixed (0.7.0 / 0.2.0) |
| 2 | Case of names between C and assembly | fixed (0.7.0): OC15 explains |
| 3 | `EXTRN` types | fixed (functions 0.2.0, `char` variables 0.2.3) |
| 4 | Bit tests on fixed addresses | fixed (0.2.0) |
| 5 | 32/16 division | not a bug: `_divu32()` |
| 6 | Simulator writes clear the decode cache per byte | fixed (0.6.1) |
| 7 | Carry and borrow checks become a 0/1 value | fixed (0.2.1) |
| 8 | 16x16->32 multiply is MUL and MULU | fixed (0.2.2) |
| 9 | 32-bit signed overflow doesn't use V | fixed (0.2.2) |
| 10 | Compares with a memory operand load it first | fixed (0.2.3) |
| 11 | Compares the flags already hold | fixed (0.2.3) |

## 1. Near data assumes DPPn = n (blocker for C data)

**Component:** clang back end (small model).

The small model writes near data as `SOF name` and relies on DPPn = n, so a
16-bit address reaches the first 64 KB as it is. The application runs with
DPP0 = 24h, DPP1 = 28h, DPP2 = 25h, DPP3 = 3. Only page 3 (RAM, 0C000H-0FFFFH)
comes out right; a constant the compiler places in flash (`X_NC`, class
`CNEARROM`) or a variable outside page 3 is read from the wrong page, silently.

```c
static const unsigned char tab[4] = {1, 2, 3, 4};
unsigned char get(unsigned i) { return tab[i & 3]; }
/* MOVB RL1, [R1+#SOF _tab]: SOF of a flash address in segment 0BH goes
   through DPP0 = 24h, i.e. into the calibration */
```

Wanted: the DPP assignment as a compiler option (TASKING's locator knows it),
so near objects are addressed through the DPP that maps their page (A166's
`DPPn:name` / `POF`), and placement that keeps each near object in a mapped
page.

**Fix (openc166-llvm 0.2.0, openc166 0.7.0):** the compiler writes near data
as `NOF name`, and the linker turns that into the address through the DPP
that holds the page (`--dpp`, Python `dpps=`, clang `-mdpp=`); near sections
are placed only in pages a DPP holds. The asw link passes the application's
DPPs (`layout.ASW_DPP`). The repro now gives `MOVB RL4, [R12+#NOF _tab]`.

**Firmware:** C modules still define no data (`tools/cc.py` refuses data
sections), for reasons outside the compiler now: nothing initialises C RAM
(the startup is the OEM's), and the flash page that DPP1 holds (28h) is full.
`cal.h` keeps computing calibration addresses itself.

**State:** fixed.

## 2. Case of names between C and assembly modules

**Component:** openc166 (linker), C interop.

C output is `$CASE`; the firmware's assembly is not, so its PUBLIC names are
upper case in the link (as in Keil L166). A C reference to `Sat_Add_S16` does
not find the assembly's `Sat_Add_S16`:

```
error OC15 unresolved external 'Sat_Add_S16': no other module makes it PUBLIC or GLOBAL
```

The C side has to spell assembly names in upper case
(`__asm__("SAT_ADD_S16")`), and a C function called from assembly must be
exported in upper case too. This is Keil's rule, but the message doesn't say
why the name isn't found.

Wanted: OC15 naming the case-insensitive match ("... a module without $CASE
defines SAT_ADD_S16"). Possibly an option to match names from non-`$CASE`
modules without regard to case.

**Fix (openc166 0.7.0):**

```
error OC15 unresolved external 'Foo': b.a66 makes 'FOO' public: a module without
$CASE gives the linker its names in upper case, so spell it 'FOO' here
```

The firmware keeps the upper-case `__asm__` names; that is Keil's rule.

**State:** fixed.

## 3. `EXTRN f : NEAR` for functions called with `CALLS`

**Component:** clang back end.

Every external function is declared `EXTRN name : NEAR`, also when it is
called far (`CALLS SEG name, SOF name`) in the small model, including the
runtime's `___udivsi3`. A166 accepts it, but the type is wrong and would
matter for a generic `CALL` or a type check.

Variables get the wrong type too: `EXTRN LV_MAF_ERR : WORD` for an
`unsigned char`, where A166 has `BYTE`.

**Fix (openc166-llvm 0.2.0):** functions are `EXTRN name : FAR`. A `char`
variable is still `EXTRN name : WORD`.

**State:** functions fixed; the `char` variable type is open, cosmetic.

## 4. Bit tests on fixed addresses load the word first

**Component:** clang back end (code size).

```c
#define flags (*(volatile unsigned char *)0xFD7AU)
if (flags & 0x04) ...        /* MOVBZ R4, 0FD7AH ; JNB R4.2, ... */
flags &= ~0x01;              /* MOV R4, #0FEH ; ANDB 0FD7AH, RL4 */
```

0FD00H-0FDFFH (and the bit-addressable SFRs) can be tested and changed in
place: `JNB 0FD7AH.2, ...`, `BCLR 0FD7AH.0`. The word version of the same
`&= ~1u` does give `BCLR`, the byte one doesn't. `_getbit()` on such an
address is worse: its inline assembly prints the address as a negative
number (`BMOV R4.0, -752.2` for 0FD10H) and then compares.

The assembly this replaces uses `JB`/`BSET`/`BCLR` everywhere, so this costs
size in every module. A read-modify-write of a non-volatile flag word compiles
to `MOV`, `OR`, `MOV` and is not atomic with respect to interrupts: the
generated headers make the bit-addressable RAM volatile for that reason.

**Fix (openc166-llvm 0.2.0):** `JNB 0FD7AH.2`, `BCLR 0FD7AH.0`,
`BSET 0FD7AH.7`, including the odd byte of a word (`JB 0FD42H.11` for bit 3 of
0FD43H). `_getbit()` gives `MOV`, `SHR`, `AND` (a `BMOV` would be shorter).

The compiler sees this only where it knows the address: `ZS_TEST`, `ZS_SET`
and `ZS_CLR` in `zone_syms.h` go through `name__addr` instead of the
`extern`, whose address only the linker knows.

**State:** fixed.

## 5. 32/16 division

Not a compiler bug: `(unsigned)(x / y)` with a 32-bit `x` calls `___udivsi3`
(32/32), since `DIVLU` traps nothing but gives an undefined result when the
quotient overflows 16 bits, and the compiler can't prove it doesn't. Use the
`_divu32()` intrinsic, which is `DIVLU`, where the code has checked the range
(as the assembly does).

## 6. Simulator memory writes clear the decode cache per byte

**Component:** openc166 simulator (`oc166_sim_write`).

`Simulator.write()` pokes byte by byte, and every poke cleared the whole decode
cache; a poke into a ROM image also copied the whole image. Seeding the 15.5 KB
of RAM for one differential test call took 8.3 s.

**Fix (openc166 `11cd757`, after 0.6.0):**
`Machine::poke()` writes a block and clears the cache once; `Rom::poke8` copies
the image only while a snapshot still shares it, as `Flash` already did. The
same write takes 1.5 ms; snapshots still restore the original contents.

**State:** fixed in openc166 0.6.1. The differential tests (`make difftest`)
take about 2 minutes.

## 7. Carry and borrow checks become a 0/1 value first

**Component:** clang back end (code size). Seen in `custom/boost_estimate.c`.

```c
sum = flow + ofs;
if (sum < flow) return;              /* unsigned overflow */
```

compiles to

```
ADD  R1, R3
MOV  R2, #1
CMP  R1, R3
JMP  cc_ULT, L1
MOV  R2, #0
L1: JB R2.0, exit
```

where `ADD R1, R3` / `JMP cc_C, exit` does it. The same happens to
saturating subtraction, `d = a > b ? a - b : 0`: a `SUB`, a materialised
compare, `CMP R5, #0` and a conditional move, instead of `SUB` / `JMP cc_NC` /
`MOV Rd, #0`. Both patterns are all over the firmware (saturating math is
what `asw/rt/rt_sat` is). Also seen: `MOV R2, #0` / `ADDC R3, R2` for
`ADDC R3, #0`.

**Fix (openc166-llvm 0.2.1):** carry and overflow tests branch on the flags,
and the saturating operations are lowered directly:

```
s = a + b; if (s < a) ...       ADD R4, R13 / JMP cc_NC, L / MOV R4, #65535
a > b ? a - b : 0               SUB R4, R13 / JMP cc_NC, L / MOV R4, #0
a + (unsigned long)b            ADD R4, R14 / ADDC R5, #0
__builtin_add_overflow (int)    ADD R12, R13 / MOV R4, #32767 / JMP cc_V, L
```

The 8-bit and 32-bit forms come out the same way.

**State:** fixed.

## 8. A 16x16->32 multiply is two multiplies

**Component:** clang back end (code size, speed). Seen in `asw/rt/rt_sat.c`.

```c
unsigned long mul(unsigned a, unsigned b) { return (unsigned long)a * b; }
```

compiles to

```
MUL  R13, R12 / MOV R4, MDL / MULU R13, R12 / MOV R5, MDH
```

where one `MULU R13, R12` gives both halves in MDL and MDH. The low half
comes from a 16-bit `mul` and the high half from `mulhu` (UMUL_LOHI and
SMUL_LOHI are Expand), so the two are never combined. Wanted: UMUL_LOHI and
SMUL_LOHI lowered to one MULU or MUL that reads both MD registers.

Related: `p == 0` on the product ORs the two halves (`MOV R1, MDL / OR R1, R5 /
CMP R1, #0`), where MULU has already set Z for the 32-bit result; the
assembly branches on it (`MULU R13, R14 / JMPR cc_EQ`). Every interpolation
step in the runtime does this.

**Fix (openc166-llvm 0.2.2):** one `MULU` (or `MUL`) gives both halves, and a
test of the product for 0 branches on its Z flag:

```
MULU R14, R4 / JMP cc_EQ, L / MOV R4, MDL / MOV R5, MDH
```

**State:** fixed.

## 9. 32-bit signed overflow is computed, not taken from V

**Component:** clang back end (code size). Seen in `asw/rt/rt_sat.c`
(`Sat_Add_S32`).

```c
long r; if (__builtin_add_overflow(a, b, &r)) ...   /* long a, b */
```

compiles to `ADD / ADDC`, then `XOR / XOR / CPL / AND` and a `JB R13.15` on
the result: the sign rule for overflow, worked out by hand. After `ADDC` the
V flag is the overflow of the 32-bit add, so `ADD R12, R14 / ADDC R13, R15 /
JMPR cc_V` does it, as the assembly does. The 16-bit form uses V since 0.2.1;
this is the 32-bit (ADD32 pseudo) form. Also seen: `JB R13.15` twice on the
same bit, for the two halves of the result.

**Fix (openc166-llvm 0.2.2):** `ADD / ADDC / JMP cc_V`. `Sat_Add_S32` is now
24 bytes, 8 less than the assembly.

**State:** fixed.

## 10. Compares with a memory operand load it into a register first

**Component:** clang back end (code size). Seen in `asw/evap/evap_ratio.c`.

```c
if (tam < c_tam_min_evap_rbm) return;          /* unsigned char, both */
if (t_ast_evap_rbm >= c_t_ast_evap_rbm) ...    /* unsigned int, both */
```

compiles to

```
MOVBZ R4, NOF TAM / MOVBZ R5, 364H / CMP R4, R5 / JMP cc_ULT, ...
MOV   R4, NOF T_AST_EVAP_RBM / MOV R5, 6C8H / CMP R4, R5 / JMP cc_UGE, ...
```

C166 compares a register with memory directly: `CMP R4, 6C8H` for words,
and `CMPB RL4, 364H` for bytes (the assembly uses
`MOVB RL4, tam / CMPB RL4, DPP0:c_tam_min_evap_rbm`). That saves 2 bytes per
word compare and 4 per byte compare (no `MOVBZ`, no zero extension of either
side). Also after a call returning a byte: `MOVBZ R4, RL4` before the
compare, where `CMPB RL4, mem` needs nothing. Comparisons against
calibration values are everywhere in the firmware.

Wanted: `CMP Rn, mem` and `CMPB RLn, mem` folded into the compare-and-branch
(and select) pseudos, and byte compares done as `CMPB` when both sides are
zero- or sign-extended bytes.

**Fix (openc166-llvm 0.2.3):** `CMP R4, 6C8H` for words, `CMPB RL4, 364H`
for bytes. `Calc_Evap_RBM_Cond` is now 88 bytes and runs exactly as many
instructions as the assembly (it was 104 bytes, 26 % more instructions).

**State:** fixed.

## 11. Compares whose result the flags already hold

**Component:** clang back end (code size, speed). Seen in `asw/rt/rt_sat.c`
with 0.2.2.

A `MOV` sets N and Z for the value it moves, and a conditional jump leaves
the flags alone, but the back end compares again in both cases:

```
MOV R5, MDH / CMP R5, #0 / JMP cc_EQ, L      ; Interp_U16, Interp_S16
CMP R14, R13 / JMP cc_ULE, L2 / ...          ; Interp_Lin_U32, Interp_Lin_S32
L2: CMP R14, R13 / JMP cc_NE, L4             ;   the same compare again
```

`MOV R5, MDH / JMP cc_EQ` does the first (the `hi == 0` test of the
interpolation step, from `unsigned hi = p >> 16; if (hi == 0)`). In the
second, the first compare's flags give the `==` case too: `JMP cc_UGT` to the
add, `JMP cc_EQ` to the equal case, fall through to the subtract. 2 bytes per
`CMP Rn, #0` after a `MOV` (each interpolation step has two), 2 bytes per
repeated compare. Comparisons with 0 after a load are common in the firmware
(`MOV R4, x / JMPR cc_Z`).

Wanted: `CMP Rn, #0` dropped when the instruction that defined Rn already set
N/Z for it (MOV, and the ALU instructions, which also set C/V: those are fine
for `==`/`!=` and signed `<`/`>=` against 0); and a compare with the same
operands as one whose flags are still live (nothing in between writes PSW)
reused instead of repeated.

**Fix (openc166-llvm 0.2.3):** `MOV R5, MDH / JMP cc_EQ`, and the second
compare is gone (`JMP cc_ULE, L2 / ... L2: JMP cc_NE, L4`).

**State:** fixed.

## Phase 1 measurements: `custom/boost_estimate`

- Assembly 184 bytes, C 178. The assembly saved and restored R4-R6, PSW and
  the MD registers (26 bytes) where the TASKING convention doesn't need it;
  without that, the C is about 20 bytes larger, from issues 4 and 7.
- Differential test: 5000 random runs, identical RAM; 1 % fewer instructions.
- `_divu32()` gives the `DIVLU` the assembly used.
- With openc166-llvm 0.2.0 (issue 4 fixed, flags through their addresses):
  162 bytes, 12 % fewer instructions than the assembly.
- With openc166-llvm 0.2.1 (issue 7 fixed): 138 bytes, 26 % fewer
  instructions. That is about 20 bytes less than the assembly without its
  register saves.

## Phase 2 measurements: `asw/rt/rt_sat`

openc166-llvm 0.2.3 (0.2.1 in brackets where it differed). 14 functions,
3000 differential runs each, identical results.

| Function | asm | C | Note |
|----------|----:|--:|------|
| Sat_Add_S32 | 32 | 24 (42) | issue 9, fixed |
| Sat_Add_S16 | 16 | 14 | |
| Sat_Add_S8 | 28 | 26 (36) | BCMP since 0.2.3 |
| Sat_Add_S16_v2 | 20 | 26 | |
| Add_Clamp_U8 | 22 | 22 | |
| Sat_Add3_U16 | 18 | 20 | |
| Sat_Add_U8 | 16 | 14 | |
| Add_r12_r13_Return_r4 | 14 | 12 | |
| Sat_Add_U32 | 20 | 20 | |
| Sat_Add_U16 | 16 | 14 | |
| Interp_U16 | 56 | 72 (88) | issues 8, 11 fixed |
| Interp_S16 | 56 | 72 (88) | issues 8, 11 fixed |
| Interp_Lin_U32 | 42 | 54 (60) | issues 8, 11 fixed |
| Interp_Lin_S32 | 42 | 54 (60) | issues 8, 11 fixed |
| **Total** | **398** | **444** (516) | |

The saturating adds are within a few bytes of the assembly (smaller for the
unsigned ones). With 0.2.1 the interpolation steps were 30-60 % larger and
ran about 75 % (16-bit) and 37 % (32-bit) more instructions; with 0.2.3 they
are 29 % larger and run 33 % and 21 % more. Most of what is left is the two
branches each keeping their own copy of the tail. `Sat_Add_S8` tests bits 8
and 7 with `BCMP` since 0.2.3 (26 bytes, 2 less than the assembly). Computing the step once instead
of in both branches makes `Interp_U16` 18 bytes smaller but 35 % slower, so
the module keeps the branches.

## Phase 3 measurements

openc166-llvm 0.2.3 (0.2.1 in brackets where it differed).

| Module | asm | C | Differential runs |
|--------|----:|--:|-------------------|
| `ar/ar_amp` | 130 | 134 | 5 functions x 300 |
| `evap/evap_ratio` | 116 | 118 (134) | 3000 + 300; `Calc_Evap_RBM_Cond` equal to the assembly since issue 10 |
| `scc/scc_eff_2` | 148 | 126 | 3000 + 300 |

Bit-addressable flags compile to single `JB`, `BSET` and `BCLR`
instructions, as in the assembly, so no flag update can be split by an
interrupt.

