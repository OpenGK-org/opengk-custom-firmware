# Compiler issues found by the C migration

Issues in openc166 and its C compiler (openc166-llvm) that the move to C runs
into; see [c-migration.md](c-migration.md). Each entry: what happens, a minimal
repro, what the firmware does meanwhile, and its state. Found with
openc166 0.6.0 and openc166-llvm at `465c5af` (clang 23.1.6); the states are
checked against openc166 0.7.44 and openc166-llvm 0.2.35, which the build pins
(a state's version is the release that fixed it).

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
| 12 | `_huge` reads don't use `[Rw+#data16]` | fixed (0.2.5) for 16-bit offsets (`_shuge`, `_mkhp`, `_mkfp`) |
| 13 | `_far` is linear: page/offset conversion and 32-bit arithmetic | fixed (0.2.5): `EXTP` for `_mkfp`, `_shuge` |
| 14 | Bytes zero-extended twice, compared as words | fixed (0.2.5); see 17 |
| 15 | A search loop keeps two induction variables | fixed (0.2.5); see 16 |
| 16 | A search loop copies its position to reuse it after the loop | fixed (0.2.6) |
| 17 | A byte compare leaves a dead zero-extension in the loop | fixed (0.2.6) |
| 18 | Rounding a product to its high word is a 32-bit add | fixed (0.2.6) |
| 19 | Equality after a byte search loop is compared again | fixed (0.2.8) where the branch follows the loop |
| 20 | A word value holds a byte register; the byte loads take R6 | fixed (0.2.11; `MOV MDL, ZEROS` in 0.2.8) |
| 21 | `y1 >= y0 ? y1 - y0 : y0 - y1` compares before it subtracts | fixed (0.2.10) |
| 22 | Memory operands tie up R1-R3: a long-lived pointer can be spilled | fixed (0.2.11) |
| 23 | No quotient and remainder from one division; MD reloaded | fixed (0.2.9); MD as an operand when read once (0.2.10) |
| 24 | A variable 32-bit shift calls `___lshrsi3` | fixed (0.2.9); a count known below 16 still tests bit 4 |
| 25 | A conditional `+1` becomes a 0/1 value added | fixed (0.2.9); negated, still a value |
| 26 | `__builtin_add_overflow` with a constant compares instead of using C | fixed (repro 0.2.9, `Div_Ratio_U8_Sat` 0.2.27) |
| 27 | An `\|\|` of an overflow check and compares becomes a 0/1 value | fixed (0.2.9) |
| 28 | A 32-bit compare becomes a 0/1 value built from two word compares | fixed (0.2.10) |
| 29 | `if (c) x = sel1; else x = sel2;` computes both selects | fixed (0.2.10) |
| 30 | Unsigned `\|a - b\|` becomes two saturating subtracts ORed | fixed (0.2.10) |
| 31 | `abs` is branch-free (`ASHR`/`XOR`/`SUB`) where `NEG` on N is shorter | fixed (0.2.10) |
| 32 | Bits 8-23 of a product are shifted out of MDL/MDH, not moved as bytes | fixed (0.2.11) |
| 33 | Setting or clearing a flag bit by a condition is a read-modify-write of the word (not atomic) | fixed (0.2.11) |
| 34 | No way to return a flag in PSW.USR0 | available (0.2.11, improved 0.2.12) |
| 35 | A `_Bool` result decided by an early return is built as 0/1 values and the conditions tested again | fixed (0.2.26) |
| 36 | A constant used before and after a call is kept in a callee-saved register (saved and restored) instead of loaded again | fixed (0.2.26) |
| 37 | `__builtin_clz` is a 30-instruction bit sequence, not `PRIOR` | fixed (0.2.26) |
| 38 | Every simulator `write` and snapshot `load` costs about 0.4 ms, whatever its size | fixed (openc166 0.7.35) |
| 39 | The same constant stored to one of two variables becomes a store through a selected address | fixed (0.2.31) |
| 40 | Timer T1 keeps counting with T01CON = 0, and `sfr["T1"]` reads 0 | fixed (openc166 0.7.44) |
| 41 | No way to pass a parameter or take a result in a register other than R12-R15 / R4 | open |
| 42 | A `_huge` access at an address + 2 stays in the segment (no carry into it) | fixed (0.2.42) |
| 43 | `_divu32` by a zero-extended byte calls `___udivsi3` instead of one `DIVLU` | fixed (0.2.43) |
| 44 | A call through a constant function address goes through `___c166_icall` | fixed (0.2.45) |
| 45 | `_putbit` on an `_esfr` emits no `EXTR` | fixed (0.2.44) |
| 46 | `_bfld` emits a no-op `BFLDL`/`BFLDH` for the byte its mask leaves alone | fixed (0.2.46) |
| 47 | `_using(bank)` prints `0xFC56 REGDEF R0-R15`, which the assembler rejects | fixed (0.2.47) |
| 48 | An interrupt function with inline assembly saves MDC/MDH/MDL it doesn't use | fixed (0.2.47) |
| 49 | The 5WY19 board has no flash behind CS1: the bootloader can't erase or program | fixed (openc166 0.7.76) |
| 50 | A far read with a constant segment loads the segment into a register every iteration (EXTS Rn), and copy loops address base + index | fixed (0.2.48) |
| 51 | clang crashes (SIGSEGV) in the branch relaxation pass on the bootloader's 31H handler | fixed (0.2.52) |
| 52 | A `c166_regparam` in a callee-saved register, passed on unchanged, is saved and restored and blocks the tail call | open |
| 53 | A constant used as an operand after a call is kept in a callee-saved register (issue 36 covers arguments only) | open |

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

## 12. Reads through `_huge` pointers don't use `[Rw+#data16]`

**Component:** clang back end (code size, speed). Seen in `asw/rt/rt_ip2d.c`
(openc166-llvm 0.2.3).

```c
unsigned disp(const unsigned _huge *p) { return p[1] + p[3]; }
unsigned near_disp(const unsigned *p) { return p[1] + p[3]; }
```

The near version uses the displacement (`MOV R5, [R12+#2] / MOV R4,
[R12+#6]`); the `_huge` one copies the pointer, adds to both words and
extends each read on its own:

```
MOV R4, R12 / MOV R5, R13 / ADD R4, #2 / ADDC R5, #0 / EXTS R5, #1 / MOV R5, [R4]
ADD R12, #6 / ADDC R13, #0 / EXTS R13, #1 / MOV R4, [R12]
```

`EXTS` overrides the segment of the long and indirect accesses in the next 1-4
instructions, `[Rw+#data16]` included, and the assembly uses that
(`EXTP R12, #2 / MOV R5, [R1+] / MOV R2, [R1]`). Wanted:
`EXTS R13, #2 / MOV R5, [R12+#2] / MOV R4, [R12+#6]`. The carry into the
segment is the one thing that differs from near code; see issue 13 for
objects that don't cross a segment, where there is none.

**State:** fixed in openc166-llvm 0.2.5 for addresses whose offset is 16-bit:
`_shuge` pointers (`EXTS R13, #2 / MOV R5, [R12+#2] / MOV R4, [R12+#6]`),
and reads through `_mkhp(sof + k, seg)` and `_mkfp(pof + k, pag)`, which use
the displacement and share one `EXTS`/`EXTP`. A `_huge` or `_far` pointer
still adds into both words (`ADD / ADDC`), because the object may cross a
segment; that's what `_huge` means.

## 13. `_far` is a linear address: every page/offset pair is converted, and its arithmetic is 32-bit

**Component:** clang back end (design; code size, speed). Seen in
`asw/rt/rt_ip2d.c`.

The firmware's table descriptors hold page offset and page, TASKING's `_far`
layout; the assembly reads through `EXTP Rpag, #n` with the offset as it is.
Here `_far` has the `_huge` layout (the guide explains why), so building one
from the pair costs a conversion each time:

```c
unsigned far_rd(unsigned off, unsigned pag) { return *(const unsigned _far *)_mkfp(off, pag); }
/* MOV R4, R13 / SHR R4, #2 / SHL R13, #14 / AND R12, #16383 / OR R12, R13
   EXTS R4, #1 / MOV R4, [R12]          where EXTP R13, #1 / MOV R4, [R12] does it */
```

and stepping through a table is 32-bit, a carry into the segment on every
step:

```c
do p--; while (x < *p);                 /* const unsigned _huge *p */
/* ADD R12, #65534 / ADDC R13, #65535 / EXTS R13, #1 / MOV R4, [R12] / CMP / JMP */
```

`rt_ip2d.c` avoids the 32-bit arithmetic by keeping 16-bit offsets and
building a pointer for each read (`_mkhp(sof, seg)`, the segment fixed), but
not the conversion: two per call, about 28 bytes of each 2D lookup.

Wanted, either:

- `_far` as in TASKING: page offset and page, read with `EXTP`, arithmetic on
  the 14-bit offset only (a `_far` object lies within one page). Code that
  passes `_far` pointers to TASKING-built modules would then get the same bits
  too.
- or `_shuge` as in TASKING: an object within one segment, so arithmetic on
  the 16-bit offset only, read with `EXTS`. (Today `_shuge` is `_huge`.)

Either removes the `ADDC`s of issue 12 as well.

**State:** fixed in openc166-llvm 0.2.5: a read through `_mkfp(pof, pag)` is
`EXTP Rpag, #n` with the offset as it is (`EXTP R13, #1 / MOV R4, [R12]`),
and `_shuge` is an object within one segment, with 16-bit arithmetic.
`_far` pointers themselves keep the linear layout. `rt_ip2d.c` now reads the
descriptors' page/offset pairs with `_mkfp`: no conversion is left.

## 14. Bytes are zero-extended twice, and compared as words

**Component:** clang back end (code size). Seen in `asw/rt/rt_ip2d.c`.

Two table bytes read through a `_huge` pointer, then passed on as `unsigned`:

```
MOVB RL4, [R4] / MOVBZ R4, RL4 / MOVBZ R2, RL4      ; the second MOVBZ copies R4
MOVB RL5, [R3] / MOVBZ R5, RL5 / MOVBZ R5, RL5      ; the same instruction twice
```

`MOV R2, R4` would do for the first (or nothing, using R4); the repeated
`MOVBZ R5, RL5` is a no-op. Also, two bytes are compared as words after
zero-extending both (`MOVBZ R5, RL5 / MOVBZ R4, RL4 / CMP R4, R5`), where
`CMPB RL4, RL5` needs neither; issue 10's fix does this for memory operands,
not for two registers:

```c
unsigned bytes(const unsigned char _huge *p, unsigned x)
{ unsigned char a = p[0], b = p[1]; x &= 0xFF; return x < a ? a : b - a; }
```

**State:** fixed in openc166-llvm 0.2.5: one `MOVBZ` per byte, and
`CMPB RL4, RL5` for the repro. What's left in a loop is issue 17.

## 15. A search loop keeps two induction variables

**Component:** LLVM loop strength reduction for C166 (code size, speed). Seen
in `asw/rt/rt_ip2d.c`.

The breakpoint search walks down an axis and afterwards uses the position as
an index into the table (`d += p - first`):

```c
do { p -= 2; a = rd(seg, p); } while (x < a);   /* unsigned p, 16-bit offsets */
```

The loop alone is fine (`SUB R4, #2 / EXTS / MOV R5, [R4] / CMP / JMP`), but
with the index used after it, the loop counts two registers down and adds
them for every read:

```
SUB R13, #1 / MOV R12, R13 / ADD R12, R3 / EXTS R4, #1 / MOVB RL6, [R12]
SUB R2, #1 / ... CMP / JMP cc_ULT
```

and the exits rebuild the index with `CPL R1 / ADD R10, R1 / ADD R10, R12`.
One register (`p`) is enough: the index is `p - first` after the loop.
The step is 9 instructions, 3 of them for the second induction variable
(`MOV R12, R13 / ADD R12, R3 / SUB R2, #1`); the assembly does it in 3
(`SUB R1, #2 / CMP R13, [R1] / JMPR cc_C`), with DPP0 and a memory
compare.

**State:** fixed in openc166-llvm 0.2.5: the loop counts one register and the
index is rebuilt after it. One extra instruction per step is left, issue 16.

## 16. A search loop copies its position to reuse it after the loop

**Component:** LLVM loop strength reduction for C166 (speed). Seen in
`asw/rt/rt_ip2d.c` (openc166-llvm 0.2.5).

The search reads the breakpoint after the one it stops at (`p + 2`) once,
after the loop. LSR keeps the position before each step in a second register
for it, a `MOV` on every step, where one `ADD` (or a displacement) after the
loop would do:

```c
unsigned next(unsigned pag, unsigned p, unsigned x)
{
    unsigned a;
    do { p -= 2; a = *(const unsigned _far *)_mkfp(p, pag); } while (x < a);
    return *(const unsigned _far *)_mkfp(p + 2, pag) - a;
}
```

```
?LBB0_1: MOV R4, R13 / SUB R13, #2 / EXTP R12, #1 / MOV R5, [R4+#65534]
         CMP R14, R5 / JMP cc_ULT, ?LBB0_1
         EXTP R12, #1 / MOV R4, [R4]
```

Wanted: `SUB R13, #2 / EXTP R12, #1 / MOV R5, [R13] / CMP / JMP` in the loop
and `MOV R4, [R13+#2]` after it: 5 instructions a step, not 6. The four 2D
lookups have this loop.

**State:** fixed in openc166-llvm 0.2.6. Uses of the position after the
loop are rewritten from the stepped value (`p + 2` becomes the stepped `p`
plus 2), and a constant folds into `[Rw+#data16]` only when every user is a
far access, so the loop is `SUB R13, #2 / EXTP / MOV R5, [R13] / CMP / JMP`
and the read after it `MOV R4, [R13+#2]`.

## 17. A byte compare leaves a dead zero-extension in the loop

**Component:** clang back end (code size, speed). Seen in
`asw/rt/rt_ip2d.c` (openc166-llvm 0.2.5).

```c
unsigned bsearch8(unsigned pag, unsigned p, unsigned x, unsigned y, unsigned z)
{
    unsigned a;
    x &= 0xFF;
    do { p -= 1; a = *(const unsigned char _far *)_mkfp(p, pag); } while (x < a);
    return p + y + z + x;
}
```

```
?LBB1_1: EXTP R12, #1 / MOVB RL1, [R13+#65535] / MOVBZ R1, RL1
         SUB R13, #1 / CMPB RL1, RL4 / JMP cc_UGT, ?LBB1_1
```

The compare is `CMPB`, so the `MOVBZ R1, RL1` is dead. In the byte-axis 2D
lookups, where more registers are live, `x` lands in R10, which has no byte
half: the compare stays `MOVBZ R6, RL6 / CMP R10, R6`, and R6 has to be saved
and restored for it. Wanted: no `MOVBZ`, and the bytes in registers that
have byte halves (R0-R7) when they're compared as bytes.

**State:** fixed in openc166-llvm 0.2.6. A far byte compared with `CMPB` is
loaded with `MOVB` alone; other users get the extension, which moves out of
the loop. `x &= 0xFF` compares as the byte of `x`.

## 18. Rounding a product to its high word is a 32-bit add

**Component:** clang back end (code size, speed). Seen in `asw/rt/rt_ip2d.c`
and `asw/rt/rt_ip3d.c` (openc166-llvm 0.2.5), in every interpolation step.

```c
unsigned rnd(unsigned y, unsigned a, unsigned b)
{
    return y + (unsigned)(((unsigned long)a * b + 0x8000U) >> 16);
}
```

```
MULU R14, R13 / MOV R5, MDL / MOV R4, MDH / ADD R5, #32768 / ADDC R4, #0 / ADD R4, R12
```

Adding 8000H and keeping the high word is the high word plus bit 15 of the
low one. The assembly gets bit 15 into the carry by adding MDL to itself and
adds it with the high word in one go: `ADD MDL, MDL / ADDC R12, MDH` (the
lookups do `ADD MDL, 0FE0EH / ADDC R4, MDH_FE0C`), 2 instructions where the C
has 4, and no registers. Wanted: that, or `MOV R5, MDL / ADD R5, R5 / ADDC
R12, MDH`. A 2D lookup has one such step, a 3D lookup up to three.

**State:** fixed in openc166-llvm 0.2.6. `y + ((a * b + 8000H) >> 16)` (and
`y -`, signed, and without `y`) is `MUL(U) / ADD MDL, 0FE0EH / ADDC y, MDH`,
as in the assembly.

## 19. Equality after a byte search loop is compared again

**Component:** clang back end (code size, speed). Seen in
`asw/rt/rt_axis.c` (openc166-llvm 0.2.6).

```c
#define RD8(pag, o) (*(const unsigned char _far *)_mkfp((o), (pag)))
unsigned eq8(unsigned pag, unsigned p, unsigned x)
{
    unsigned a;
    x &= 0xFF;
    do { p -= 1; a = RD8(pag, p); } while (x < a);
    return x == a ? 0 : p;
}
```

```
?LBB0_1: SUB R13, #1 / EXTP R12, #1 / MOVB RL4, [R13]
         CMPB RL5, RL4 / JMP cc_ULT, ?LBB0_1
         MOVBZ R1, RL4 / MOV R4, #0 / CMP R5, R1 / JMP cc_EQ, ?LBB0_4
```

The loop leaves on the `CMPB`, whose Z flag already says whether `x == a`.
The word version branches on it (`JMP cc_ULT` then `JMP cc_NE`); the byte
version zero-extends `a` and compares again as words. Wanted: `JMP cc_EQ`
straight after the loop, as the assembly does (`JMPR cc_C` / `JMPR cc_EQ`),
with the `MOV R4, #0` after the branch (MOV sets Z).

**State:** fixed in openc166-llvm 0.2.8 where the branch is the first thing
after the loop: the loop compares in memory (`EXTP R13, #1 / CMPB RL3, [R1]`),
the compare after it takes the same form and is left out, and the byte is
read once after the loop where it is used. All the axis lookups have this
shape. Still open for the repro above, where the select's `MOV R4, #0` comes
between the loop and the compare and destroys Z, so the `EXTP` / `CMPB` is
done again (without the `MOVBZ` and word compare of 0.2.6).
Fixed for the repro in openc166-llvm 0.2.11: the select's `MOV R4, #0`
goes onto the edge that needs it (`JMP cc_ULT` / `JMP cc_NE` / `MOV R4, #0`
/ `RETS`), and two selects on the same condition share one branch, so the
loop's `CMPB` serves.

## 20. A word value holds a byte register; the byte loads take R6

**Component:** clang back end (register allocation). Seen in
`asw/rt/rt_axis.c`, `Get_IP_Byte_X_Axis` (openc166-llvm 0.2.6).

```c
#define RD8(pag, o) (*(const unsigned char _far *)_mkfp((o), (pag)))
void bx(unsigned off, unsigned pag, unsigned x)
{
    unsigned n = RD8(pag, off), first = off + 1, p = off + n, a, f = 0;
    x &= 0xFF;
    a = RD8(pag, p);
    if (x < a) {
        if (x <= RD8(pag, first)) { p = first; goto out; }
        do { p -= 1; a = RD8(pag, p); } while (x < a);
        if (x != a)
            f = _divu32((unsigned long)(x - a) << 16, RD8(pag, p + 1) - a);
    }
out:
    *(unsigned char *)0xF517 = p - first;
    *(unsigned char *)0xF518 = n;
    *(unsigned *)0xF8C0 = f;
}
```

`n` is used only at the end, but it stays in R4 the whole time. With
R1-R5 taken, the byte loads in the loop (`MOVB RL6, [R5]`) go to R6, which
has to be saved and restored (`MOV [-R0], R6` ... `MOV R6, [R0+]`), while
R10-R12 are free (R12, `off`, is dead after the copy into R5). Wanted:
values not compared or stored as bytes in R10-R12, so that the byte values
get R1-R5 and no callee-saved register is needed. The same function also sets
MDL with `MOV R10, #0 / MOV MDL, R10` where `MOV MDL, ZEROS` is one
instruction (fixed in 0.2.8: `_divu32` and friends load a constant half of
the dividend as `ZEROS` or `#n`).

`Get_IP_Byte_3D_Table` (`asw/rt/rt_ip.c`) has the same: the fraction stays
in R5 for the whole lookup, and the byte loads take R6.

**State:** fixed in openc166-llvm 0.2.11: R6 and R7 cost a use in the
register allocator, so the long-lived value moves to R10-R15 and the byte
loads take R1-R5; the repro saves no register (`Get_IP_Byte_X_Axis` and
`Get_IP_Byte_3D_Table` 2 instructions shorter each).

## 21. `y1 >= y0 ? y1 - y0 : y0 - y1` compares before it subtracts

**Component:** clang back end (code size, speed). Seen in `ip_lerp`
(`asw/rt/ip.h`), so in every table lookup (openc166-llvm 0.2.6).

```c
unsigned lerp(unsigned y0, unsigned y1, unsigned f)
{
    unsigned long p;
    if (y1 >= y0) {
        p = (unsigned long)(y1 - y0) * f;
        return y0 + (unsigned)((p + 0x8000U) >> 16);
    }
    p = (unsigned long)(y0 - y1) * f;
    return y0 - (unsigned)((p + 0x8000U) >> 16);
}
```

```
        MOV R4, R12 / CMP R13, R4 / JMP cc_UGE, ?LBB0_2
        MOV R5, R4 / SUB R5, R13 / MULU R5, R14 / ADD MDL, 0FE0EH / SUBC R4, MDH / RETS
?LBB0_2: SUB R13, R4 / MULU R13, R14 / ADD MDL, 0FE0EH / ADDC R4, MDH / RETS
```

The assembly subtracts once and lets the borrow choose:
`SUB R2, R4 / JMPR cc_NC, up / NEG R2`, 2 instructions on the way up and 3
down, where the C has 3 and 4 (the compare, and on the way down a copy to
keep `y0`). Wanted: `y1 - y0`, a branch on its carry, and `NEG` for the
other way.

**State:** fixed in openc166-llvm 0.2.10: one `SUB`, the branch on its
carry (no `CMP`), `NEG` the other way (`MOV R5, R13 / SUB R5, R4 /
JMP cc_UGE / NEG R5`), the `MOV` keeping `y0`.

## 22. Memory operands tie up R1-R3: a long-lived pointer can be spilled

**Component:** clang back end (register allocation). Seen in
`Get_IP_Word_2D_Table_DWord_YWord` (`asw/rt/rt_ip2d.c`, openc166-llvm 0.2.8).

Since 0.2.8 a load whose value only a compare or `ADD`/`SUB`/`AND`/`OR`/`XOR`
uses becomes their memory operand (`CMP R13, [R1]`), and its pointer has to
be in R1-R3. Here three do at once: the search pointer, the axis start
(`first`, compared once with `CMP R13, [R2]` before the search and used
again after it) and the page. The start goes to the user stack
(`MOV [R0], R2` / `MOV R3, [R0]`, with `SUB R0, #2` / `ADD R0, #2`), so the
function runs 33 % more instructions than the assembly, against 32 % with
0.2.6, though every other lookup got faster. Refusing such folds outside
loops for pointers that live past their block made most lookups slower
(+5-7 points), so the fold should weigh the register pressure instead.

A clearer case: the 2D table reads of `asw/sys/sys_dword.c`
(openc166-llvm 0.2.10), a descriptor `t` and a search like the one above:

```c
struct ip2d { unsigned data, data_pag, axis, axis_pag; };
unsigned rd(const struct ip2d *t, unsigned x)    /* ip_seek: rt/ip.h */
{ return ip_rd(t->data_pag, t->data + ip_seek(t->axis_pag, t->axis, x, 0), 0); }
```

The search needs the axis start and the search pointer in R1-R3 (both
are memory operands, `CMP R13, [R1]`), and `t` has to live across it: `t`
is spilled (`MOV [R0], R1` / `MOV R1, [R0]`, 33 instructions; the
assembly has 18). Reading `t`'s fields first, they go to R4 and R5 and the
axis start and the search pointer are spilled instead (35), while R10,
R11, R14 and R15 are free the whole time. Wanted: values that are not
memory operands (`data`, `data_pag`, `t`) in R10-R15, leaving R1-R3 for
the pointers.

**State:** fixed in openc166-llvm 0.2.11: R10-R15 come before R1-R3 in the
allocation order, so values that are not pointers of memory operands (the
pages, `data`, `t`) leave R1-R3 to those that are. The `rd` repro spills
nothing; `Get_IP_Word_2D_Table_DWord_YWord` 60 -> 56 instructions, and the
other 2D and 3D lookups 2-6 shorter (two of the 3D ones 2 longer).

## 23. No quotient and remainder from one division; MD reloaded

**Component:** clang back end and `c166.h` (code size, speed). Seen in every
rounding division of `asw/sys/sys_div.c` (openc166-llvm 0.2.8).

```c
#include <c166.h>
unsigned dm(unsigned long n, unsigned d) { return _divu32(n, d) + _modu32(n, d); }
unsigned dm16(unsigned m, unsigned d) { return m / d + m % d; }
unsigned mdiv(unsigned a, unsigned b, unsigned c) { return _divu32((unsigned long)a * b, c); }
```

```
dm:    MOV MDL, R12 / MOV MDH, R13 / DIVLU R14 / MOV R5, MDL
       MOV MDL, R12 / MOV MDH, R13 / DIVLU R14 / MOV R4, MDH / ADD R4, R5
dm16:  MOV MDL, R12 / DIVU R13 / MOV R4, MDL / MUL R4, R13 / MOV R5, MDL / SUB R12, R5 ...
mdiv:  MULU R13, R12 / MOV R5, MDL / MOV R1, MDH / MOV MDL, R5 / MOV MDH, R1 / DIVLU R14
```

The division leaves the remainder in MDH, but `_divu32`, `_modu32`
(`_div32`, `_mod32`) are inline assembly, so a quotient and a remainder of
the same division are two `DIVLU`s, and a 16-bit `/` with `%` recomputes
the remainder with a `MUL` and a `SUB`. A product from `MULU` is copied out
of MDL/MDH and back before a `DIVLU` of it. The assembly rounds with the
remainder straight from MDH (`SUB R13, MDH / CMP R13, MDH`, 2 instructions)
and divides the product where `MULU` left it.

`sys_div.c` takes the remainder from the quotient (`(unsigned)n - q * d`:
`MUL`, `MOV`, `SUB`, and a `MUL`'s cycles), 3-4 instructions more per
division, most of what its functions run beyond the assembly. Wanted: the
division intrinsics as builtins lowered to one `DIVLU`/`DIVL` node with both
results (as LLVM's `UDIVREM`, so `DivRemPairs` and CSE join them), `/` and
`%` of one 16-bit division sharing a `DIVU`, a value already in MDL/MDH
used there (and as a memory operand, `ADD R3, MDL`), not copied.

**State:** fixed in openc166-llvm 0.2.9. `_divu32`, `_modu32`, `_div32` and
`_mod32` are plain division in `c166.h` with the quotient assumed to fit,
and the back end makes one `DIVLU`/`DIVL` of them: quotient and remainder
of the same operands share it (`dm`: `DIVLU R14 / MOV R4, MDL /
MOV R5, MDH / ADD R4, R5`), `x << 16` is `MOV MDL, ZEROS`, and a product
is divided where `MULU` left it (`mdiv`: `MULU R13, R12 / DIVLU R14 /
MOV R4, MDL`). A division whose quotient is known to fit without the
assumption (`(p >> 1) / (d | 8000H)`) is one too. 16-bit `/` and `%`
share a `DIVU`. So `(unsigned)n - q * d` can go back to `_modu32`. Since
0.2.10 MDL/MDH is the operand of the instruction that uses it when that
comes straight after and is its only reader (`DIVLU R14 / MOV R4, MDL /
ADD R4, MDH`, printed `0FE0CH`); a value read twice (the rounding's
`SUB` and `CMP`) is still copied out first.

Since openc166-llvm 0.2.13 a 32 / 16-bit division whose quotient is used
only where it fits 16 bits needs no `_div32`: `long q = (long)a * b / c;
if ((int)q != q) return sat; return (int)q;` (or `q > 32767 || q < -32768`,
unsigned `q > 0xFFFF`, `q > 0xFFFF ? 0xFFFF : q`) is `MUL a, b / DIVL c /
JMP cc_V` as the assembly (`Mul_Q14_Sat_S16` 24 -> 10 instructions), where
it called `___divsi3` before. Likewise a product tested against 16 bits
(`p > 0xFFFF`, `p >> 16`) jumps on MULU's V (`Mul_U16_Sat16`,
`MulAdd_U32_Sat`). The sign-magnitude forms in `sys_mul.c`/`sys_div.c`
(`MulDiv_S16_Sat_v2`, `Div_S32_S16_Round`) could be written that way.

Since openc166-llvm 0.2.16 the guarded form needs no `_divu32` either:
`if (c > (unsigned)(p >> 16)) q = (unsigned)(p / c);` is one `DIVLU` (the
guard bounds the quotient), and a `DIVL`/`DIVLU` straight after the `MULU`
that made the dividend (a compare between) no longer reloads MDL/MDH.
Also in 0.2.14-0.2.15: `max(x, 0)`, `x < 0 ? 7FFFh : x` jump on the sign bit
without a CMP; a max and an argmax beside it share one compare; `a && b`
(`||`) in a select or branch is a jump per condition (`JNB x.12` / `CMP` /
`JMP`), not two 0/1 values ANDed.

In 0.2.17-0.2.20 (no issue numbers): a `DIVL` loads only the MD half not
already there (`DIVU`'s remainder in MDH as the next `DIVLU`'s high word);
moves between an `OR`/`ADD`/... and a branch on its result go onto the edge
that needs them, so the branch takes its flags; bits 15-30 of a product
(`p >> 15`, Q15) are `SHL hi, #1 / BMOV hi.0, lo.15`; a bit as 0/1 is
`MOV r, #0 / BMOV r.0, x.n`; and one `EXTP Rpag, #n` covers two table reads
with register-only instructions between (`EXTP R11, #3 / MOV R10, [R1] /
SUB R13, R10 / MOV R11, [R1+#2]`). In 0.2.21-0.2.23: a load's flags serve
a branch on the loaded value (`MOVBZ R5, var / JMP cc_NE`); an unsigned
compare as 0/1 is the carry (`MOV r, #0 / CMP / ADDC r, #0`); a bit test
folds its word read into `JB 0FD28H.15` past ordinary loads; 0.2.24: a
`_Bool` result that is an unsigned compare is `CMP / BMOV USR0, C`; 0.2.25:
`a < b` after `r = a - b` takes the SUB's borrow across a `JB r.15` and moves
(`Sat_Sub_S16_v2`: no CMP). Firmware C modules, instructions in all
functions: 10119 with 0.2.10, 9914 with 0.2.25. 0.2.26 fixes issues 35-37
(and, measured on the larger C of then: 15992 instructions with 0.2.10,
15516 with 0.2.26).

0.2.29 (0.2.28 was tagged, not released; no issue numbers, firmware C
sources unchanged): words at constant
near addresses whose page offsets differ are known apart, so a store to
0F694H no longer makes the next read of 0F890H a load again (NVM restores
read the block's offset and page once); at -Os a call is inlined only where
that costs no code (a helper with two callers stays a near CALL;
always_inline and the one call of a static function still inline), less
code but a CALL/RET where a copy was; c166.h's _putbit is one instruction
(BMOV x.n, w.m from a bit, CMP / BMOV x.n, C or Z from a compare, BSET/BCLR
on the paths of an ||; it orders memory accesses as the inline assembly
did); min(*p + c, 80H) on bytes compares with CMPB; _mkfp(lin & 3FFFH,
lin >> 14) of a linear address is EXTS hi, [lo] (Calc_IGA_Ad2_Knk's loop);
a far byte stored or tested for 0 needs no MOVBZ/CMP. Against the assembly,
722 converted functions: code 10.4 % smaller (6.6 % with 0.2.10);
instructions run in the 737 differential cases 8.4 % fewer.

0.2.31 (0.2.30 was tagged, not released): issue 39; a MOVBZ/MOVBS of a
register into itself goes where nothing reads its high byte; a select of a
value and a constant puts the constant on the conditional side, so the value
is made in the result register (MULU / MOV R4, MDL / JMP cc_NV / MOV R4,
#0FFFFH, as the assembly has it).

0.2.32: x + 1 or x - 1 stored back to x after x was read (and tested) is
SUB x, ONES / ADD x, ONES (SUBB/ADDB for a byte), as the assembly counts
(the diagnosis timers of th_thermostat, cfa, imob_warn: 41 instructions);
_putbit of a _Bool just returned in USR0 is BMOV w.n, USR0 (BMOVN for its
complement), as BMOV lv.0BH, PSW.06H after the call (Calc_ER_Adapt_Mem).

0.2.33 (with openc166 0.7.44, issue 40): x + 1 / x - 1 straight in memory
is SUB/ADD x, ONES (no MOV R, #1 first); MOV mem, R sets the flags a test of
R for 0 needs (no CMP after storing a counter).

0.2.34: --t != 0 with t stored back is ADD t, ONES / MOV R4, t / JMP (the
register read again after the update in memory, its MOV setting the flags),
as the assembly (AcComp_AccIn_Tick).

0.2.35: x + k stored back after a join whose paths read x (GVN keeps that
value in a register across the calls between) reads x again at the update,
so it is the update in memory (Task_TqConverter's B(g_f4c9)++: SUBB 0F4C9H,
ONES, as the assembly).


## 24. A variable 32-bit shift calls `___lshrsi3`

**Component:** clang back end (lowering). Seen in `MulDiv_U16`
(`asw/sys/sys_div.c`, openc166-llvm 0.2.8).

```c
#include <c166.h>
unsigned long shr32(unsigned long p, unsigned s) { return p >> s; }
unsigned long shr32k(unsigned long p, unsigned d) { return p >> (16 - _prior(d)); }
```

```
shr32:  CALLS SEG ___lshrsi3, SOF ___lshrsi3 / RETS
shr32k: PRIOR R4, R14 / MOV R14, #16 / SUB R14, R4 / CALLS SEG ___lshrsi3, SOF ___lshrsi3
```

The C runtime isn't linked into the firmware, so the module doesn't build
(`tools/cc.py` refuses it). The assembly shifts the two words itself
(`SHL R3, R2 / NEG R2 / SHR R4, R2 / SHR R5, R2 / OR R4, R3`), knowing the
count is 1..15. Wanted: 32-bit shifts by a variable count expanded inline
(for a count known to be below 16, as above: four or five instructions;
otherwise a test of bit 4 first), at least without a library call. Also
`16 - s` as a shift count is `NEG s`: `SHL`/`SHR` use the low 4 bits of
the count.

The firmware shifts the words in C: `hi >> (16 - s) : (hi << s | lo >> (16 - s))`.

**State:** fixed in openc166-llvm 0.2.9: inline at every optimisation
level, a branch on bit 4 of the count (`JNB Rn.4`) and 16-bit shifts on
each side, no AND #15, `16 - n` as `NEG n`. For `16 - _prior(d)`
(`_prior` is known to be below 16) the crossing bits shift by `_prior`'s
result itself: `SHR lo, n / SHL t, p / OR / SHR hi, n`, plus two register
copies.

Still in `MulDiv_U16` (`asw/sys/sys_div.c`), where `s = _prior(d)` is
known to be 1..15 only because `d` is nonzero with bit 15 clear: `p >> (16
- s)` is `MOV R2, #16 / SUB R2, R10 / JNB R2.4` and both sides of the
branch, 56 instructions for the function against 51 with the shift written
in words, which the firmware keeps. (`x >> (s & 15)` in `Lsr_U32` needs
no test.)

## 25. A conditional `+1` becomes a 0/1 value added

**Component:** clang back end (code size, speed). Seen in the rounding of
every division in `asw/sys/sys_div.c` (openc166-llvm 0.2.8).

```c
unsigned inc(unsigned q, unsigned d, unsigned r) { if (d - r <= r) q++; return q; }
```

```
        MOV R4, R12 / SUB R13, R14
        MOV R5, #1 / CMP R13, R14 / JMP cc_ULE, ?LBB0_2 / MOV R5, #0
?LBB0_2: ADD R4, R5 / RETS
```

`q + (d - r <= r)` and `if (d - r > r) return q; return q + 1;` give the
same. Wanted: `CMP R13, R14 / JMP cc_UGT, skip / ADD R4, #1` (3
instructions, not 5), as in the assembly; or, branch-free, the carry of
the compare in `ADDC R4, #0` / `SUBC`, where the condition is one.

**State:** fixed in openc166-llvm 0.2.9, branch-free: an unsigned compare
added to or subtracted from a value is `CMP` and `ADDC`/`SUBC` of its
carry (`MOV R4, R12 / SUB R13, R14 / CMP R14, R13 / SUBC R4, #0FFFFH`).

Still: negated, `0U - (q + (d - r <= r))` (`Div_Q16_Round`'s negative path
in `asw/sys/sys_div.c`), is `MOV R4, #65535 / CMP R13, R1 / JMP cc_ULE /
MOV R4, #0 / SUB R4, R5`, where `CMP` and `SUBC` into `0 - q` would do.
The positive path leaves a dead `MOV R4, #0` before the `SUBC`.

## 26. `__builtin_add_overflow` with a constant compares instead of using C

**Component:** clang back end. Seen in `Div_Ratio_U8_Sat`
(`asw/sys/sys_div.c`, openc166-llvm 0.2.8).

```c
unsigned r8(unsigned q) { if (__builtin_add_overflow(q, 0x80U, &q)) return 0xFF; return q >> 8; }
unsigned inc(unsigned q) { unsigned r; if (__builtin_add_overflow(q, 1U, &r)) return 0xFFFF; return r; }
```

```
r8:   MOV R5, R12 / ADD R5, #128 / MOV R4, #255 / CMP R5, R12 / JMP cc_ULT, ...
inc:  MOV R4, R12 / MOV R5, #1 / ADD R4, R5 / JMP cc_NC, ... / MOV R4, #65535
```

With 80h the overflow is found by comparing the sum with the operand (a
copy and a `CMP` more than `ADD R5, #128 / JMP cc_C`); with 1 the carry is
used, but the constant goes through a register. In `Div_Ratio_U8_Sat` it
was worse: the compare twice, and a dead `MOV R2, #0 / MOV R2, #1` between
(the function as first written: `q = _divu32((unsigned long)a << 16, b);
if (__builtin_add_overflow(q, 0x80U, &q)) return 0xFF; return q >> 8;`).
Wanted: `ADD Rn, #const` and a branch on C for any constant.

The firmware tests `q >= 0xFF80U` before adding instead (`CMP`, `JMP`).

**State:** fixed in openc166-llvm 0.2.9: `ADD R5, #128` then `JMP cc_C`
(past MOVs), and saturating adds of a constant take it as `#n`
(`ADD R4, #1 / JMP cc_NC`).

Not in `Div_Ratio_U8_Sat` as first written (the function quoted above,
after a `_divu32`): `MOV R5, R1 / ADD R5, #128 / JMP cc_C, ?LBB6_3 /
MOV R2, #0 / MOV R2, #1 / ?LBB6_3: CMP R5, R1 / JMP cc_ULT`, the dead `MOV`s
and the compare are still there with 0.2.9. The firmware keeps
`q >= 0FF80H`.

Fixed in openc166-llvm 0.2.27: `x + k < x` (the overflow of
`__builtin_add_overflow(q, k, &q)`, or written out) is compared as
`x + k < k`, so `q` is dead after the `ADD` and the compare is the `ADD`'s
carry: the function as first written is `CALLS __divu32 / ADD R4, #128 /
MOV R5, #255 / JMP cc_C` (no copies of `q`, no `CMP`).

## 27. An `||` of an overflow check and compares becomes a 0/1 value

**Component:** clang back end (code size, speed). Seen in `MulDiv_U16`
(`asw/sys/sys_div.c`, openc166-llvm 0.2.8).

```c
#include <c166.h>
unsigned md(unsigned a, unsigned b, unsigned c, unsigned d)
{
    unsigned long p = (unsigned long)a * b, qc;
    unsigned hi = (unsigned)(p >> 16), lo = (unsigned)p, q, t;
    q = _divu32(p >> 1, d | 0x8000U);
    qc = (unsigned long)q * c;
    if (__builtin_add_overflow(q * d, (unsigned)(qc >> 16), &t) || t > hi ||
        (t == hi && (unsigned)qc > lo))
        q--;
    return q;
}
```

```
        ADD R3, R11
        MOV R10, #1 / JMP cc_C, ?LBB3_3
        MOV R10, #1 / CMP R3, R1 / JMP cc_UGT, ?LBB3_3 / MOV R10, #0
?LBB3_3: JB R10.0, ?LBB3_6
        CMP R3, R1 / JMP cc_NE, ?LBB3_7 / CMP R2, R5 / JMP cc_ULE, ?LBB3_7
?LBB3_6: SUB R4, #1
```

The first two conditions are joined in R10 and tested again, and `t` is
compared with `hi` twice. With the overflow in its own `if` (returning
`q - 1`) the code is the assembly's: `JMP cc_C / CMP / JMP cc_UGT /
JMP cc_NE / CMP / JMP cc_ULE`. Smaller functions with the same `||` (the
operands as arguments) branch directly, so it depends on the surroundings.
Wanted: branches for the `||` here too.

The firmware uses the two `if`s.

**State:** fixed in openc166-llvm 0.2.9: `JMP cc_C / CMP / JMP cc_UGT /
JMP cc_NE / CMP / JMP cc_ULE`, as the assembly. (The back end's own pass
for selects on an overflow bit made the `||` a value.)

## 28. A 32-bit compare becomes a 0/1 value built from two word compares

**Component:** clang back end (code size, speed). Seen in `asw/sys/sys_mul.c`
(`Mul_Q15_Sat`, `Mul_S16_Q23`, `Mul_Q14_Sat_S16`, `Mul_S16_Sat16`;
openc166-llvm 0.2.8).

```c
typedef unsigned long ul;
unsigned q15(unsigned a, unsigned b)
{ ul p = (ul)a * b; if (p & 0x80000000UL) return 0xFFFF; return (unsigned)(p >> 15); }
int q23(int a, int b)
{ long p = (long)a * b, s = p >> 23; if (s == 0 || s == -1) return (int)(p >> 8);
  return p < 0 ? (int)0x8000 : 0x7FFF; }
```

```
q15:  MULU R13, R12 / MOV R5, MDL / MOV R1, MDH
      MOV R3, #0 / MOV R2, #1 / MOV R4, R2
      CMP R1, #65534 / JMP cc_SGE, ?LBB0_7 / CMP R5, #2 / JMP cc_UGE, ?LBB0_8
?LBB0_2: CMP R1, #65534 / JMP cc_EQ, ?LBB0_4
?LBB0_3: MOV R2, R4
?LBB0_4: MOV R4, #65535 / CMP R2, #0 / JMP cc_NE, ...      (and two more blocks)
q23:  ... ADD R11, #1 / ADDC R2, #0 / MOV R3, #0 / MOV R10, #1
      CMP R11, #2 / JMP cc_UGE / CMP R2, #0 / JMP cc_NE / CMP R10, #0 / ...
```

The test is rewritten into a 32-bit compare against a constant (`q15`: the
bit-31 test combined with the shift into `(p >> 15) >= 0x10000`-like;
`q23`: `s + 1 < 2` on 32 bits), which is lowered as the high-word compare,
the low-word compare, and a 0/1 value joining them that is tested again:
about 20 instructions where the assembly has 2 or 3 (`JMPR cc_N` after
the `MOV R4, MDH`; `ASHR R5, #7 / JMPR cc_EQ / ADD R5, #1 / JMPR cc_NE`).
`q > 7FFFh || q < -8000h` on a long and `p > 7FFFh` on an unsigned long
did the same in context (standalone, `p > 7FFFh` gives a smaller but
still doubled compare). Wanted: a 32-bit compare as a branch on the high
word and then the low word (or a bit test, `JB Rn.15`, for a sign or
bit-31 test), no 0/1 value.

The firmware tests the high word in 16 bits: `(unsigned)(p >> 16) & 0x8000`,
`(int)(p >> 16) >> 7`, `(long)(int)q != q`, `(unsigned)(p >> 16) ? ...`.
A sign test of a word left is still `CMP R1, #65535 / JMP cc_SLT` where
`JB R1.15` is one instruction.

**State:** fixed in openc166-llvm 0.2.10. A compare that the high word
decides (through `+ K`, shifts and the value's known range, a 16 x 16
product's included) compares the high word alone: `q15` is
`MULU / MOV R5, MDL / MOV R1, MDH / JB R1.15`, `q23` is
`ADD hi, #128 / CMP hi, #256 / JMP cc_ULT`, and fitting 16 bits signed
(`q > 7FFFh || q < -8000h`) is `ASHR lo, #15 / CMP hi, lo`. Other 32-bit
compares under a branch or select (or added as 0/1) branch on the high
words, their inequality, then the low words; `p > 7FFFh` is
`CMP hi, #0 / JMP cc_NE / JB lo.15`.

## 29. `if (c) x = sel1; else x = sel2;` computes both selects

**Component:** clang back end (code size, speed). Seen in
`Clamp_S16_SignedLimit` and `Ramp_Down_U16` (`asw/sys/sys_mul.c`,
openc166-llvm 0.2.8).

```c
int lim(int a, int l) { if (l < 0) return a >= l ? a : l; return a > l ? l : a; }
```

```
        MOV R4, R12 / CMP R12, R13 / JMP cc_SLE, ?LBB3_4 / JMP cc_SGE, ?LBB3_5
?LBB3_2: JNB R13.15, ?LBB3_6
?LBB3_3: RETS
?LBB3_4: MOV R4, R13 / CMP R12, R13 / JMP cc_SLT, ?LBB3_2
?LBB3_5: MOV R12, R13 / JB R13.15, ?LBB3_3
?LBB3_6: MOV R4, R12 / RETS
```

Both the max and the min are formed (with the compare done twice), then
the sign of `l` picks one. The assembly tests the sign first and does one
compare: `CMP R12, R13 / JB R13.15, neg / JMPR cc_SGT, lim / MOV R4, R12`
(5 instructions on either path, the C 7-9, +68 % in the test).
Wanted: branches in the order of the source, one compare per path.

**State:** fixed in openc166-llvm 0.2.10: a select whose sides are min,
max or other selects is a branch with each side on its own path:
`MOV R4, R12 / JB R13.15 / CMP R4, R13 / JMP cc_SLT / MOV R4, R13 / RETS`,
one compare on each path (the negative path ends in an extra jump).

## 30. Unsigned `|a - b|` becomes two saturating subtracts ORed

**Component:** clang back end (lowering). Seen in `Abs_Diff_U16`
(`asw/sys/sys_mul.c`, openc166-llvm 0.2.8).

```c
unsigned abdu(unsigned a, unsigned b) { return a < b ? b - a : a - b; }
```

```
        MOV R4, R13 / SUB R4, R12 / JMP cc_NC, ?Ltmp0 / MOV R4, #0
?Ltmp0: SUB R12, R13 / JMP cc_NC, ?Ltmp1 / MOV R12, #0
?Ltmp1: OR R4, R12 / RETS
```

The middle end turns it into `usub.sat(b, a) | usub.sat(a, b)` and the back
end expands each. The assembly: `SUB R12, R13 / JMPR cc_NC, done / NEG R12`
(3). Wanted: `abdu` (and `abds`, `a > b ? a - b : b - a` signed) lowered as
a subtract and a `NEG` on the borrow (or on V/N for signed).

The firmware writes `r = a - b; if (a < b) r = 0U - r;`, which gives the
assembly's code.

**State:** fixed in openc166-llvm 0.2.10: `abdu` is
`MOV R4, R12 / SUB R4, R13 / JMP cc_NC / NEG R4`, `abds` the same with
`cc_SGE`, and `abs` is `JNB R4.15 / NEG R4`.

## 31. `abs` is branch-free (`ASHR`/`XOR`/`SUB`) where `NEG` on N is shorter

**Component:** clang back end (code size, speed). Seen in `Abs_S16`,
`subtract_r12_r13_negate_if_not_rets_r4` and every magnitude in
`asw/sys/sys_mul.c` (openc166-llvm 0.2.9).

```c
unsigned abs16(int a) { return a < 0 ? 0U - (unsigned)a : (unsigned)a; }
```

```
        MOV R4, R12 / MOV R5, R4 / ASHR R5, #15 / XOR R4, R5 / SUB R4, R5 / RETS
```

The assembly: `MOV R4, R12 / JMPR cc_NN, done / NEG R4` (a `MOV` sets N;
3 instructions, 2 on the way for a positive value). `Abs_S16` runs 76 %
more instructions than the assembly, `subtract_..._negate_if_not` 59 %.
Wanted: `abs` (and `a - b` negated when negative) as a branch on N and a
`NEG`, at least when optimising for size.

**State:** fixed in openc166-llvm 0.2.10 (with issue 30):
`MOV R4, R12 / JNB R4.15 / NEG R4`. `Abs_S16` now runs as many
instructions as the assembly.

## 32. Bits 8-23 of a product are shifted out of MDL/MDH, not moved as bytes

**Component:** clang back end (code size, speed). Seen in
`Read_MulDiv_MD`, `Read_MD_Signed`, `Mul_Frac_U16_Sat`, `Mul_Frac_Sat_x2`,
`SignByBit7_fe0f`, `Ret_Const_fe0f`, `Mul_U16_SatByte`
(`asw/sys/sys_mul.c`, openc166-llvm 0.2.9).

```c
unsigned mid(unsigned a, unsigned b) { return (unsigned)((unsigned long)a * b >> 8); }
```

```
        MULU R13, R12 / MOV R4, MDL / MOV R5, MDH / SHL R5, #8 / SHR R4, #8 / OR R4, R5
```

The assembly takes the two bytes from the MD registers' halves:
`MULU R12, R13 / MOVB RH4, MDH / MOVB RL4, 0FE0FH` (the high byte of MDL,
which the OEM symbols call `ign_cc_stat`); `Read_MulDiv_MD` runs 75 % more
instructions in C. Wanted: a 16-bit field of a 32-bit value at a byte
boundary (`>> 8`, `>> 24` and the like) as `MOVB` of the bytes, from
registers (`RH4`, `RL5`) or from MDL/MDH and other byte-addressable
memory.

**State:** fixed in openc166-llvm 0.2.11: bits 8-23 straight after the
multiply are `MOVB RL4, 0FE0FH / MOVB RH4, 0FE0CH`, between byte registers
`MOVB RL4, RH4 / MOVB RH4, RL5`, and the high byte of a 16-bit product
(`Ret_Const_fe0f`) `MOVBZ R4, 0FE0FH`. `Read_MulDiv_MD` 7 -> 4 instructions,
`Read_MD_Signed` and `SignByBit7_fe0f` 17 -> 11. Not done: a 32-bit
variable in memory (`MOVB RL4, x+1 / MOVB RH4, x+2`).

## 33. Setting or clearing a flag bit by a condition is a read-modify-write of the word

**Component:** clang back end (correctness under interrupts). Seen in
`CanPurge_SetAct_2` (`asw/cp/cp_crc16.c`, openc166-llvm 0.2.10).

```c
#define flags (*(volatile unsigned int *)0xFD3AU)
void setbit(unsigned char f) { if (f) flags |= 1U << 2; else flags &= ~(1U << 2); }
```

```
        MOV R4, #65531 / AND R4, 0FD3AH / MOV R5, #0
        CMP R12, #0 / JMP cc_EQ, ... / MOV R5, #4
        OR R4, R5 / MOV 0FD3AH, R4 / RETS
```

The two branches are merged into one read of the word, the bit computed,
and one write. That is a legal reading of the volatile accesses (one read
and one write either way), but the firmware's flag words (0FD00H-0FDFFH,
bit-addressable) are shared with interrupts: an interrupt that changes
another bit of the word between the `AND` and the `MOV` loses its change.
The assembly uses `BMOV flags.2, ...` (or `BSET`/`BCLR`), one instruction.
Either branch alone (`if (f) flags |= 4;`) is a `BSET`, as it should be.
Wanted: a single-bit set or clear of a volatile bit-addressable word kept
as `BSET`/`BCLR` (or `BMOV` from a bit), never merged into a
read-modify-write; for a value from a condition, `BMOV`/`BMOVN` from the
flag (PSW.Z after the test).

Worse, two `|=` of the same bit on different flag words at the ends of two
paths are tail-merged into one read-modify-write through a pointer
(`Calc_DiagCP_Evac_Slop`, `asw/evac.c`):

```c
#define a (*(volatile unsigned int *)0xFD46U)
#define b (*(volatile unsigned int *)0xFD48U)
void f(int x, int y) { if (x) { a |= 32; return; } if (y) b |= 32; }
```

```
        MOV R5, #64838 / JMP cc_UC, ?LBB0_8   ; (or MOV R5, #64840)
?LBB0_8: MOV R4, [R5] / OR R4, #32 / MOV [R5], R4
```

Wanted as well: no merging of volatile single-bit updates of different
addresses into an indirect access. A third form (`CatHeat_Coord`,
`asw/ch.c`): with `w &= ~b; ...; return;` in one branch and `w |= b; ...`
in the other, the word's read is hoisted above the branch and each branch
writes the whole word back (`MOV R5, 0FD2CH / ... / OR R5, #32768 /
MOV 0FD2CH, R5`), so the window covers the branch too.

The firmware writes `_putbit(cond, word, bit)` (`c166.h`: `BSET`/`BCLR`)
for these. To check in every module: an if/else of `|=` and `&=` on the
same flag word, and the same bit set on two flag words.

**State:** fixed in openc166-llvm 0.2.11: a volatile store whose value is
read from the same address (an update) goes back onto each path, a select in
it becoming a branch and a PHI (the update sunk into a join) having it
repeated in each predecessor. Both repros and an if/else-if chain on one
word are a `BSET`/`BCLR` on each path; `_putbit` is no longer needed for
this. Not done: `BMOV`/`BMOVN` from the condition's flag (it is a branch).

## 34. No way to return a flag in PSW.USR0

**Component:** C language extension (feature request). Seen in
`Set_IVVT_Trip_Avl` (`asw/ivvt/ivvt_short.a66`, which stays in assembly).

Some OEM functions return a flag in PSW.USR0 (bit 6, the user flag) and
their callers test it right after the call:

```
Set_IVVT_Trip_Avl:  ... / BMOV PSW.06H, lv_diag_trip_avl_ivvt.0AH / RETS
ivvt_meas.a66:      CALLS SEG Set_IVVT_Trip_Avl ... / MOVB RL4, #00H / BMOV R4.00H, PSW.06H
```

C can't set USR0 so that it survives to the caller (inline assembly
before the return relies on the epilogue not touching PSW). Others
(`MulDiv_S16_PSW`, `CanPurge_SetAct_2`, `Acq_Cam_Raw`) set USR0 too, but
no caller reads it, so their C doesn't. Wanted: an attribute or intrinsic
that sets USR0 from a value as the function's last act (`BMOV PSW.6, ...`
after any epilogue code, before `RETS`), or the caller changed to read the
flag where it comes from (here `lv_diag_trip_avl_ivvt` bit 10).

**State:** available, improved in openc166-llvm 0.2.12. A function returning
`_Bool` (or `_bit`) returns it in USR0, as TASKING does: `BMOV USR0, ...`
right before `RETS` (nothing in an epilogue changes USR0), and a caller
declared `extern _Bool f(void);` reads USR0 after the call. Since 0.2.12 a
result that is one bit of a word is `BMOV USR0, R12.6` (`BMOVN` for its
complement), of a bit-addressable word in memory `BMOV USR0, 0FD50H.10`
(so `_Bool Set_IVVT_Trip_Avl(void) { ...; return (lv_diag_trip_avl_ivvt >> 10)
& 1; }` ends as the assembly does), and a branch on a result just returned
is `JB`/`JNB USR0`. Not done: a function that returns both a value in R4
and a flag in USR0.

## 35. A `_Bool` result decided by an early return is built as 0/1 values and the conditions tested again

**Component:** clang back end (code size, speed). Seen in
`AccInDelay_SetIfLonger` (`asw/accin/accin_aj.c`), openc166-llvm 0.2.10
and the local build at ffa63dec5a7f (after 0.2.25).

```c
extern unsigned t, g;
_Bool set_if_longer(unsigned v)
{
    if (v < t || v == 0)
        return 0;
    t = v;
    g = 1;
    return 1;
}
```

The result is merged into one 0/1 value up front (the compare's borrow,
a select on `v != 0`, `AND`), and then both conditions are compared and
branched on again for the body:

```
MOV R5, _t / MOV R11, #0 / MOV R10, R11 / CMP R12, R5 / SUBC R10, #65535
MOV R4, #1 / CMP R12, #0 / JMP cc_NE, L2 / MOV R4, R11
L2: AND R4, R10 / CMP R12, #0 / JMP cc_EQ, L5 / CMP R12, R5 / JMP cc_ULT, L5
MOV _t, R12 / MOV R5, #1 / MOV _g, R5
L5: AND R4, #1 / BMOV USR0, R4.0 / RETS
```

The assembly sets USR0 on each path, the constant each return gives:

```
CMP R12, t / JMPR cc_C, L0 / CMP R12, #0 / JMPR cc_ULE, L0
... / BSET PSW.06H / RETS
L0: BCLR PSW.06H / RETS
```

Wanted: a constant `_Bool` return is `BSET`/`BCLR USR0` on its path (or
the paths keep the constant and the `BMOV` is done per path), not one
value computed from the branch conditions. 22 instructions where the
assembly has 8 on the path; the differential test counts 114 % more
instructions (accin_aj, 0.2.10). Workaround: none needed (correct code).

**State:** fixed in openc166-llvm 0.2.26: a returned `_Bool` that a
dominating branch on it decides on every edge into the return block is the
constant of each edge, returned on its own path: the example is
`CMP R12, #0 / JMP cc_EQ, L / MOV R4, _t / CMP R12, R4 / JMP cc_ULT, L /
... / BSET USR0 / RETS`, `L: BCLR USR0 / RETS` (10 instructions);
`AccInDelay_SetIfLonger` 30 to 22. A result known on only some edges is
left as it was.

## 36. A constant used before and after a call is kept in a callee-saved register

**Component:** clang back end (code size, speed; stack layout). Seen in
`NVM_Save_s1a4` (`asw/diag/diag_s1a4.c`), openc166-llvm 0.2.10 and the
local build at ffa63dec5a7f (after 0.2.25).

```c
extern void w(unsigned k, unsigned n);
extern unsigned s(unsigned k, unsigned n);
extern unsigned r;
void save(void)
{
    w(0x1A4, 1);
    r = s(0x1A4, 2);
    w(0x1A6, 2);
}
```

```
MOV [-R0], R7 / MOV [-R0], R6
MOV R6, #420 / MOV R13, #1 / MOV R12, R6 / CALLS _w
MOV R7, #2 / MOV R12, R6 / MOV R13, R7 / CALLS _s
MOV _r, R4 / MOV R12, #422 / MOV R13, R7 / CALLS _w
MOV R6, [R0+] / MOV R7, [R0+] / RETS
```

`MOV Rn, #data16` is one instruction (4 bytes), as is `MOV R12, R6`; keeping
the constant costs the save and restore (4 instructions, 8 bytes, and 4
bytes of stack) and a move per use. Wanted: constants rematerialized at
each use (`MOV R12, #420` / `MOV R13, #2`) and no callee-saved register for
them: here no `MOV [-R0]`/`MOV [R0+]` at all.

It also moves locals: in `NVM_Save_s1a4` a word on the stack whose address
goes to the bootloader (which reads it later) sits 4 bytes deeper than the
assembly's. An empty `__asm__ volatile("" : "+r"(x))` around each constant
doesn't stop it (the input constant is still shared). Workaround: none
needed (correct code); the differential test leaves the recorded address
out.

**State:** fixed in openc166-llvm 0.2.26: a constant's `MOV Rn, #data16` is
repeated after each call before a use (in its block, or at the top of a
later block), so nothing keeps it across a call: the example is
`MOV R12, #420 / MOV R13, #1 / CALLS _w / MOV R12, #420 / MOV R13, #2 /
CALLS _s / ...`, no save or restore, and the locals of `NVM_Save_s1a4` are
where the assembly has them. 59 firmware functions shorter (194
instructions), none longer.

## 37. `__builtin_clz` is a 30-instruction bit sequence, not `PRIOR`

**Component:** clang back end (code size, speed). Seen in
`Calc_Seg_Timing` (`asw/crank.c`, segment interrupt time), openc166-llvm
0.2.10 and the local build at ffa63dec5a7f (after 0.2.25).

```c
unsigned f(unsigned x) { return __builtin_clz(x); }
```

is the generic expansion: the bits ORed down (`SHR/OR` four times), `CPL`,
then a population count (`AND #5555h / SUB / AND #3333h / ... / AND #0F0Fh`),
about 30 instructions, and a branch for 0. `PRIOR Rw1, Rw2` gives the
number of left shifts that normalize Rw2 (its leading zeros; 0 for 0), so
`__builtin_clz(x)` for `x != 0` is one `PRIOR R4, R12`. The assembly used
it (`PRIOR R4, R5` / `MOV R9, #16` / `SUB R9, R4`).

Wanted: `ctlz` (and `ctlz_zero_undef`) of an i16 lowered to `PRIOR`; for
`ctlz` with a defined result at 0 that is 16, a test for 0 around it (or
`PRIOR` and a `CMP`/select, since PRIOR gives 0 there). Workaround: none
(correct code).

**State:** fixed in openc166-llvm 0.2.26: `__builtin_clz(x)` is
`PRIOR R4, R12`, after a `CMP R12, #0 / JMP cc_EQ` to the 16 for 0 (which
clang defines for c166); `x ? 16 - __builtin_clz(x) : 0` is that test and
`PRIOR / MOV #16 / SUB`, `__builtin_clzl` a `PRIOR` of the high word or
16 plus the low word's, and `__builtin_ctz(x)` is `15 - PRIOR(x & -x)`.

## 38. Every simulator `write` and snapshot `load` costs about 0.4 ms, whatever its size

**Component:** openc166 simulator (`openc166.sim`, 0.7.14; test speed, not
code). Seen by profiling `tools/difftest.py`, which before each call loads
the boot snapshot and writes the random RAM and the test's inputs.

```python
s.write(0xC100, b"\0\0")          # 0.40 ms
s.write(0xC000, bytes(0x1800))    # 0.44 ms
s.write(0x90000, bytes(0x10000))  # 0.96 ms
s.load(snapshot)                  # 0.41 ms
s.read(0xC000, 0x1800)            # 0.08 ms
```

A 2-byte write costs as much as a 6 KB one, so the time is a fixed cost
per call, not the copy: `Machine::poke` (src/sim/machine.cpp) ends in
`invalidate_code()`, which `std::fill`s the whole 65536-entry decode cache,
and `Machine::load` fills it too. The next call then decodes every
instruction again. Writes by the program (`write8`/`write16`) already
invalidate only the entries at the written address. The harness wrote each input separately,
about 36 writes a call, and spent 93 % of its time in `write` (146 of 156
s for 5 x 1000 runs of `test_isapwm`).

Wanted: `poke` invalidating only the entries it overlaps, as `write8`
does, and `load` (and `invalidate_code`) bumping a generation number that
each cached entry is checked against, instead of the fill. Workaround (in `tools/difftest.py` since 2026-12-03): the inputs
in RAM go into the RAM bytes, each of the three RAM blocks is written
once, and the calibration patches are one write of the span they cover;
five fixed costs a call are left (load, three RAM blocks, calibration),
and `test_isapwm` at 1000 runs went from 62 s to 30 s with the same
results. The first two RAM blocks are now one write with the flash between
them rewritten as it was (four fixed costs a call, about 10 % faster).

**State:** fixed in openc166 0.7.35: each cached instruction carries the
generation it was decoded in, and dropping them all (`poke`, `load`,
`reset`, a chip select changed) is one increment, not a pass over the
65536 entries (also for `poke`, rather than the overlapped entries only,
so that an address the same memory answers at too is covered). Measured
from Python: a 2-byte write 0.003 ms, 6 KB 0.05 ms, `load` 0.010 ms.
`test_isapwm --runs 1000` 57.8 s with the old library and 7.1 s with the
new one, the same instruction counts; the whole differential suite (666
cases, 400 runs) and the build 6.7 minutes.

## 39. The same constant stored to one of two variables becomes a store through a selected address

**Component:** clang back end (code size, speed). Seen in
`Diag_IGC_Misfire` (`asw/igc.c`), openc166-llvm 0.2.29.

```c
extern unsigned char a __asm__("A"), b __asm__("B");
#define flags (*(volatile unsigned int *)0xFD8EU)
void f(void) { if (flags & 4) a = 0; else b = 0; }
```

is

```
	MOV	R4, #NOF B
	JNB	0FD8EH.2, ?LBB0_2
	MOV	R4, #NOF A
?LBB0_2:
	MOV	R5, #0
	MOVB	[R4], RL5
	RETS
```

(6 instructions, an indirect store and two registers), where two direct
stores are `JB 0FD8EH.2, L / MOVB NOF B, ZEROS / RETS / L: MOVB NOF A,
ZEROS / RETS` (the assembly's 3 on each path). With different values
(`a = 0; else b = 1;`) the two stores stay direct. It looks like the
generic store sinking (SimplifyCFG/InstCombine merging the two stores into
one store of a select of addresses), which is a loss on C166 where a store
to a constant near address takes no register and ZEROS is free.

Wanted: keep (or split back) the two stores when both addresses are
constant near addresses. Workaround: none needed (correct code);
`Diag_IGC_Misfire` runs 5 instructions where the assembly ran 3.

**State:** fixed in openc166-llvm 0.2.31: a store through a select (or a
PHI in its block) of near globals or constant near addresses goes back onto
each path, a direct store on each, when the select's condition is made in
the store's block with no call between (otherwise the condition would have
to be kept and tested again). The example is `JB 0FD8EH.2, L / MOVB NOF B,
ZEROS / RETS / L: MOVB NOF A, ZEROS / RETS`; `Diag_IGC_Misfire` the same.

## 40. Timer T1 keeps counting with T01CON = 0, and `sfr["T1"]` reads 0

**Component:** openc166 simulator (`openc166.sim`, 0.7.43; test results,
not code). Seen in `tests/diff/test_ti_hom.py`: `Calc_TI_Inj_SOI_EOI` ends
with `TRAP #67H` (EngOut_Scheduler), which reads T1 (FE52H) to program the
injection compares. The C reaches the trap after a different number of
instructions than the assembly, so the scheduler reads a different T1 and
its register bank (0FC16H, R0/R1) differs by 1-2 counts.

Stopping the timers does not help: with T01CON = 0 (T0R and T1R clear),
written either as `s.sfr["T01CON"] = 0` or through the bus
(`s.write(0xFF50, b"\0\0")`), an instruction reading T0 sees it stopped,
but one reading T1 sees it still counting, while `s.sfr["T1"]` reads 0
throughout:

```python
s.load(boot); s.sfr["T01CON"] = 0
s.pc = ...; s.run(n)              # any code, n instructions
s.pc = 0xA9956; s.step()          # MOV R0,T1 (F2 F0 52 FE)
# n = 0: R0 = 3E35H, n = 300: 3E3CH, n = 3000: 3E79H; s.sfr["T1"] == 0
```

(After boot T01CON = 440AH: both timers running, T1REL = 0.) Wanted: T1
held while T1R is clear, as T0 is, and `sfr["T1"]` / `read(0xFE52)`
returning what an instruction reads.

Meanwhile `test_ti_hom` stops the timers (T0 at a random value) and masks
the scheduler's register bank (0FC16H..0FC35H: R0/R1 take the T1 readings,
R4..R7 times derived from them); the variables the C hands the scheduler
are compared as RAM.

**State:** fixed in openc166 0.7.44: an SFR read or written from the
debugger (`sfr[...]`, `read`/`write`) goes through the peripheral, as a CPU
access does, without a CPU access's other side effects. `T01CON`/`T78CON`
set that way start and stop T0, T1, T7 and T8, and their counts read that
way are the ones an instruction reads. With `T01CON = 0` from the boot
snapshot, T1 stays at 3E36H, `MOV R0, T1` and `sfr["T1"]` both give 3E36H
(0.7.43: 3E3CH, 3E79H, ... against 0).

## 41. No way to pass a parameter or take a result in a register other than R12-R15 / R4

**Component:** clang front and back end (feature request). Some assembly
interfaces pass values in other registers, so the modules on either side
stay in assembly:

- `cat/cat_ls.a66`: LS_Diag_Group_2 loads `R9 = p_lam_bank1` and calls
  Calc_LSH_Up_OBD2_Temp (comm_lsh_2.a66), which uses the R9 it arrives
  with as its structure pointer when lv_cam_ad_di_ivvt bit 9 is set. A C
  caller needs to say "this argument goes in R9":

  ```c
  void Calc_LSH_Up_OBD2_Temp(unsigned bank __attribute__((c166_regparam("R9"))))
      __asm__("CALC_LSH_UP_OBD2_TEMP");
  Calc_LSH_Up_OBD2_Temp(ZS_U16(p_lam_bank1));   /* MOV R9, p_lam_bank1 */
  ```

- `fmy.a66`: Find_Fmy_Slot(code) keeps a slot index in R8 and, when the
  code isn't in the list, uses the R8 it arrived with (its caller, vin.c,
  is C and leaves R8 alone). A C definition needs to read R8 on entry as a
  parameter:

  ```c
  void Find_Fmy_Slot(unsigned code, unsigned char slot __attribute__((c166_regparam("R8"))))
      __asm__("FIND_FMY_SLOT");
  ```

  (vin.c keeps declaring it with `code` only, so R8 stays whatever it
  holds, as now.)

- `session.a66` (possibly): helpers whose callers read R13-R15 or RL6 after
  the call, i.e. results in other registers than R4:
  `unsigned f(void) __attribute__((c166_return("R13")))`, or several.

- `ivvt/ivvt_freq.a66`: the PWM divider is Div_S32_Signed(0x016E3600 or
  0x0005B8D8, frequency) - 1, a 32/32 division (misc_div.a66) taking its
  operands in R4:R5 and R10:R11 and returning R4:R5; its quotient can
  exceed 16 bits, and C's own 32-bit division is a call of ___udivsi3,
  which isn't linked. With the attributes a C caller could call it:
  `long Div_S32_Signed(long n __attribute__((c166_regparam("R4"))),
  long d __attribute__((c166_regparam("R10"))))`. `ivvt/ivvt_hold.a66` likewise
  calls Calc_CtrlModule_Voltage (misc_div.a66), the unsigned 32/32
  division in the same registers.

Wanted: a parameter attribute naming its register and a function attribute
naming the result register(s), honoured by calls and definitions alike
(the register then neither an argument register nor clobbered by the call
beyond the result). Meanwhile those modules stay in assembly
([c-migration.md](c-migration.md)).

**State:** fixed in openc166-llvm 0.2.36 (openc166 0.7.46):

- `__attribute__((c166_regparam("Rn")))` on a parameter, of a declaration
  or a definition: that argument is passed (received) in Rn, a long in
  Rn:Rn+1 (low word in Rn). It takes no place in R12-R15 or on the stack:
  the other arguments are placed as if it weren't there
  (`f(unsigned a REG("R9"), unsigned b)` passes b in R12). A received byte
  parameter's upper byte is not trusted (the C clears it where it needs to).
- `__attribute__((c166_return("Rn")))` on a function: the result comes back
  in Rn (a long in Rn:Rn+1) instead of R4/R4:R5; a C definition with it
  leaves R4 alone, and a saved register (R6-R9) it returns in is neither
  saved nor restored.
- At a call, a saved register (R6-R9) an argument goes in or the result
  comes back in counts as used by the call: the caller keeps its own value
  of it elsewhere, so the assembly routine may use it up.
- One result register (word or long) per function; several results (the
  session.a66 helpers that leave values in R13-R15 and RL6) are not
  covered. A misspelt register (`"R16"`) is a warning and the attribute is
  ignored.

`Div_S32_Signed(long n REG("R4"), long d REG("R10"))` from C loads R4:R5
and R10:R11 and calls it; the Find_Fmy_Slot definition reads R8 on entry.
Tests: `clang/test/CodeGen/C166/regparam.c`, openc166's `RegParamTest`
(assembly taking R9 and returning in R8 / R6:R7, and C called that way).

## 42. A `_huge` access at an address + 2 stays in the segment (no carry into it)

**Component:** clang back end (address arithmetic on `_huge` pointers).

A `_huge` object may cross a 64 KB segment boundary, so the address of its
next word needs the carry from the offset into the segment. The compiler
folds it into the same segment instead. With openc166-llvm 0.2.40 at -O2:

```c
unsigned long Add32_Carry(unsigned long a __attribute__((c166_regparam("R4"))))
    __attribute__((c166_return("R10")));

unsigned long Add32_Carry(unsigned long a __attribute__((c166_regparam("R4"))))
{
    unsigned lo = *(const unsigned _huge *)a;

    return lo | (unsigned long)*(const unsigned _huge *)(a + 2) << 16;
}
```

compiles to

```
        EXTS    R5, #2
        MOV     R10, [R4]
        MOV     R11, [R4+#2]
```

With a = 0x0003FFFE the second word is read at 0x030000, not 0x040000.
The same happens with `p[1]` on a `const unsigned _huge *p`. The assembly
it replaces (session.a66's Add32_Carry) adds 2 to R4 with ADDC into R5 and
reads the second word with its own EXTS.

**Firmware meanwhile:** Add32_Carry stays in session.a66 (its callers in
tq_t1.a66 read R10/R11 after it, which `c166_return` now covers).

**State:** fixed in openc166-llvm 0.2.42: a `_huge` access at offset + 2
adds with `ADD`/`ADDC` into the segment and uses its own `EXTS` (`_far`
and `_shuge` stay one `EXTS`, no carry). Add32_Carry compiles to
`EXTS R5,#1 / MOV R10,[R4] / ADD R4,#2 / ADDC R5,#0 / EXTS R5,#1 /
MOV R11,[R4]`, as the assembly; it can move to C.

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
- With openc166-llvm 0.2.8 to 0.2.10: 136 bytes, 28 % fewer instructions.

## Phase 2 measurements: `asw/rt/rt_sat`

openc166-llvm 0.2.10, unchanged from 0.2.3 but for `Interp_U16` (earlier versions in brackets where they differed). 14 functions,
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
| Sat_Add_U16_FFFF | 14 | 12 | |
| Sat_Add_U32 | 20 | 20 | |
| Sat_Add_U16 | 16 | 14 | |
| Interp_U16 | 56 | 70 (72, 88) | issues 8, 11 fixed |
| Interp_S16 | 56 | 72 (88) | issues 8, 11 fixed |
| Interp_Lin_U32 | 42 | 54 (60) | issues 8, 11 fixed |
| Interp_Lin_S32 | 42 | 54 (60) | issues 8, 11 fixed |
| **Total** | **398** | **442** (444, 516) | |

The saturating adds are within a few bytes of the assembly (smaller for the
unsigned ones). With 0.2.1 the interpolation steps were 30-60 % larger and
ran about 75 % (16-bit) and 37 % (32-bit) more instructions; with 0.2.3 they
are 29 % larger and run 33 % and 21 % more. Most of what is left is the two
branches each keeping their own copy of the tail. `Sat_Add_S8` tests bits 8
and 7 with `BCMP` since 0.2.3 (26 bytes, 2 less than the assembly). Computing the step once instead
of in both branches makes `Interp_U16` 18 bytes smaller but 35 % slower, so
the module keeps the branches.

## Phase 2 measurements: `asw/rt/rt_ip2d` (the 2D table lookups)

openc166-llvm 0.2.10 (0.2.8 and 0.2.9, 0.2.6, 0.2.5, then 0.2.3, in brackets). 4 functions, 3000
differential runs each (random tables in RAM, and the firmware's own
calibration curves), identical results.

| Function | asm | C | Instructions |
|----------|----:|--:|-------------:|
| Get_IP_Word_2D_Table_DWord_YWord | 130 | 146 (148, 144, 164, 204) | +33 % (+32 %, +45 %, +112 %) |
| Get_IP_Byte_2D_Table_DWord_YWord | 138 | 150 (154, 172, 206) | +21 % (+33 %, +43 %, +96 %) |
| Get_IP_Byte_2D_Table_DWord_YByte | 138 | 162 (164, 180, 220) | +42 % (+51 %, +65 %, +126 %) |
| Get_IP_Word_2D_Table_DWord_YByte | 140 | 154 (156, 162, 180, 232) | +32 % (+46 %, +61 %, +132 %) |
| **Total** | **546** | **612** (616, 624, 696, 862) | |

The assembly reads the axis through DPP0 (switched to the axis page for the
search) and the table with `EXTP`; the C reads both with `EXTP` through
`_mkfp` (issues 12, 13), so DPP0 stays 24h. Since 0.2.6 the search step is
5 instructions (issue 16), the byte axes compare with `CMPB` (issue 17) and
the rounding is the assembly's 2 instructions (issue 18). Since 0.2.8 the
search compares in memory (`EXTP` / `CMP Rn, [Rw]`, 4 instructions a step,
the assembly's 3 plus the `EXTP`), and the compare after the loop is left
out (issue 19). `Get_IP_Word_2D_Table_DWord_YWord` lost a point to a spill
(issue 22). The module stays in region F (RT has about 230 bytes left).

## Phase 2 measurements: `asw/rt/rt_ip3d` (the 3D table lookups)

openc166-llvm 0.2.10 (0.2.8 and 0.2.9, 0.2.6, then 0.2.5, in brackets). 7 functions, 3000 differential runs
each (random maps in RAM, and the firmware's own calibration maps), identical
results.

| Function | asm | C | Instructions |
|----------|----:|--:|-------------:|
| Get_IP_Word_3D_Table_DWord_XWord_YWord | 280 | 312 (320, 328, 390) | +35 % (+46 %, +61 %) |
| Get_IP_Byte_3D_Table_DWord_XWord_YByte | 296 | 352 (358, 368, 430) | +42 % (+53 %, +67 %) |
| Get_IP_Word_3D_Table_DWord_XWord_YByte | 286 | 322 (330, 340, 404) | +37 % (+49 %, +70 %) |
| Get_IP_Byte_3D_Table_DWord_XByte_YByte | 292 | 384 (396, 394, 474) | +52 % (+51 %, +59 %, +88 %) |
| Get_IP_Word_3D_Table_DWord_XByte_YWord | 290 | 334 (342, 350, 414) | +43 % (+51 %, +69 %) |
| Get_IP_Word_3D_Table_DWord_XByte_YByte | 296 | 340 (348, 362, 424) | +39 % (+51 %, +70 %) |
| Get_IP_Byte_3D_Table_DWord_XByte_YWord | 292 | 358 (366, 374, 434) | +49 % (+48 %, +56 %, +75 %) |
| **Total** | **2032** | **2402** (2460, 2516, 2970) | |

Two searches and up to three interpolation steps per lookup (issues 16-18,
fixed in 0.2.6); the assembly searches with memory compares through DPP0, which
the C leaves alone. Since 0.2.8 the C searches with memory compares too,
after an `EXTP` (issue 19). Interpolating out of line (`noinline`) makes the module
2368 bytes and costs 87-104 % more instructions than the assembly, so the
steps stay inline. In region F with the 2D lookups.

## Phase 2 measurements: `asw/rt/rt_axis` and `asw/rt/rt_ip` (split lookups)

openc166-llvm 0.2.10 (0.2.8 and 0.2.9, then 0.2.6, in brackets). 8 functions, 3000 differential runs each (random axes
and tables in RAM, and the calibration axes and tables the callers pass),
identical results in RAM and R4 (RL4 for the byte tables).
`Get_IP_Word_Y_Axis` was in `rt_ip.a66` and is in `rt_axis.c` now.

| Function | asm | C | Instructions |
|----------|----:|--:|-------------:|
| Get_IP_Byte_X_Axis | 94 | 98 (104) | +37 % (+52 %) |
| Get_IP_Byte_Y_Axis | 86 | 88 (94) | +27 % (+43 %) |
| Get_IP_Word_X_Axis | 94 | 88 (90) | +25 % (+34 %) |
| Get_IP_Word_Y_Axis | 84 | 82 (84) | +28 % (+37 %) |
| Get_IP_Word_2D_Table | 56 | 58 (60) | +19 % |
| Get_IP_Byte_2D_Table | 56 | 62 | +25 % |
| Get_IP_Word_3D_Table | 194 | 158 (166) | +22 % |
| Get_IP_Byte_3D_Table | 190 | 170 (174) | +40 % (+39 %) |
| **Total** | **854** | **804** (818, 834) | |

In the axis lookups most of it is the search loop: the assembly compares
the axis in memory through DPP0 (3 instructions a step), the C compares it
in memory after an `EXTP` (4; 5 with 0.2.6, which loaded it first). Since
0.2.8 the byte axes no longer compare again after the loop (issue 19); the
R6 save in `Get_IP_Byte_X_Axis` is still there (issue 20); issue 21 is in each interpolation step of the
table lookups, issue 20 again in `Get_IP_Byte_3D_Table`. Both modules are in
region RT, in the assembly's place.

## Phase 2 measurements: `asw/sys/sys_div`

openc166-llvm 0.2.10 (0.2.9, then 0.2.8, in brackets). 8 functions, 3000 differential
runs each, identical R4 (RL4 for `Div_Ratio_U8_Sat`).

| Function | asm | C | Instructions |
|----------|----:|--:|-------------:|
| MulDiv_U16 | 142 | 128 (130) | -0 % (-0 %) |
| Div_Q16_Round | 84 | 96 (110) | +30 % (+56 %) |
| Div_S32_S16_Round | 74 | 90 (92, 100) | +124 % (+142 %, +161 %) |
| Div_Frac_U16_Q16 | 36 | 36 (46) | +16 % (+64 %) |
| multipied_r12_r13_UGT_r14_rets_r4 | 38 | 52 (58) | +40 % (+58 %) |
| Div_S16_Round_Sat | 72 | 80 (92) | +18 % (+50 %) |
| Div_Ratio_U8_Sat | 30 | 38 (38) | +31 % (+31 %) |
| Div_U32_U16_Round | 40 | 42 (48) | +16 % (+35 %) |
| **Total** | **516** | **562** (564, 622) | |

The instruction counts include the runs that saturate early (a quotient
that doesn't fit is a short path in both). Since 0.2.9 the remainder comes
from MDH and the rounding is `CMP` / `SUBC`, as in the assembly (issues 23,
25); what is left is the overflow test before each division (the
assembly's V), a dead `MOV` and the negated rounding (issue 25) and, in
`multipied_...` and `Div_U32_U16_Round`, the copy of the product out of
MDL/MDH and back. `Div_S32_S16_Round` takes both magnitudes (5 more
instructions for the 32-bit one) and tests the signs again at the end;
dividing with `_div32` and testing DIVL's overflow before (a 32-bit
multiply and compare) ran 143 points more with 0.2.8 (+304 %).
`MulDiv_U16` keeps its shift written in words (issue 24); with 0.2.8 its
correction step had to be two `if`s (issue 27).

## Phase 2 measurements: `asw/sys/sys_mul`

openc166-llvm 0.2.10 (0.2.9 in brackets). 70 functions, 1500 differential runs each (3000 for
the divisions and the 32-bit multiplies), identical R4 (R4:R5 for the
long ones, RL4 where the callers read only that). Four functions are
aliases of others in C (no bytes of their own). With 0.2.8 the module was
2430 bytes; 0.2.9's inline 32-bit shifts (issue 24) let the shift helpers
be plain C and made them smaller.

| Function | asm | C | Instructions |
|----------|----:|--:|-------------:|
| MulDiv_S16_c | 110 | 114 (118) | +47 % (+77 %) |
| MulDiv_Round_S16 | 92 | 130 | +45 % |
| Div_U32_U16_Round32 | 52 | 74 (80) | +71 % (+57 %) |
| Clamp_S16_SignedLimit | 18 | 20 (30) | +14 % (+68 %) |
| Min_U16 | 12 | 10 | +15 % |
| Clamp_S16 | 20 | 16 (22) | +15 % (+44 %) |
| Ramp_Down_U16 | 20 | 28 | +60 % |
| Ramp_Toward_S16 | 36 | 38 | +5 % |
| Clamp_U16 | 20 | 16 (22) | +17 % (+29 %) |
| Max_U16 | 12 | 10 | +15 % |
| Min_S16 | 12 | 10 | +15 % |
| Clamp_S16_3arg | 20 | = Clamp_S16 | +46 % |
| Clamp_U16_v2 | 20 | = Clamp_U16 | +27 % |
| Ramp_Toward_U16 | 36 | 38 | +5 % |
| Max_S16 | 12 | 10 | +15 % |
| Mul_S16_Q9_Sat | 64 | 62 | +0 % |
| Ramp_S16_Q5 | 52 | 52 | +9 % |
| SignByBit7_fe0f | 24 | 44 | +84 % |
| Mul_Q14_Sat_S16 | 34 | 54 (52) | +224 % (+194 %) |
| MulDiv_S16_Sat | 48 | 86 | +55 % |
| Mul_Q15_Sat_Signed | 60 | 62 | +12 % |
| Mul_S16_Q7_Sat | 18 | 20 | +0 % |
| Read_MulDiv_MD | 12 | 18 | +75 % |
| Mul_S16_S32 | 38 | 38 | +0 % |
| Mul_U16_Hi | 8 | 8 | +0 % |
| Mul_S16_Sat16 | 56 | 76 | +50 % |
| Mul_Q15_Sat | 26 | 28 (30) | +42 % (+56 %) |
| Mul_U16_SatByte | 16 | 24 | +86 % |
| Mul_S16_Q15_Round | 52 | 52 (60) | +23 % (+46 %) |
| Mul_Shift_U16_Sat32 | 34 | 34 | +14 % |
| Mul_S16_Hi | 24 | 24 | +0 % |
| Mul_S16_Q23 | 32 | 38 | +21 % (+36 %) |
| Mul_U16_Sat16 | 16 | 22 | +88 % |
| MulDiv_S16_PSW | 78 | 94 | +71 % |
| Mul_S8_Q7_Sat | 48 | 48 | +18 % |
| Ret_Const_fe0f | 8 | 10 | +33 % |
| MulDiv_S16_Sat_v2 | 30 | 98 (100) | +368 % (+411 %) |
| Mul_Frac_U16_Sat | 24 | 30 | +25 % |
| Mul_S16_Hi_EAA0 | 24 | = Mul_S16_Hi | +0 % |
| Mul_Frac_Sat_x2 | 26 | 32 | +21 % |
| Read_MD_Signed | 34 | 44 | +38 % |
| MulAdd_U32_Sat | 36 | 56 (54) | +87 % |
| Shl3_Sat_S16 | 30 | 26 (28) | +21 % (+53 %) |
| ArgMax_U16_Arr | 28 | 36 | +52 % |
| Mul_Shift_U16_Sat | 38 | = Mul_Shift_U16_Sat32 | +12 % |
| Max0_S16 | 12 | 10 | +48 % |
| Lsr_U32 | 22 | 20 | +6 % |
| Mul_Shift_S16 | 84 | 86 | +15 % |
| Sat_Sel_S16 | 20 | 20 | +13 % |
| Sat_U16_IfOvf | 14 | 14 | +36 % |
| Abs_S16 | 10 | 10 (12) | +0 % (+76 %) |
| Sel_Ovf_U16 | 14 | 12 | +22 % |
| Sat_S8 | 22 | 24 (26) | -24 % (+5 %) |
| Lsr_U32_Ovf | 38 | 26 | -9 % |
| Shl6_Sat_S16 | 22 | 26 | +0 % |
| Sat_HiByte_ff | 14 | 14 | +0 % |
| Asr_S32 | 22 | 20 | +6 % |
| SatNeg_To_7fff | 14 | 14 | +47 % |
| Abs_S16_Safe | 12 | 22 | +0 % |
| Sat_Sub_S16_v2 | 28 | 32 (36) | +57 % (+116 %) |
| Sub_Floor0_S16 | 28 | 28 (32) | +12 % (+50 %) |
| Sat_Sub_S16 | 16 | 14 | +0 % |
| Abs_Diff_S16 | 10 | 10 | +0 % |
| sub_r12_13_ret_r4 | 12 | 10 | +10 % |
| Abs_Diff_U16 | 10 | 10 | +0 % |
| Sat_Sub_U16 | 12 | 10 | +10 % |
| Sat_Sub_S8 | 28 | 26 | +3 % (+47 %) |
| subtract_r12_r13_negate_if_not_rets_r4 | 10 | 12 (14) | +0 % (+59 %) |
| Sat_Sub_S32 | 32 | 24 | +13 % |
| Sat_Sub_S16_Min | 16 | 16 | +22 % |
| **Total** | **2032** | **2240** (2296) | |

The simple compares, clamps and saturating subtracts are within a few
instructions of the assembly; several are smaller. With 0.2.10 (issues
28-31 fixed) most of the rest got closer: the clamps from +29-68 % to
+14-17 %, `Abs_S16` and the negated difference to the assembly's count,
`Sat_Sub_S16_v2` from +116 % to +57 %. What is left, by cause: the
overflow tests before dividing (the assembly's V after `DIVL`/`DIVLU`:
`MulDiv_S16_Sat_v2` divides signed with `DIVL` and tests the result, the C
has to take magnitudes first, +368 %), the bytes of a product (issue 32:
`Read_MulDiv_MD`, `Mul_U16_SatByte`, `SignByBit7_fe0f`) and MULU's V,
which the C tests as `MDH != 0` (`Mul_U16_Sat16`, +88 %). Two got slower
with 0.2.10: `Mul_Q14_Sat_S16` (+224 %, the long division by 4000H as
shifts and the range test) and `Div_U32_U16_Round32` (+71 %; its 32-bit
increment written in words, the 0.2.9 workaround for issue 28, was 6
bytes larger and faster). One path per sign (`BY_SIGN`, as the assembly)
was 8 % faster than negating at the end in `Mul_S16_Q9_Sat` with 0.2.8;
with 0.2.10 negating at the end would make the six functions that use it
40 instructions (about 80 bytes) smaller and about 3 instructions a call
slower.

## Phase 3 measurements

openc166-llvm 0.2.8 to 0.2.10 (0.2.6, then 0.2.1, in brackets where they differed).

| Module | asm | C | Differential runs |
|--------|----:|--:|-------------------|
| `ar/ar_amp` | 130 | 130 (134) | 5 functions x 300 |
| `evap/evap_ratio` | 116 | 116 (118, 134) | 3000 + 300; `Calc_Evap_RBM_Cond` equal to the assembly since issue 10 |
| `scc/scc_eff_2` | 148 | 122 (126) | 3000 + 300 |

Since 0.2.8 the small reset functions store 0 with `MOV mem, ZEROS`, and
run as many instructions as the assembly (8-20 % more with 0.2.6);
`Calc_Eff_SCC_Upd` runs 30 % fewer (24 %).

Bit-addressable flags compile to single `JB`, `BSET` and `BCLR`
instructions, as in the assembly, so no flag update can be split by an
interrupt.

## 43. `_divu32` by a zero-extended byte calls `___udivsi3` instead of one `DIVLU`

**Component:** back end (openc166-llvm 0.2.40, `-Os`). With a word divisor
`_divu32` is one `DIVLU`; with an `unsigned char` divisor it becomes a far
jump to the 32-bit runtime division, which isn't linked (the build stops):

```c
#include <c166.h>
unsigned s; unsigned char n; unsigned w;
unsigned byte_div(void) { return _divu32((unsigned long)s << 6, n); }  /* JMPS ___udivsi3 */
unsigned word_div(void) { return _divu32((unsigned long)s << 6, w); }  /* DIVLU R10 */
```

The divisor's known range (0-255) probably lets the division be narrowed
or rewritten before the DIVLU pattern sees `udiv i32 x, zext i16 y`. Seen in
`tia.c` (Acq_TCO_Mes: the coolant ADC sum by its sample count, a byte);
the workaround is an empty `__asm__("" : "+r"(c))` on the word copy of the
count, which hides its range. Expected: one `DIVLU` for any divisor that
fits 16 bits.

The same with a constant divisor that isn't a power of two: `_div32` of
a product by 3 calls `___divsi3` (by 4 it is shifts with the rounding
fix-up, which gives DIVL's result while the quotient fits):

```c
int a, b;
int by3(void) { return _div32(_mul32(a, b), 3); }   /* JMPS ___divsi3 */
```

Seen in seg_er_2.c, where Mul_Div_S16 (MUL, DIVL) is inlined into its
caller with the divisor 4; a mutant with 3 didn't link.

**State:** fixed in openc166-llvm 0.2.43: a divisor known to fit 16 bits
(a zero- or sign-extended byte, a masked value) goes through
`DIVLU`/`DIVL`, `byte_div` is `MOVBZ R10,n / DIVLU R10`; with a constant
divisor the quotient's bound on the dividend counts, `by3` is `MUL /
DIVL R10`; a remainder by a constant is read from MDH. tia.c's
workaround is gone: Acq_TCO_Mes is one `DIVLU` without it.

## 44. A call through a constant function address goes through `___c166_icall`

**Component:** back end (openc166-llvm 0.2.43, `-Os`). A call to a fixed
address, written as a function pointer made from a constant (the
bootloader's routines, which no module makes PUBLIC), loads the address
into R4:R5 and jumps to the runtime's indirect-call helper, where one
`CALLS seg, sof` (or `JMPS` for a tail call) would do:

```c
typedef void (*tp_fn)(unsigned char obj);
#define TX ((tp_fn)0x8B0F6UL)
void f(void) { TX(0); }   /* MOV R12,#0 / MOV R4,#0B0F6H / MOV R5,#8 / JMPS ___c166_icall */
```

Seen in comm_build.c (L_A6632, L_A663A, L_A6642: the CAN layer's
callbacks into the bootloader's transport layer at 08B0F6H/08A8A6H).
Correct, a few instructions slower. Expected: `CALLS 08H, 0B0F6H`
(`JMPS` in tail position) when the pointer is a constant. A way to
declare a function at a fixed address (an attribute, or an `__asm__`
name resolved by an EQU) would serve as well.

**State:** fixed in openc166-llvm 0.2.45: a call through a constant
function pointer is one direct `CALLS`/`JMPS` (near code: `CALLA cc_UC`).
comm_build.c's three transport-layer callbacks are `JMPS 8, ...` now.

## 45. `_putbit` on an `_esfr` emits no `EXTR`

**Component:** back end (openc166-llvm 0.2.43, `-Os`). A bit set or clear
on an extended SFR (reg167.h's `_esfr`, 0F000H-0F1FFH) is emitted as a
plain `BSET`/`BCLR` with the ESFR's bit address. Without the `EXTR #1`
prefix the C167 decodes that bit address in the SFR space (0FF00H on),
so the instruction changes the SFR at the same short address instead;
the assembler warns (A111, access to extended SFR outside an 'extended'
sequence):

```c
#include <c166.h>
#include <reg167.h>
void f(void) { _putbit(0, XP1IC, 6); _putbit(1, XP1IC, 6); }
/* BCLR XP1IC.6 / BSET XP1IC.6 (6EC7 / 6FC7): clears and sets CC15IC.6 at
   0FF8EH, not XP1IC.6 at 0F18EH */
```

Expected: `EXTR #1` before each (or one `EXTR #n` over a run of them,
up to 4 instructions), as the assembly does (`EXTR #01H / BCLR XP1IC.06H`,
D180 6EC7). Likely the same for `_getbit`, `_bfld` and a `JB`/`JNB` on an
`_esfr` bit, and for reads and writes of an `_esfr` word by its short
`reg` address.

Blocks: comm_ccp_2, comm_objects, comm_seed (the CCP DAQ services mask
the CAN interrupt with XP1IC.6), ivvt_pwm, diag_output.

**State:** fixed in openc166-llvm 0.2.44: `_esfr`/`_esfrbit` (and
reg167.h's extended registers and bits) get `EXTR #n` before every short
access: `BSET`/`BCLR`/`JB`/`JNB`/`BMOV`, a one-bit `|=`/`&=`, and the
other `reg`/`bitoff` forms. One `EXTR` covers a run of up to 4, a jump
only as the last. `_bfld`, `_testclear` and `_testset` add it too; a
two-bit `BMOV` into an extended SFR goes through a register instead. Word
accesses through a 16-bit `mem` operand need none and get none. The
firmware builds to the same image as with 0.2.43.

## 46. `_bfld` emits a no-op `BFLDL`/`BFLDH` for the byte its mask leaves alone

**Component:** `c166.h` (openc166-llvm 0.2.44, the `_bfld` macro). The
macro always emits both halves, `BFLDL` with the mask's low byte and
`BFLDH` with its high byte, so a mask within one byte gets a second
instruction with mask 0. For an `_esfr` that is two more words (its
`EXTR #1` too):

```c
#include <c166.h>
#include <reg167.h>
void f(void) { _bfld(CC30IC, 0xFF, 0x53); _bfld(CCM7, 0x0F00, 0x0A00); }
/* EXTR #1 / BFLDL CC30IC, #255, #83 / EXTR #1 / BFLDH CC30IC, #0, #0
   BFLDL CCM7, #0, #0 / BFLDH CCM7, #15, #10 */
```

The empty half reads and writes its byte back unchanged (a
read-modify-write of the SFR, harmless for the mode and interrupt
control registers seen so far, but not nothing for a register whose
bits hardware sets in between). Expected: only the half (or halves)
whose mask byte isn't 0, as the assembly has it (`EXTR #01H / BFLDL
0F18CH, #0FFH, #053H / BFLDH CCM7, #0FH, #0AH`). Workaround: none needed
(correct, two words longer). Seen in sys_output.c (2026-12-06).

**State:** fixed in openc166-llvm 0.2.46: only the halves whose mask
byte isn't 0 (and their EXTR). The firmware's C dropped 64 instructions
(sys_output, sys_adjust, sys_outc, sys_combustion).

## 47. `_using(bank)` prints `0xFC56 REGDEF R0-R15`, which the assembler rejects

**Component:** back end, assembly printer (openc166-llvm 0.2.46). An
interrupt function with `_using` gets its bank declared with the address
in C notation, and the switch and R0 copy too:

```c
extern void f(void);
void _interrupt(-1) _using(0xFC56) h(void) { f(); }
/* MOV DPP3:0xFC56, R0 / SCXT CP, #DPP3:0xFC56 ... POP CP / RETI
   0xFC56 REGDEF R0-R15     <- error A6: syntax error */
```

The REGDEF line fails to assemble (A6); `0xFC56` in the two
instructions is accepted. Expected: A166 notation (`0FC56H`), as
everywhere else in the output. Blocks C interrupt handlers with a
register bank of their own (docs/c-migration.md, interrupt handlers).

**State:** fixed in openc166-llvm 0.2.47: a bank given as an address is
printed `0FC56H` and gets no REGDEF. The same release copies the
interrupted R0 into the bank (`MOV DPP3:0FC56H, R0`) only when the
handler reaches the user stack (locals, spills, calls, inline asm naming
R0); a handler without a stack just switches with `SCXT CP`.

## 48. An interrupt function with inline assembly saves MDC/MDH/MDL it doesn't use

**Component:** back end (openc166-llvm 0.2.46, `-Os`). When an
`_interrupt` function's body has inline assembly (`_bfld` is a macro
around it), the prologue and epilogue save the multiply/divide unit
even though nothing in the function uses it:

```c
#include <c166.h>
#include <reg167.h>
void _interrupt(-1) h(void) { _bfld(SSCTIC, 0xC0, 0); }
/* SCXT MDC, #0010H / PUSH MDH / PUSH MDL / BFLDL SSCTIC, #192, #0 /
   POP MDL / POP MDH / POP MDC / RETI */
```

Correct, six instructions more. Expected: the MD registers saved only
when the function (or a callee) uses them, or the inline assembly's
clobbers name them; `_bfld`'s `asm` only clobbers memory. Seen in
comm_pwm3_rst.c and sys_call_rst.c (2026-12-06).

**State:** fixed in openc166-llvm 0.2.47: inline assembly saves the MD
registers only if its text names MUL/DIV or an MD register. The two
handlers lost their six instructions each (28 bytes).

## 49. The 5WY19 board has no flash behind CS1: the bootloader can't erase or program

**Component:** openc166 simulator, board `5wy19` (openc166 0.7.70). Needed
for Phase 4 (the bootloader in C): a whole KWP flashing session in the
simulator, before the bench.

The bootloader programs the flash through a second window, chip select CS1
from 100000H (cstart: `ADDRSEL1 = 1008H`), at the flash address + 100000H
(the 512 KB chip repeats: 1A0000H is the sector the CPU reads at 0A0000H
through CS0). The board has nothing there ("CS1: none", `unmodelled`), so
the RAM flash driver polls a status that never changes and the KWP request
never gets an answer.

What the driver writes (16-bit stores, `BL_FlashDriver_RamCode_Erase` /
`_Program` in firmware/bsw/bootloader.a66, run from RAM at 0C000H):

    erase:    2244H -> 10AAAAH, 8811H -> 105554H, 0005H -> sector (1A0000H)
    program:  2244H -> 10AAAAH, 8811H -> 105554H, 0044H -> 10AAAAH,
              data word -> address + 100000H

then it polls the target through CS1 (`BCMP R2.6,R1.6`: DQ6 toggle, and
bit 2) and verifies through CS0 (address - 100000H). These are the AMD
commands (AAH -> 5555H, 55H -> 2AAAH, 30H sector erase, A0H program, word
addresses) with the board's data lines permuted between the CPU and the
chip: AAH arrives as 2244H, 55H as 8811H, 30H as 0005H, A0H as 0044H (same
number of bits each). Data goes through the same lines both ways, so
programmed data reads back unpermuted; only the command decoder sees the
permutation. Not all of the bit map follows from these four values (bits 4,
5 and 7 do: 4 -> 0, 5 -> 2, 7 -> 6).

**Repro:** boot the firmware image with `serial_echo = True`, fast init,
`81`, `10 85`, `27 01` / `27 02` with GKFlasher's key (0x9360, 0x24 rounds
of `key*2 ^ seed`), then `31 00` (erase the program area): no answer; the
CPU loops in RAM at 0C0A2H-0C13AH and `unmodelled` lists the CS1 writes.

**Wanted:** the chip behind CS1 (and CS0's reads of it) as an AMD-style
NOR flash: the unlock and erase/program commands through the board's
permutation, sector erase to FFH, programming that only clears bits, the
status bits while busy (a realistic or short busy time), and the read array
mode after. Then `tests/` can run a whole flashing session (erase, download,
transfer, verify) against the bootloader.

**Firmware meanwhile:** the session runs in the simulator up to the erase
(fast init, programming session, security access). The flash driver itself
stays in assembly either way: it runs from RAM and moves as one block.

**State:** fixed in openc166 0.7.76: CS1 is the same chip as CS0 (board
option `"cs1": {"same_as": "cs0"}`), and the flash's `"data_lines"` option
gives the board's data-line order, which commands, IDs and status bits go
through (AAH = 2244H, 55H = 8811H, 80H = 0040H, 30H = 0005H, A0H = 0044H,
F0H = 0055H; DQ7 is polled as bit 6, DQ5 as bit 2). Correction to the
above: `BCMP/JNB R2.6` is DQ7 data polling, not a DQ6 toggle, and bit 2 is
DQ5 (time limit). The release also fixed reads in the 50 us after a sector
erase command, which returned the array instead of the status. Datasheet
timings: 1 s a sector, 12 us a word (the driver gives up after 30 s).
`tools/kwp_session.py --scenario flash` uses it.

## 50. A far read with a constant segment loads the segment into a register every iteration, and copy loops address base + index

**Component:** back end (openc166-llvm 0.2.47, `-Os`). Performance only.

```c
#define PAGE0_BYTE(off) (*(const unsigned char _huge *)(unsigned long)(unsigned)(off))
void c(volatile unsigned char *can, unsigned objects) {
    unsigned i;
    for (i = 0; i < 0xF0; i++) can[0x10 + i] = PAGE0_BYTE(objects + i);
}
```

The loop is 9 instructions a byte:

    MOV R10, R13 / ADD R10, R4 / MOV R5, #0 / EXTS R5, #1 /
    MOVB RL1, [R10+#0FFF0H] / MOV R10, R12 / ADD R10, R4 /
    MOVB [R10], RL1 / CMPI1 R4, #0FFH / JMP cc_NE

Expected about 5: the segment is the constant 0, so `EXTS #0, #1` (the
immediate form) with no register for it, and the two addresses as pointers
incremented once each (`MOVB [Rd+], ...` or ADD #1), as the assembly does:

    EXTP R15, #1 / MOVB RL4, [R14] / MOVB [R12], RL4 / ADD R14, #1 /
    ADD R12, #1 / CMPI1 R13, #0EFH / JMPR cc_SLT

Written with pointers incremented in the loop (`*d++ = PAGE0_BYTE(src); src++;`)
the compiler produces the same base + index form. With a `_huge` or `_far`
pointer incremented in the loop it is 11-13 instructions a byte, since each
increment carries into the segment word (correct for `_huge`, which may
cross segments).

**Firmware meanwhile:** bsw/boot_can.c reads page 0 as above: the CAN
loaders take 40% more instructions than the assembly (once, at start-up)
instead of 96% with an incremented `_huge` pointer.

**State:** fixed in openc166-llvm 0.2.48: a far access with a constant
segment or page uses `EXTS #seg` / `EXTP #pag` with no register, and loop
strength reduction no longer treats register + register addressing as
free, so a copy loop steps two pointers: `EXTS #0H, #1 / MOVB RL5, [R13] /
MOVB [R12], RL5 / ADD R13, #1 / ADD R12, #1 / CMPD1 R4, #1 / JMP`. The
firmware's C as a whole: 48014 -> 47942 instructions. boot_can.c's copy,
written with increments, now runs as many instructions as the assembly.

## 51. clang crashes (SIGSEGV) in the branch relaxation pass on the bootloader's 31H handler

openc166-llvm 0.2.49 crashes compiling `KWP_BL_SID_31_StartRoutineByAddress`
(bsw/boot_routines.c as first written):

    4.	Running pass 'Branch relaxation pass' on function '@"\01KWP_BL_SID_31_STARTROUTINEBYADDRESS"'
    clang: error: clang frontend command failed due to signal

A reduced file (preprocessed, 57 lines, `-Os`, also with `-O2` and with
`-fno-jump-tables`) is [repro/issue51_branch_relax.c](repro/issue51_branch_relax.c):

    clang --target=c166 -mabi=small -Os -std=c99 -ffreestanding -fno-builtin \
          -nostdlibinc -S -o /dev/null docs/repro/issue51_branch_relax.c

The crash needs the switch's 02H case as it is: a call to a near function
(`BL_Routine_ComputeChecksum`, `.c166.near`) whose result is tested, two
`__c166_putbit`s on the same volatile bit word, and the other branches of
the function around it; a hand-written reduction of that case alone
compiles. Removing the case, or moving it into a function of its own,
avoids it.

**Firmware meanwhile:** bsw/boot_routines.c had case 02H as a static
noinline function until the fix.

**State:** fixed in openc166-llvm 0.2.52: C166DeadExtends turned "Jcc far;
JMP to a return block" into "Jcc far; RETS" before branch relaxation, and
relaxing the out-of-range bit test on that unanalyzable block crashed; the
rewrite now waits until after relaxation when a conditional branch comes
first (lit test CodeGen/C166/branch-relax-return.ll). The case is back in
the switch.

## 52. A `c166_regparam` in a callee-saved register, passed on unchanged, is saved and restored and blocks the tail call

**Component:** back end (openc166-llvm 0.2.52, `-Os`). Performance only.

Found when the shared headers made three hidden register inputs explicit
(`IVVT_MesStep_Start` passing R6 to `IVVT_OCV_Meas_1`, `Sched_Diag_Tasks` and
`Set_Conf_VIN_Diag` passing R8 down to `Find_Fmy_Slot`). Before, the C left
the register alone and the callee read it as it arrived; with the value a
parameter the code is the same but for a save and restore of the register
around the body, and the last call is `CALLS` + `RETS` instead of `JMPS`.
The register is callee-saved and nothing in the function changes it, so
neither is needed. [repro/issue52_regparam_passthrough.c](repro/issue52_regparam_passthrough.c):

    clang --target=c166 -mabi=small -Os -std=c99 -ffreestanding -fno-builtin \
          -nostdlibinc -S -o - docs/repro/issue52_regparam_passthrough.c

gives

    MOV     [-R0], R8
    CALLS   SEG H, SOF H
    CALLS   SEG G, SOF G
    MOV     R8, [R0+]
    RETS

where `CALLS SEG H, SOF H` and `JMPS SEG G, SOF G` would do. In `LS_Diag_Group_2`
(asw/cat/cat_ls.c), which passes R9 to `Calc_LSH_Up_OBD2_Temp` and
`Diag_LS_Up_Response`, the value is also kept in R6 and copied to R9 before
each call, with R6 spilled.

**Firmware meanwhile:** nothing; it costs 4-10 bytes
in each of cop.c, vin.c, ivvt_cam_3.c and cat_ls.c (a word of stack each).

**State:** open.

## 53. A constant used as an operand after a call is kept in a callee-saved register

**Component:** back end (openc166-llvm 0.2.52, `-Os`). Performance, and the
stack layout of functions that pass a local's address on.

Issue 36's fix loads a constant again after a call when the later use is
an argument. When the later use is an operand (`ADD Rn, mem`), the
constant is still kept in a callee-saved register across the call. Found
when the differential tests began comparing the address the NVM saves pass
to the elevated write: `Store_Knks_Gain_NVM` (asw/knk/knk_maps.c) passes
5D2H to `nvm_write` and then adds it to the block's offset for `nvm_sum`,
so R6 is saved and its stack word lies 2 bytes deeper than the
assembly's. [repro/issue53_const_operand_after_call.c](repro/issue53_const_operand_after_call.c):

    clang --target=c166 -mabi=small -Os -std=c99 -ffreestanding -fno-builtin \
          -nostdlibinc -S -o - docs/repro/issue53_const_operand_after_call.c

gives

    MOV     [-R0], R6
    MOV     R6, #1490
    MOV     R13, #4
    MOV     R12, R6
    CALLS   SEG _w, SOF _w
    ADD     R6, NOF _base
    MOV     NOF _r, R6
    MOV     R6, [R0+]
    RETS

where `MOV R12, #1490 / MOV R13, #4 / CALLS _w / MOV R4, #1490 /
ADD R4, NOF _base / MOV NOF _r, R4 / RETS` is 7 instructions, no stack.

**Firmware meanwhile:** nothing. test_knk_maps leaves bl_exec_src_ptr out
for `Store_Knks_Gain_NVM` (the sum in the stack word is compared).

**State:** open.
