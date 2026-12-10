# Rewriting the firmware in C

The rewrite is done: what stays assembly, and why, is under
[Stays in assembly](#stays-in-assembly); how to write a module now is in the
README's [Writing code](../README.md#writing-code). This document is the plan
and the log of the work, kept for the reasons behind the code: why a function
takes a register parameter, why a module sits where it does in the layout,
what each compiler issue cost.

Plan for moving OPENGK01 from C166 assembly to C, compiled with openc166's C
compiler (Clang with a C166 back end, [openc166-llvm](https://github.com/Dante383/openc166-llvm)).
This is the compiler's first large user, so finding and fixing compiler issues
is part of the work, not a side effect.

## Approach: one module at a time

The asw build links every module separately and places it from
`firmware/layout.txt`, so a `.c` file can replace one `.a66` file and every step
still produces a flashable image. The asw code already follows the TASKING
Classic convention the compiler targets: R0 is the user stack, arguments are in
R12-R15, results in R4 (R4:R5), R6-R9 are callee-saved.

The bootloader goes **last**, not first:

- it is about 12,500 lines and 200 functions (KWP2000, CAN, flash programming,
  cstart);
- other code jumped to fixed addresses inside it (the reset vector, page 0's
  KWP tables, `custom/kwp_program_rx.a66` and `custom/kwp_compression.a66` with
  `JMPS 8,0E10CH`), so a rewrite would have moved all of them. Symbolic since
  Phase 4a;
- it is the recovery path. A bug there turns a bad flash into bench/BSL
  recovery instead of a reflash over K-line.

## Phases

### Phase 0: toolchain and build (image stays byte-identical)

- Pin the openc166-llvm clang release and openc166 >= 0.6.0 (the C runtime came
  in 0.6.0) locally and in CI. Now openc166-llvm 0.2.40 and openc166 0.7.48.
- `tools/build.py` compiles `firmware/**/*.c` to A166 text and feeds it into
  the same asw link as the `.a66` modules, so `layout.txt`, the near-reference
  check, `make reloc`, the checksums and the A2L keep working. `layout.txt`
  accepts `.c` entries.
- C headers generated from `firmware/inc/zone_syms.inc` and
  `firmware/cal/cal.inc`, so C uses the same names: RAM variables, `DEFA`
  bitwords, calibration labels. A `/*@a2l ...*/` comment form lets C define
  annotated objects for `tools/gen_a2l.py`.
- Function declarations shared by path, one header per directory next to its
  code (`asw/dtc/dtc.h`, `bsw/boot.h`, `firmware/` is on the include path):
  every function called from another module, whether its definition is C or
  assembly, with its `__asm__` name, in a section named after the defining
  module. The defining C file includes its own header, so a declaration that
  no longer matches its definition doesn't compile. A module declares
  locally only what no other module calls. Before these (2026-12-09) each
  file declared what it called, and 62 functions had drifted: the C
  definitions took pointers where callers passed addresses, kept arguments
  the assembly had passed through, or read a register (R6, R8, R9) their C
  callers never set and left there by luck; those are parameters now.
  `BIT(n)` and `TST(w, n)` are in `firmware/inc/bits.h` (221 modules had
  their own copy); other shorthands (`W`, `B`, `U8`) differ by module and stay
  local.
- After the port (2026-12-10): the 21 modules split off an assembly module so
  that part could be C first (`sys_outc.c`, `tia_mes.c`, `cp_entry.c`, ...)
  are merged back into the C module their origin became, in the layout's
  order, so each OEM module is one file again; their tests keep their names.
  The notes below name them as they were then.
- `ZS_U8(x)`/`ZS_U16(x)` on a symbol that zone_syms.h already types that way
  look redundant (667 of them, 2026-12-10), but they are not: through the
  typed symbol the compiler knows the store can't alias the far reads around
  it and reorders them, which takes more registers (17 modules grew, backup.c
  by 14 instructions). Through the address the C keeps the assembly's order.
  Leave them.
- A differential test harness on openc166's simulator: run the original asm
  function and the C version from the same random RAM, calibration and register
  state, compare what each wrote to memory and returned.

### Phase 1: `custom/boost_estimate.a66` (done)

86 lines, our own code, one call site (`asw/map.a66`). Small, but it touches
RAM variables, bit tests and a 32/16 `DIVLU`.

Done: `custom/boost_estimate.c`, checked by `tests/diff/test_boost_estimate.py`
(5000 random runs against the assembly). The assembly preserved every register
it used; the C follows the TASKING convention instead, which the call site
allows (`Calc_AirCharge_Model` returns right after it, and its caller's next
function sets R4 before reading it). Sizes and compiler findings are in
[compiler-issues.md](compiler-issues.md).

Learned: the generated headers declare RAM variables as `extern`s (bound to
their addresses by a generated module of PUBLIC EQUs), not macros, which
would clash with local names such as `map`.

### Phase 2: `asw/rt/`

Pure functions (saturating math, interpolation, `Get_IP_*`): hot, and easy to
test exhaustively. The RT region (0xFE200, about 7.5 KB) has almost no room left,
so code size is critical here.

Progress: `rt/rt_sat.c` (done; 14 functions, `tests/diff/test_rt_sat.py`).
Callers were checked first: all about 440 call sites use `CALLS`, read only
R4/R5 (RL4 for the byte functions) and callee-saved registers afterwards, and
none tests flags after the call. The C takes word arguments and repeats the
assembly's word arithmetic, so it matches for any input, not only for
properly extended bytes. Some OEM names don't describe the function
(`Sat_Add_S16_v2` is unsigned + signed clamped to 0..FFFFh; `Sat_Add_U16`
compares signed); the names stay, the C comments say what each one does.
Compiler issues 8 and 9 (multiplies, 32-bit overflow) are fixed in
openc166-llvm 0.2.2, so the rest of `rt/` can follow.

`rt/rt_ip2d.c` (done; the four 2D table lookups, `rt_y*`,
`tests/diff/test_rt_ip2d.py`). A descriptor gives the table and the axis as
page offset and page; every descriptor the firmware passes (86 calls here,
173 with the 3D lookups) has offsets below 4000H in the calibration pages
24H-26H. The assembly switched
DPP0 to the axis page during the search; the C reads both with `EXTP`
(`_mkfp`) and leaves DPP0 alone, so an interrupt can no longer run with DPP0
pointing at a table. Callers of the byte variants read RL4 only, and no
caller reads flags or MDL/MDH after a lookup. With openc166-llvm 0.2.8 the C
is 13 % larger and runs 21-42 % more instructions (14 % and 32-51 % with
0.2.6, before loads became memory operands; 27 % and 43-65 % with 0.2.5, before compiler issues 16-18 were fixed; 58 % and about twice with
0.2.3), so it sits in region F for now.

`rt/rt_ip3d.c` (done; the seven 3D table lookups, `rt_x*`,
`tests/diff/test_rt_ip3d.py`). The same search on each axis, then up to three
interpolation steps; the two modules share `rt/ip.h`. R13 goes with the
descriptor's first axis and R14 with the second, so the OEM's X is the
second axis and Y the first (`..._XByte_YWord`: R14 on bytes, R13 on words).
In the byte-table variants the assembly lets the high byte of a byte-axis
input into one interpolation operand; the C does the same. For R13 no caller
gives it a high byte, but ti_cast passes `vo`, a word, in R14 to
`..._XByte_YByte`. As with the 2D lookups the callers read RL4 only from the
byte variants, nothing after a lookup reads flags (one caller pushes R5 and
pops it into a register it overwrites), and DPP0 stays 24H. With openc166-llvm 0.2.8
the C is 21 % larger (2460 bytes, against 2032) and runs 35-51 % more
instructions (2516 bytes and 46-59 % with 0.2.6, before loads became memory
operands; 46 % and 61-88 % with 0.2.5, before compiler issues 16-18 were
fixed); what's left is mostly the `EXTP` before each read (the assembly
switches DPP0) and the interpolation steps (issue 21).
With 0.2.5, interpolating out of line would have saved 600 bytes and cost
about 25 % more instructions, so it stays inline.
The module is in region F with the 2D lookups.

`rt/rt_axis.c` (done; `Get_IP_Byte_X_Axis`, `Get_IP_Byte_Y_Axis`,
`Get_IP_Word_X_Axis`, `Get_IP_Word_Y_Axis`, `tests/diff/test_rt_axis.py`).
The first half of a split lookup: the search on one axis, with the index,
fraction and (X only) breakpoint count left in RAM for the table lookups of
`rt_ip.c` (`ip_idx`/`ip_frac` for Y, `knk_idx_base`/`g_f518`/`g_f8c0` for
X; `rt/ip.h` names them). All 405 call sites pass a calibration axis as
POF/PAG, so the offset is below 4000H and the C reads with `EXTP` instead of
switching DPP0. No caller reads a register or the flags afterwards. With
openc166-llvm 0.2.8 the C is 356 bytes (358 in assembly) and runs 25-37 %
more instructions (372 bytes and 34-52 % with 0.2.6); one store block at the
end (not the assembly's two exits) was faster here than ip_find with stores
after it (42-56 % with 0.2.6). Each search step is the assembly's 3
instructions plus an `EXTP`; compiler issue 20 still costs
`Get_IP_Byte_X_Axis` a saved register.

`rt/rt_ip.c` (done; `Get_IP_Word_2D_Table`, `Get_IP_Byte_2D_Table`,
`Get_IP_Word_3D_Table`, `Get_IP_Byte_3D_Table`, `tests/diff/test_rt_ip.py`).
The second half: the table read at the indices in RAM, interpolated along
the row, then between the rows, rounded half up with `ip_lerp` as in the
other lookups. Callers pass the table as page offset and page (mostly
POF/PAG; a few from descriptors in ROM) and read RL4 only from the byte
tables; nothing reads flags, MDL/MDH or other registers afterwards. With
0.2.6 and 0.2.8 the C is 462 bytes (496 in assembly) and runs 19-39 % more
instructions: issue 21 (a compare before each interpolation's subtraction)
and, in `Get_IP_Byte_3D_Table`, issue 20 again (R6 saved). Both modules stay
in region RT, in the assembly's place; with them `rt/` is all C.

The rest of region RT is runtime too, still in assembly under `sys/`:
`sys_div`, `sys_mul`, `sys_axis`, `sys_far`, `sys_dword`, `sys_xbyte`,
`sys_xbyte_2`, `sys_xword` (about 4.8 KB). They go next, in that order;
the last six (about 2.3 KB, table reads) are left.

`sys/sys_div.c` (done; the eight rounding and saturating divisions,
`tests/diff/test_sys_div.py`, 3000 runs each with quotients at the 16-, 15-
and 8-bit limits and remainders at the rounding tie). All 187 call sites read
R4 only (RL4 from `Div_Ratio_U8_Sat`), not the flags or MDL/MDH. C has
neither DIVLU's V nor its remainder: the overflow is tested before
dividing (high word below the divisor), the remainder comes from the
quotient (compiler issue 23), `Div_S32_S16_Round` divides the magnitudes
with `DIVLU` instead of `DIVL`, whose overflow is harder to test first.
`Div_Q16_Round` and `Div_S16_Round_Sat` keep the assembly's one path per
sign: 42 and 30 bytes more than negating at the end, 47 and 48 points
fewer instructions (with 0.2.8). Writing it found issues 23-27; 24 (a
variable 32-bit shift calls `___lshrsi3`) blocked the first build. With
openc166-llvm 0.2.10 (0.2.9 fixed 23, 25 and 27 and most of 24) the module
is 562 bytes (622 with 0.2.8, 516 in assembly) and runs as many
instructions as the assembly (`MulDiv_U16`) to 16-40 % more, 124 %
(`Div_S32_S16_Round`, magnitudes and an overflow test where the assembly
has DIVL's V). In region RT, in the assembly's place.

`sys/sys_mul.c` (done; the 70 multiply, clamp, ramp, shift and saturating
subtract helpers, `tests/diff/test_sys_mul.py`, 1500-3000 runs each with
products at each saturation threshold, quotients at the limits, rounding
ties, shift counts past 15). Every caller reads R4 (R4:R5 from the long
ones, RL4 from twelve) and no flags or MD. Many OEM names say little
(`MulDiv_S16_PSW` is a saturating 32x16 multiply, `Read_MulDiv_MD` reads no
MD, `Sat_Sub_S16_v2` compares unsigned); the C comments say what each
computes, quirks included (`Mul_S16_Q9_Sat` keeps 16 bits of the product
and saturates on bit 15 alone, `Mul_S16_Q7_Sat` never looks at the high
word). Three functions were copies of others (`Clamp_S16_3arg`,
`Clamp_U16_v2`, `Mul_S16_Hi_EAA0`) and `Mul_Shift_U16_Sat` computes the
same as `Mul_Shift_U16_Sat32`: they are aliases now (`NAME EQU LABEL`,
which `tools/build.py` adds to the symbol table). Two things the C can't
copy, checked at the callers: `Lsr_U32_Ovf` with a shift of 0 also read the
caller's R3 (its one caller only shifts by 0 with a nonzero high word, where
R3 doesn't matter), and `MulDiv_S16_PSW` left the sign in PSW.USR0 (no
caller reads it). The signed helpers keep the assembly's one path per sign
(`BY_SIGN`). With openc166-llvm 0.2.10 it is 2240 bytes against 2032
(2296 with 0.2.9, 2430 with 0.2.8), region RT 67 % full; most functions
run 0-60 % more instructions than the assembly, a few far more where the
assembly used V after a division (`MulDiv_S16_Sat_v2`, +368 %). Writing it
found compiler issues 28-32; 0.2.10 fixed 28-31.

### Phase 3: the rest of asw, bottom of the call graph up

Plausibility and diagnostics first, then the engine functions, `comm/` later,
`sys/` (interrupts, OS, drivers) last. The OEM code was most likely built with
TASKING, so per-function size comparisons measure the compiler's code quality.
Budget: about 103 KB of free flash.

Progress: `ar/ar_amp.c`, `evap/evap_ratio.c`, `scc/scc_eff_2.c` (small
modules whose callers read no registers after the call). C callers of the
runtime include `inc/rt.h`.

2026-12-01 (one night, unattended): about 75 more modules, one commit each,
each with its differential test (`git log --grep 'phase 3'`). Notes from
them:

- Byte arguments: the compiler assumes a `char` parameter arrives extended;
  the assembly only looked at the low byte. Take words and narrow inside
  (comm_record).
- `MOV Rn, 0FE0EH` after a multiply is MDL (the low word), not MDH.
- Flag bits (0FD00H-0FDFFH) always with `_putbit`, one BSET/BCLR each (compiler
  issue 33 made it necessary; fixed, it stays the convention); after
  each build: `grep -rnE 'MOVB?\s+0FD[0-9A-F]{2}H, *R|ORB?\s+0FD|ANDB?\s+0FD' build/c/`.
- Functions called with CALLA are `_near`, tested with `Case(near=True)`.
- Pointer-table targets (L_AFFFE, L_AE6B2) are ordinary C functions.
- Test buffers must not overlap the variables the function writes, and
  random structure pointers must not point into the stacks.
- The DTC table at 5230H (page 28H, 0A1230H) has 66h entries of 22 bytes:
  the codes at +0/+2/+4 and a far pointer to the entry's reset handler at
  +14/+16 (which differs between images, as the code moves). Indexes past
  the table read other data; the tests keep them below 60h. (Corrected
  2026-12-01: an earlier note here called the table code.)
- Region A is nearly full: iga_ref links in region E (removed from the
  region-A list), which needed one `@reloc-ok` in comm_magic.a66.

Left in assembly for now, with the reason:

- `tq/tq_fcut.a66`: Calc_FuelFlow_Add_CP is the jump-table dispatcher of
  fuel_flow (pushes R8/R9, `JMPI`).
- `bank/bank_o2.a66` (and the other OBD PID handlers): jump-table arms that
  take the buffer in R9, return the length in RL7 and jump into a shared
  tail.
- `conf/conf_m01.a66`: more OBD PID arms (as bank_o2).
- `cp/cp_deac.a66`, `di.a66`, `rel.a66`: jump-table dispatchers (`JMPI`)
  and near targets that jump into the shared tails of the purge state
  machine (L_B1FEE, L_B2692), which pop what the dispatcher pushed.
- `ivvt/ivvt_ocv.a66`: IVVT_OCV_Meas_1 tests RL6 without setting it when
  p_ivvt_cam_s isn't 0CBCAH (the caller's R6). C since 2026-12-03 (R6 as a
  `c166_regparam`, see below).
- `diag/diag_output.a66`: interrupt-time helpers in a section fixed at
  0A3750H, writing the ESFRs (`EXTR`) and leaving USR0. C since
  2026-12-06 (see below).
- `misc/misc_div.a66`: a 32-bit division runtime with its own convention
  (divisor in R10/R11, the sign word on the stack).
- `mode.a66`: Normalize_S32 and KWP_CommObj_SetPending are in the table at
  0A0418H that the bootloader calls through; the caller check can't see
  what the bootloader reads (Phase 4).
- `cp/cp_purge_2.a66`, `fuel/fuel_flow.a66`: jump-table targets that end
  in a shared tail popping R8/R9 their dispatcher pushed.
- `cps.a66`: CanPurgeSol_Adapt stores the caller's R9 on some paths. C
  since 2026-12-03 (R9 as a `c166_regparam`).
- `seg/seg_er_2.a66`: Mul_Div_S16 relies on DIVL's result on overflow. C
  since 2026-12-04 (`_div32(_mul32(a, b), c)`: MUL and one DIVL).
- `sys/sys_sub32.a66` (ADDRSEL2, interrupt-time write), `can1.a66` (CAN
  hardware), and `sys/`, `comm/` generally (drivers, interrupts) until
  Phase 4 work starts.

2026-12-01, day: 51 more modules (`git log --grep 'phase 3'`). Notes:

- A function returning `_Bool` returns it in USR0, as TASKING does, so
  `Sort3_Bytes` (sf), `Set_IVVT_Trip_Avl` (ivvt_short) and
  `AccInDelay_SetIfLonger` (accin_aj) are C; the differential tests compare
  it with `returns=("USR0",)`.
- `inc/nvm.h`: the NVM adaptation block (diag_f890/f892) for C: reads
  through `_mkfp` (EXTP), the elevated write and the xor_routine sum by the
  assembly's linear address.
- A call through a far function pointer is `CALLS ___c166_icall` with the
  target in R5:R4; `asw/rt/rt_icall.a66` supplies it (a `$CASE` module:
  the assembly's names reach the linker in upper case).
- Test inputs: Diag_DTC_* and the freeze frames read the list at 0C3DBH as
  indexes into the DTC table at 5230H: bound the list below 60h. can_fd58 bit 14 starts EEPROM writes through
  the bootloader, which the simulator doesn't finish; a read from a random
  flash page stops it. The elevated write only records its arguments
  (bl_exec_*): the bytes are copied later, so a test sees the arguments,
  not the data.

The flag-bit scan (`MOVB? 0FDxxH, R...`) flags one expected line:
`dtc_adaptive.c` stores the whole word dtc_status_work (`MOV 0FD78H, R4`),
as the assembly does; it isn't a read-modify-write of a bit. callers.py
reports "reads RH4" where C tests a byte with a word `AND` followed by
`MOVBZ` (`conf_ad_rst != 0 && != 2`); the MOVBZ drops RH4 again, so those
are false finds.

More test-input notes from the same day: the random RAM now keeps the
freeze-frame list (0C3DBH) below 60h itself (tools/difftest.py), so tests
no longer set it. idx_cp_prs_ring (0-15) and fmy_f_anz (0-5) must stay in
their ranges when a test reaches DiagCP_Acq_Dtp or Calc_Fmy_Count, which
loop over them; crc_status bits 11/12 run the bootloader's checksum. A
function that only calls others in a fixed order (Set_Out_FuelReq_3) can
be checked by comparing its calls with the assembly's in order, where
random RAM can't run it. A word on the user stack whose address the
elevated write records sits deeper in C (compiler issue 36); the tests
leave bl_exec_src_ptr out there. `_divu32` keeps a bare DIVLU's overflow
and division-by-zero results (maf_thr).

Learned: the differential tests must not fill the ESFR area
(0F000H-0F1FFH) with random bytes. Until 2026-11-29 they did, so XPERCON was
random and XRAM1/XRAM2 were switched off in many runs; RAM there then read
as flash and writes to it were lost in both images, unseen. The harness now
fills and compares only XRAM2, XRAM1 and the IRAM, and refuses to run if
XRAM is off; all tests were re-run.

2026-12-02/03: 12 more modules (tcu_s5aa, ivvt_cam_3, diag_s5c6, ti_vo,
plaus_tps, diagcp_cp_2, maf_tps, diag_trt, fsd, maf_variables, vls_down,
isapwm). Notes:

- Left in assembly, besides the list above: `diag/diag_s3da.a66` (its
  function reads R12/R13 on entry that its callers don't set for it; C
  since 2026-12-04),
  `imob/imob_comms.a66` (KWP arms sharing a tail that keeps R9),
  `comm/exec.a66` (the bootloader's interface, Phase 4) and, tentatively,
  `imob/imob_smartra_3.a66` (L_BD656, a label inside a function that
  another module jumps to). An exported label that is a whole function
  (an empty `RETS`, like L_CD90C in isapwm) is fine: C defines it as an
  empty function; so is a near jump-table arm that returns with its own
  `RET` (cp_purge.c: cp_deac.a66's table reaches it with `JMPI`, and
  L_B1FEE, the bare `RET` it jumps to, is an empty `_near` function).
- Also left in assembly (2026-12-03): `ivvt/ivvt_meas.a66`,
  `lsh/lsh_dur.a66` (arms that read the dispatcher's R6-R9 or RL6/R9 and
  pop what it pushed), `dtp/dtp_st6.a66`, `diagcp/diagcp_cp.a66` (DiagCP
  state arms ending in vap.a66's L_D3586, which pops the dispatcher's
  R8/R9 and returns for it), `imob/imob_fail.a66` (its own `JMPI` tables
  into labels inside imob_smartra), `imob/imob_sdr.a66` (KWP arms reading
  R9), `session.a66` (helpers whose callers read R13-R15 or RL6 after
  them), `imob/imob_smartra_2.a66` (state arms that end in imob_smartra's
  L_BD656, the shared tail that pops the dispatcher's R6 and returns for
  it, `cat/cat_ls.a66` (LS_Diag_Group_1/2, entries of the task table at
  0A2260H, call routines that read registers neither group sets:
  Diag_LS_Down/Up_Response R8/R9 when lv_cam_ad_di_ivvt bit 9 is set,
  Calc_Lam_Ctl_Limits R7, Calc_TI_AD_ADD_MMV an R6 an earlier callee
  leaves; compiler issue 41 would cover single parameters, not this chain;
  C since 2026-12-04, see the splits below),
  `can2.a66` (PUBLIC labels inside its functions that the CCP code jumps
  to).
- Compiler issue 41 (`c166_regparam`/`c166_return`, openc166-llvm 0.2.36)
  made these C: `ivvt_freq`, `ivvt_hold` and `dtp_cp` call the 32-bit
  divisions of misc_div.a66 (Div_S32_Signed, Calc_CtrlModule_Voltage)
  with their operands in R4:R5 and R10:R11; `fmy.c`'s Find_Fmy_Slot takes
  its fallback slot in R8.
- Also left in assembly (2026-12-03, morning): `lsh/lsh_di.a66` and
  `sub.a66` (arms reached through page-28H jump tables that read the
  dispatcher's R9 and jump into its shared tail), `ivvt/ivvt_elec.a66`
  (dispatches into ivvt_cam's arms), and `ivvt/ivvt_pwm.a66` for now
  (ESFR writes with `EXTR`).
- Test inputs: the DTC group table at 5AF2H (page 28H, 0A1AF2H) maps the
  misfire DTCs 47h-4Ah to groups 0-3 and 24h/17h to 4/5; no other
  descriptor has group bits. A near address in 4000H-7FFFH is 0A0000H +
  (address & 3FFFH) in the image (offset 20000H in opengk01.bin).
  The hold PWM's write to PW3 (an SFR) isn't compared by the harness.
- `diagcp/diagcp_st7.a66` stays in assembly too (its state arms end in
  vap.a66's L_D3586, as diagcp_cp's), and so does `vs/vs_seq.a66`
  (Diag_TPS_Det's `JMPI` table at 4C7EH reaches Sched_TempDiag_Task and
  CylSeq_Cyl1-4, near arms ending in its tail L_C8C74, which pops the R9
  it pushed; the rest is split off, see 2026-12-03, night).
- A C definition with `c166_regparam` on R6-R9 still saves and restores
  the register for its caller (checked with 0.2.40), so an assembly
  caller that reads it afterwards keeps its value.
- diag_dur: the condition words' bits are consumed one `_putbit` each,
  as the assembly's `BCLR`s, not by a word `AND` an interrupt setting
  another bit could race.
- tps_vs: the speed divisions normalise a 32-bit divisor with `PRIOR`
  (`__builtin_clz` on a 16-bit int); a 16-bit `SHR` by 16 shifts by 0 on
  the C166 (the count is taken modulo 16), which C writes as `>> (r & 15)`.
- The compiler may keep a non-volatile RAM value in a register across a
  loop; where the assembly rereads an interrupt-fed variable in a loop
  (adc_cp_prs in Acq_DiagCP_Pressure), the C reads it volatile.
- More callers.py false finds of the same kind as the AND/MOVBZ one: a
  word `ADD R7, R6` of two loaded bytes of which only the low byte is kept
  (Clamp_IGA_Knk_Maps, seen as "reads RH6 RH7" by Store_IGA_Knk_Ad_NVM),
  and a word `XOR R4, #80h` before `MOVB` of RL4 (Env_IGA_Adj_Knk).
- test_diag_by wrote its random records (0CE00H..0CE99H) after the DTC
  list they overlap (0CE8DH), so the indices were random and could reach
  past the DTC table; the compiler session found it when a smaller image
  moved code. Inputs that overlap are applied in the order given.
- Test RAM ends at 0D7FFH; 0D800H-0DFFFH is flash (`s.describe`). A
  structure a test places through a pointer (p_lam_bank1) must sit below
  0D800H, or writes to it are lost: fsd's first test put it at 0D800H and
  the two images then took different branches on a stale counter. fsd,
  vls_down use 0CE00H.
- ivvt_cam_3: p_ivvt_cam_m and p_ivvt_cam_s must point at the intake cam
  structures (0CADAH, 0CBCAH) as the firmware keeps them; random pointers
  let Calc_Cam_Dif read code that moves between the images.
- A function that starts the bootloader (Calc_TRT_Word: BL_Arm_Exec_Magic,
  then every module's NVM restore) is checked by its calls, their
  arguments and its stores against the assembly, as Set_Out_FuelReq_3.
- A `/ 6` of a signed word compiles to a multiply by 2AABH with the sign
  correction, truncating as `DIV` does (vls_down; a mutation to unsigned
  division fails the test).
- Sat_Add_U16_FFFF and Sat_Sub_U16 (Add_r12_r13_Return_r4 and
  sub_r12_r13_rets_r4 until 2026-12-03) saturate at FFFFh and 0; they are
  not `+` and `-`. Sat_Add_U16 is another function: 7FFFh when the sum,
  compared signed, is below b. Tests of the renamed functions name the old
  label for the reference image (`Case(new_func=...)`).
- The harness: each simulator write costs about 0.4 ms whatever its size
  (compiler issue 38), so tools/difftest.py now writes each RAM block once
  with the inputs folded in and the calibration patches as one write; a
  test file runs about twice as fast with the same results.
  `tools/difftest.py -j N` runs N test files at a time (`make difftest`:
  4, CI: one per core); the suite, one file after another, had outgrown
  GitHub's 6-hour job limit (the run for th_thermostat on 2026-12-01 was
  cancelled in the differential tests and never released). Locally it
  runs under `nice -n 19` at about 4 jobs, as the machine is shared.
- 2026-12-03, afternoon: `cur` and `knk/knk_iga` in C. cur's two response
  diagnoses (front and rear O2 sensor) are one body inlined per side
  with its field offsets, bits and calibration as constants of the side;
  `_putbit` takes the folded bit numbers. Diag_LS_Up/Down_Response take
  R8/R9 as `c166_regparam`: with lv_cam_ad_di_ivvt bit 9 set the
  assembly used the caller's (cat_ls) registers as the current-on/-off
  voltages. knk_iga's knock function needed targeted test modes (speed
  and load 0 put the adaptation map index at 0; constant limit maps give
  a step of 8000h) before its mutants died; random inputs rarely reach
  the adaptation.
- Also left in assembly (2026-12-03, afternoon): `imob/imob_bw.a66`
  (Imob_SecuritySpeedCheck, Imob_BW_Update, Imob_SetFmy and
  Imob_BW_Update_2 are arms of Imob_Init's `JMPI` table at 48F8H, ending
  in its tail that drops its frame and pops R6-R9), `imob/imob_fmy.a66`
  (SMARTRA_auth_protocol_sm pushes R6 and dispatches through the table at
  4928H into arms that pop it; the rest of the module is split off below)
  and `tia.a66` (Acq_TCO_Mes leaves R8/R9 set and jumps into
  Diag_TCO_Sub, Reset_TCO_Diag and the `JMPI` table at 4C88H, whose arms
  pop its R6/R8/R9; Acq_TIA_Mes alone would port, and does since the
  split below). `maf/maf_s632.a66`
  waits: its output test drives P6, PW0, PW1, PW3 and ADDRSEL2, which the
  harness doesn't compare.
- 2026-12-03, evening: `lam/lam_close` and `bitasm` in C. lam_close's
  LamCtl_Regulation adds R7 to ti_lam with lv_cam_ad_di_ivvt bit 9 set,
  and R7 is the caller's unless a delay or step path set it (cat_ls ->
  Calc_Lam_Ctl_Limits passes it through); Calc_TI_AD_ADD_MMV's correction
  step is the caller's R6 unless an evaluation set it. Both take the
  value as `c166_regparam`, as cur.c does. bitasm's status bytes still go
  through kwp_bitasm_scratch/kwp_bitasm_byte so those words end as before;
  its callers all zero-extend the local identifier (`MOVBZ R12`), which
  the C's `unsigned char` parameter relies on, so its test doesn't give
  R12 a high byte.
- Also left in assembly: `imob/imob_smartra_5.a66`
  (SMARTRA_runtime_auth_sm pushes R6 and dispatches through the table at
  493AH into arms that pop it, as imob_fmy) and `diagcp/diagcp_intr.a66`
  (DiagCP_State_Dispatch's `JMPI` arms end in vap.a66's L_D3586, as
  diagcp_cp's; its other functions are split off below), `int.a66` (KWP_io_adaptive_values_adjustment pushes R12
  and R6 and dispatches through the table at 610CH into the reset arms,
  whose shared tail L_E463C pops them) and `ivvt/ivvt_cam.a66`
  (Calc_IVVT_CamAd_Pos's `JMPI` table at 477EH reaches IVVT_CamAd_Arm_1-3,
  which read its R8 and end in the tail that pops its R6-R9). With these,
  every asw module outside `sys/` and `comm/` is either C or recorded
  here; `tq/tq_t1.a66` (the CCP main task and the halt code) waits for
  Phase 4.
- 2026-12-03, night: mixed modules split. The functions that port move to
  a new C module listed right before the assembly one in the layout (same
  segment, so near calls and `JMPA` into them still reach), and the
  assembly keeps what can't port, with its unused labels and externs
  dropped:
  - `tia_mes.c` (Acq_TIA_Mes, near) from `tia.a66` (Acq_TCO_Mes stays);
  - `imob/imob_fmy_dtc.c` (Imob_CommErr_DTC, Reset_lv_fmy_imob_f86,
    Imob_DTC_Fmy) from `imob/imob_fmy.a66` (SMARTRA_auth_protocol_sm
    stays). L_BCF10 and L_BCF16, labels inside Imob_CommErr_DTC that
    imob_smartra.a66 jumps to (`JMPA`), the table at 0A0918H holds and
    imob_dd506bbbbbbb.c calls, pass nothing and become functions;
  - `diagcp/diagcp_cdn.c` (Log_Event_f97a, DiagCP_IntrState and
    DiagCP_CDN_Check, the last two near) from `diagcp/diagcp_intr.a66`
    (DiagCP_State_Dispatch stays and calls DiagCP_IntrState);
  - `vs/vs_speed.c` (EngSpeedLimit_Coord, Calc_VS_RR, Acq_TIA_TCO_Inputs,
    Calc_TIA_TCO_Plaus and two small ones) from `vs/vs_seq.a66`
    (Diag_TPS_Det and its arms stay). `SUBB sum_rr,ONES` is an increment.
  - `imob/imob_ctl.c` (Imob_Ctl_Data, Imob_State_Tick, Log_Event_f948)
    from `imob/imob_fail.a66`; `cp/cp_ctl.c` (CanPurge_Control_SM) from
    `di.a66`; `tq/tq_st.c` (Calc_Fcut_Fast, Calc_TQ_St) from
    `tq/tq_fcut.a66`; `cp/cp_entry.c` (the purge task entry and resets)
    from `cp/cp_deac.a66`; `cp/cp_flow.c` (Calc_MAF_Cyl_Delay,
    CanPurge_Calc_FuelFlow) from `cp/cp_purge_2.a66`;
    `diagcp/diagcp_fault.c` (DiagCP_SetFaultState) from `vap.a66`;
    `fuel/fuel_lgrd.c` (Calc_FuelFlow_Lgrd) from `fuel/fuel_flow.a66`;
    `ivvt/ivvt_dtc.c` (the valve's electrical DTC) from
    `ivvt/ivvt_elec.a66`; `imob/imob_lcg.c` (the challenge generator)
    from `imob/imob_smartra_5.a66`; `ivvt/ivvt_set.c` from
    `ivvt/ivvt_cam.a66`; `imob/imob_log.c` from `imob/imob_smartra_3.a66`.
  What stays in those assembly modules is dispatchers and arms (`JMPI`
  tables, shared tails popping the dispatcher's registers), plus
  DiagCP_Calc_DtpDyw (diagcp_st7.a66 reads the RH5 it leaves much later,
  on a path the caller check can't rule out) and SMARTRA_Cipher_Step
  (reads RH2, RH3 and RH6 its caller leaves). The stock calibration hides
  some inputs: the start torque map's n_dif_st axis has two equal
  breakpoints, and the IVVT tooth-offset DTC's debounce increment is 0,
  so their tests set those to exercise the code.
  - `session_math.c` (Abs_S16_Simple, Read_DPP_Reg with its two results
    as a long in R4:R5, mul32 with its operands as `c166_regparam`) from
    `session.a66`, which keeps call_to_RSW_from_prog_zone (Phase 4),
    Calc_Timer_Delta (its caller reads R13-R15 afterwards) and
    Add32_Carry (its result in R10/R11).
  - `diag/diag_s3da` and `cat/cat_ls` port whole now. diag_s3da's
    Diag_VS_Plaus reads R12/R13 on entry but sets them before use in each
    pass, so the caller's values never matter. cat_ls's groups hand R6-R9
    on to the response diagnoses, Calc_Lam_Ctl_Limits and
    Calc_TI_AD_ADD_MMV (all `c166_regparam` now); every callee keeps
    R6-R9, so the groups take them as parameters and pass them on. Where
    a test can't reach a hand-off inside the group, the generated code is
    checked to leave the register alone between entry and the call.
  - `imob/imob_step.c` (SMARTRA_Cipher_Step) from `imob/imob_smartra_3.a66`;
    DiagCP_Calc_DtpDyw joins `diagcp/diagcp_fault.c`: it leaves its R12
    argument in R5, which diagcp_st7.a66 reads later, so the C returns a
    long with that argument in R5 and its result in R4. Add32_Carry stays
    in session.a66: `c166_return("R10")` covers its result, but the
    second word's address doesn't carry into the segment in C (compiler
    issue 42).
  - A copy that can overwrite its own index: diag_s3da's record copy
    computes its destination before copying, as the assembly does (slot
    0AH puts the record over the slot table).
  Whole modules that the register-parameter attributes now cover: `cps`
  (CanPurgeSol_Adapt, a scheduler task, keeps the R9 it found) and
  `ivvt/ivvt_ocv` (IVVT_OCV_Meas_1's RL6 from its C caller). callers.py
  reports a high byte read on entry where C copies a whole register after
  a byte load (`MOV R2,R1` before a `CMPB RL2`) or shifts the byte out
  (`SHL R4,#8`); those are false finds.
- comm/ modules (2026-12-04): the ones that are application logic, not
  the bootloader's interface or a driver, port as the rest of Phase 3:
  `comm/comm_nrc` (service 14h: its adaptive reset reaches
  DiagCP_Acq_Dtp and Calc_Fmy_Count, so the test keeps their ring
  indexes in range), `comm/comm_obd2` and `comm/comm_lsh_2`
  (Calc_LSH_Up_OBD2_Temp reads the heater record in R9 when
  lv_cam_ad_di_ivvt bit 9 is set: a `c166_regparam("R9")`; cat_ls.c's
  call leaves p_lam_bank1 there), and its twin `comm/comm_lsh` for the
  downstream sensor (with Diag_Cat_Eff_Ena, near, its result in RL4).
  `comm/comm_readiness` (the freeze frame and the DTC fault slots;
  Get_DTC_StatusBits's high byte in R4 was whatever the path left, its C
  callers declare an unsigned char; the test patches DTC 1FH's descriptor
  in the code flash to reach group 6, which no calibrated DTC does).
  comm_seed (CAN message
  objects, ESFRs) and comm_permission (the bootloader's table at
  0A0410H) wait.
- 2026-12-05: `sys/sys_er` (the roughness adaptation's preconditions
  and state check, `_Bool`s in USR0 for osc.c, and the misfire coding)
  is application logic despite its directory. `session.a66` stays: it is
  the program zone's entry (ADDRSEL2, the RSW window's signature, a far
  call into it), Phase 4.
  `comm/comm_s63a` (the NVM block's request byte and retry count at
  63AH, as toil_s62e; the save's test also watches xor_routine, since the
  sum it writes is on the stack and recorded only as "stack").
  `comm/comm_ccp_4` (the CCP session's start and end and the counter
  step against the code flash's constants at 0A2433H/0A2434H, read
  through DPP1; the CCP parser only looks at its message when ccp_d750 is
  0 or 20H, so the test sets it).
  `sys/sys_index` (the flash services' command index, a far address
  through the DPP holding its page, read as an array at 0FE00H as in
  session_math.c, and a word pair at segment and offset: `_mkhp` gives
  `[R12]`/`[R12+#2]` under one EXTS, no carry, as the assembly).
  `comm/comm_daq` (the CCP DAQ scheduler and its tasks, the ODT fill and
  the block copy; CCP_DAQ_BuildDTO reads bytes through each ODT's seven
  addresses, so the test keeps them in RAM below 0D800H and the ODT
  indices within the lists: random ones reach the stacks and the code
  flash, which differ between the images).
  `sys/sys_inhibit` (the catalyst and lambda diagnoses' inhibits and the
  rate-based monitors' NVM restore). Calc_Cat_Diag_Inhibit_2 is TASKING
  bit code: BMOV sets N to the bit moved, BCMP sets PSW.V to the OR of
  its two bits, and the results pass through lv_cat_diag_inh_1 bits
  12/13 and USR0; the C writes those scratch bits in the same order, so
  they end as the assembly left them.
  `comm/comm_obd` (the continuous monitors' readiness, the OBD
  statistics with their NVM block at 1C2H, the distance since clear;
  callers.py's "R9L on entry" is OBD_Build_DTC_List's push, and
  NVM_Save_s1c2's "RH4" comes from Parse_Serial_Nibbles, C in
  diag_nvm.c, which doesn't read it).
  The KWP application services as one file, `comm/comm_function`
  (replacing comm_function, imob_comms, imob_sdr and comm_kwp): both
  dispatchers are far entries of the SID tables and become switches;
  the arms, still listed by offset in the tables at 0A2126H/0A2138H,
  are near functions taking the request pointer the dispatcher kept in
  R9, and L_E5A72, the shared tail, a static function the switch calls.
  The four key-learning services (1BH-1EH) are one function with their
  differences (key 1's state check and SMARTRA reset, key 4's missing
  flag sets).
  `comm/comm_build` (the CCP DTO builder, the CAN objects' reset, the
  negative response and the CAN layer's callbacks, which the tables at
  0A22B0H-0A2408H list as far entries). Three callbacks call the
  bootloader's transport layer at fixed addresses (no module makes them
  PUBLIC): a function pointer from the constant, which goes through
  ___c166_icall (compiler issue 44; a direct `JMPS` since 0.2.45); they
  aren't run by the test, the
  bootloader loops on random RAM in both images.
  `comm/comm_ccp` (the CCP's start, response dispatch and the
  programming/DAQ service). CCP_Svc_Conn_Security (comm_ccp_2.a66)
  returns RL6, which it sets on some paths only, else its caller's: the
  service passes it the 0 the assembly had there, as a
  `c166_regparam("R6")`; the callers that drop the result use a second
  declaration without it.
  `comm/comm_ccp_3` (the CCP's command state machines). The DAQ
  callbacks were called through Push_To_System_Stack (PUSH R5, PUSH R4,
  RETS: a far call to R5:R4); C calls the table's far pointer. The 26
  bytes at 0A6498H after CCP_Set_EngineFlags have no label and nothing
  reaches them; they are left out. The test calls only DAQ lists 0 and
  4-6: lists 1 and 2 call the bootloader's transport layer and list 3's
  pointer is 0.
  `sys/sys_isa` (the idle speed actuator's opening and its PWM duty):
  it writes PW0/PW1, which the harness doesn't compare in RAM; the test
  names them in `returns` (difftest reads SFRs after the call), as
  test_tpspwm does for PW2, so the ESFR periods PP0/PP1 matter too.
  The KWP flash-reprogramming services as one file, `comm/comm_cmd01`
  (replacing comm_cmd01 and comm_flash, comm_flash_2 ... comm_flash_8):
  the dispatcher (a far entry of the SID tables) becomes a switch, the
  35 commands, still listed by offset in the table at 0A0FA8H, near
  functions with their own locals where the assembly used the
  dispatcher's 8-byte frame, and L_CC708 a static tail. The download
  address is kwp_dl_addr/kwp_dl_count as one linear address, written
  through `_huge` (EXTS). The test keeps every address where the two
  images agree (RAM, the bootloader, the calibration): the
  application's code and tables differ, and outside the memory map the
  simulator returns the open bus. Downloads are compared in RAM only at
  0CED4H-0CED7H, the one RAM region of the write table at 4CF2H;
  Interp_Scale_Buffer's flash writes are recorded as calls.
  OBD mode 01 as one file, `comm/comm_m01` (replacing comm_m01,
  bank/bank_o2, conf/conf_m01 and the PIDs 30H-4EH of comm_m01_2, whose
  KWP record and mode 09 services stay in assembly): the dispatcher
  becomes a switch, the PIDs near functions (the table at 0A1AFEH lists
  their offsets) taking the answer's pointer and returning its length,
  as R9 and RL7 were. Their asm names must be upper case (a `#name`
  stringified in a macro keeps the C case, which the assembler's EXTERNs
  in data_0xa0500.a66 don't match). PID 01 counts the catalyst and O2
  groups only when their descriptors (0A181CH/0A1832H) have bit 4
  clear, which the calibration's don't; the test clears it in some runs.
  OBD mode 09 and the scalings, `comm/comm_scale` (with the mode 09
  dispatcher and types from comm_m01_2, which keeps only the KWP record
  services): as mode 01, the types near functions returning the length
  (RL6 there). OBD_Scale_FuelSys compares only RL13, as the assembly
  (its assembly callers zero-extend; a C `unsigned char` parameter would
  trust the caller to). The calibration's VIN bytes are at 207H, 210H-217H
  and 208H-20FH, copied in those runs (a table of pointers would be data
  of the module's own, which C modules can't have yet). The VIN from
  page 0 (lv_maf_trim bit 0, 3E1DH) reads erased flash in the simulator,
  and OBD_Mode09_CountItems always returns 0: two mutants there survive.
  The record services of modes 02-04, `comm/comm_records` (a new file;
  comm_m01_2.a66 keeps only KWP_App_Read_DataBlock_By_RecordId).
  KWP_ReadRecord_Fmt2's DTC comes from Get_DTC_Record_2, which returns
  its caller's R13 when kwp_c360 is neither 0 nor 1: Fmt2 takes R13 as
  its second parameter and passes it on. The test keeps the DTC ids of
  both fault memories within the table; so does test_sched now
  (fmy_f_anz bounded), whose OBD_Readiness_DTC read the code tables
  past it with a random count.
  `comm/comm_m01_2` (OBD mode 06, the test results: one 9-byte entry a
  test, zeros while its monitor is available and not done) finishes
  the module; its Div_S32_Signed calls use misc_div.a66's convention
  (R4:R5 by R10:R11) through `c166_regparam`.
  `comm/comm_status` (KWP service 17H), skipped before for its
  registers: KWP_CountDTCByStatus uses the index its caller left in RL6
  and the record in R9 when kwp_c360 is neither 0 nor 1, and
  Get_DTC_Record_1 then returns the R13 it got (the mask). They are
  `c166_regparam` parameters now, and KWP_SID17_ReadStatusOfDTC, a SID
  table entry, takes its own incoming R6 the same way and passes it on.
  The "mask" is a DTC code the counting routines look up in the table:
  the test draws it from the calibration's codes.
  `comm/comm_sid18` (KWP service 18H) the same way:
  KWP_GetDTCRecordByStatus takes the count in RL6 and the DTC in RL7 when
  kwp_c360 is neither 0 nor 1 (`c166_regparam`); the service passes its
  filter and index there as the assembly did.
  `comm/comm_process` (KWP services BAH and 12H, the OBD mode handlers,
  the mode 02 frame), pinned at 0A2DDAH by the original layout but
  reached only through the far SID and mode tables: it moved to region E.
  SID BAH passes its incoming R6 on as the count, as above. The mode
  01/02 handler passes its own R13 to every KWP_ReadRecord_Fmt2 call; the
  assembly passed what the previous call left (it only matters when
  kwp_c360 is neither 0 nor 1). Moving it changed the flash beyond the
  DTC table in page 28H, so the tests keep DTC ids within 65H everywhere
  (test_comm_sid18's index lists too).
  `comm/comm_ret` (the main relay's bus-off diagnosis, the lambda limit's,
  the flash services' helpers): P6.6 and ADDRSEL2 through their zone
  symbols (`BSET`/`BCLR 0FFCCH.6`, one `MOV` to 0FE1AH), the test reading
  both back. The two coolant minimum tables are equal as calibrated: the
  test draws them apart.
- Fixed 2026-12-05: two words in data_0xa0500.a66, at 0A0CE2H and
  0A28FCH, were made `SOF L_C0028, SEG L_C0028` by the symbolic-pointer
  pass (e5b8bb3), since 0C0028H happened to be a code address; they are
  data, page 28H and a count (0CH). Once iga_av.c moved L_C0028 (v0.1.30)
  they built 2AH, so the bootloader's range check for KWP 2CH by memory
  read its region table at 0AA882H (code) instead of 0A2882H. Literal
  bytes again; the images match the original there. Found by the
  comm_local port's mutants (the range check never passed). The word at
  0A0CE2H is the page of a record of the flash services' table that
  points to the identification text at 0A0068H: with 2AH they answered
  with code from 0A8068H (test_comm_cmd01 caught it once fixed; it and
  test_comm_local patch the original bytes into both images).
- `comm/comm_local` (KWP 21H, 2CH, 3BH) in C: 2CH by memory reaches the
  bootloader's range check through Push_To_System_Stack (its far address
  at 20AH in R4:R5, a `c166_regparam`), with the parameter block at
  0E7C8H and a 5-byte frame on the stack by page 3 and offset. The frame
  is a word array: the bootloader reads its far pointer with `MOV`, and a
  `char` array at an odd stack address made it trap (a reset in the
  simulator). 3BH reads KWP_SID3B_WriteBlock90's USR0 as a `_Bool`.
  The other far pointers the symbolic-pointer pass aimed at `L_` labels
  were checked: each is reached by code or is an entry of the
  bootloader's table at 0A0466H-0A0492H.
- `maf/maf_s632` split (2026-12-05): the MAF trim, its NVM record and the
  output test (Calc_MAF_Trim_State: P6.6, PW0, PW1, PW3, the ignition
  stages through Ctl/Set_Ign_Output_CC6) are C in `maf/maf_trim.c`, which
  the harness now compares (SFRs by name, the stage calls watched);
  BL_Exit_ProgSession, an entry of the bootloader's table at 0A0440H,
  stays in maf_s632.a66 (Phase 4). The end-of-line trim reads page 0
  (3F28H-3F2DH): difftest takes `("linear", a)` input keys for linear
  addresses below 10000H.
- `sys/sys_mtv` (the manifold tuning valve) in C: its port bits (P3.1,
  P6.5 read, P8.2/P8.4 driven with their images in imob_fda0) through
  zone symbols and 0FFD4H, P8 compared by the test. The `BCMP`/`BMOVN
  PSW.6, PSW.0` pair is an equality of two bits; the USR0 it left isn't
  read (Calc_Fac_MTV is a task of the table at 0A22A4H).
- `sys/sys_combustion` split (2026-12-05): Diag_IV_Combustion and
  ProgSession_StateMachine_VbGated are C in `sys/sys_vbsession.c` (listed
  right before the assembly in region A); the session's `JMPI` table at
  0A234CH still names its arms, `_near` functions behind a switch.
  Reset_CC28IC_e22 and Output_CC12_P2_12_Disable stay: FuelPump_Out_Init
  reads R13-R15 after them. Its test watches the 28 callees with
  `("NAME",)` (no registers recorded: none takes arguments) and leaves out
  0FBF2H, where a callee stores the code address L_A7370.
- `sys/sys_programmed` split (2026-12-05): the VIN block's checks and
  the KWP 3BH block write are C in `sys/sys_vin.c` (their `_Bool` results
  in USR0, as before); BL_Set_ExecMagic_Full_2 stays (it disables the
  interrupts and enters the bootloader through its vector at 286H).
- `sys/sys_stack` split (2026-12-05): the lambda and canister purge
  variant coding (Calc_Conf_Lam, Calc_Conf_CP) is C in `sys/sys_conf.c`;
  Diag_IGA_Dif_Max_ER (the reset after a reprogramming: watchdog loops on
  T1, `SRST`) and Push_To_System_Stack stay. callers.py lists RH4 after
  Calc_Conf_CP in cop.c; the code there reads nothing (the next call).
- `sys/sys_output` split (2026-12-05): the functions without ESFR writes
  (Reset_CC13IC_27e, Init_CC5_Output, Diag_Output_Stage, Nop_a535e,
  Compare_Buffers_Eq) are C in `sys/sys_outc.c`, the rest wait for
  compiler issue 45. Compare_Buffers_Eq returns its `_Bool` in USR0
  (tq_t1 reads it); Diag_Output_Stage no longer leaves sched_flags2 bit 8
  in USR0 on its first path (its caller, Diag_IV_Combustion, ignores it).
  `_bfld` emitted a BFLDH with an empty mask after each BFLDL (a no-op;
  compiler issue 46, fixed in 0.2.46).
  The unlabeled byte variants after Compare_Buffers_Eq (unreachable) are
  gone.
- `comm/comm_magic` split (2026-12-05): xor_routine, the CRC-16 behind
  the NVM blocks' checksums (42 call sites, which read only R4), is C in
  `comm/comm_crc.c`; the bootloader exec magic and block scans stay.
- `ivvt/ivvt_pwm` split (2026-12-05): IVVT_MesStep_c and
  Calc_IVVT_HPWM_Base are C in `ivvt/ivvt_hpwm.c`; the rest writes ESFRs
  (compiler issue 45). The full suite at a2328fd: 1210 ok.
- CCP_DAQ_Security, CCP_Prog_State (from comm_ccp_2) and
  CCP_GetSeed_0x12 (from comm_seed) are C in `comm/comm_ccp_6.c`
  (2026-12-05); the rest of both masks the CAN interrupt through XP1IC
  (issue 45). GetSeed's response object is a CAN message object: its
  0FAFFH marker, overwritten by 0E7FFH after the copy, isn't visible in
  RAM, so the pointer is `volatile` to keep the store (checked in the
  generated code).
- `exec` split (2026-12-05): CCP_Validate_Program (the CCP RAM page's
  flash-back from 088000H, `_huge` reads) is C in `asw/exec_ccp.c`; the
  bootloader exec magic and parameters stay (Phase 4). Its test patches
  the image at 088000H (the bootloader's flash in the image).
- `comm/comm_can1` split (2026-12-05): Calc_TI_AS and CAN1_Init are C in
  `comm/comm_can1_init.c`; CAN1_Periodic_Task (about 1050 lines, the
  TCU/TCS/ABS frames and the engine's, C1MCR/C1AR/C1MCFG accesses) is C
  too, in `comm/comm_can1.c` (the same day). Its points: `BCMP` then
  `BMOV x, PSW.2` is the OR of the two bits (V); the ambient pressure's
  `DIV` is signed; kwp_bitasm_scratch composes the frames' bit fields
  and ends with the value of the last frame built, as before; the
  ≥ 32H TCS-timeout branch clears abs_def bit 10 as the "implausible"
  one does. difftest's `Case.memory=[(lo, hi)]` compares other memory by
  linear address (the simulator keeps CAN1 at 0EF00H as memory); CAN1_Init's
  test compares 0EF00H-0EFFFH. The controller's registers are written
  through `volatile` (C1CSR's INIT write, 0741H, is overwritten in the
  low byte before the return, so only the order of the code keeps it).
  The other C ports reach the SFRs in zone_syms.inc (ports, PWM, PEC
  pointers, ADDRSEL2) through `ZS_SFR16(name)` / `ZS_SFR8(name)`
  (2026-12-07), the `volatile` view gen_c_headers.py writes next to
  `ZS_U16`; it refuses to compile for a symbol below 0F000H. Users:
  comm_ret, maf_trim, sys_mtv, sys_isa, sys_capture, tpspwm, ivvt_freq
  (sys_mtv's P8, not in zone_syms.inc, was already a `volatile` pointer).
  So each write staying one BSET/BCLR/MOV (sys_mtv's BCLR/BSET
  0FFD4H.2/.4, comm_ret's and maf_trim's P6.6) is now a guarantee rather
  than the compiler's choice. The only change in the generated code:
  `PW0 = (PP0 + 1) * 0 >> 16` in sys_isa and maf_trim now reads PP0
  (`MOV R4, 0F038H`), as the assembly did; the rest is the same code.
- `sys/sys_sub32` split (2026-12-05): Is_BL_Prog_Session and Sub32_8 are
  C in `sys/sys_session_chk.c`; Interp_Scale_Buffer (ADDRSEL2, the flash
  write) stays.
- Extended SFRs (2026-12-06, openc166-llvm 0.2.44, issue 45 fixed): the
  modules that mask the CAN interrupt through XP1IC or hold CC16 off
  through CC16IC (ESFRs, `EXTR`) are C. `comm/comm_seed.c` (CCP UNLOCK)
  first. The assembly's `EXTR #1 / BSET CC11IC.6` is XP1IC.6 again: the
  disassembler named the short address C7H by its SFR (CC11IC, 0FF8EH),
  EXTR makes it the ESFR at 0F18EH. Tests set XP1IC with IR clear: the
  functions set IE, and the simulator takes a pending request (into the
  bootloader's handler, which never returns to the test).
  `comm/comm_objects.c` (CCP CONNECT's interrupt set-up, XP1IC 9 then
  IE, and the CAN controller at 0EE00H's DAQ objects) the same day; its
  test compares 0EE00H-0EEFFH.
  `comm/comm_ccp_2.c` (CCP_Svc_Conn_Security and the DAQ services) next:
  the lookup's `PRIOR` is `x ? __builtin_clz(x) : 0`; its index 15 (bit
  0) reads one past the 15 DAQ lists, as the assembly did. The service
  returns RL6 as the assembly did: the handler's result where it set RL6,
  else the caller's R6 (a `c166_regparam`). CCP_Svc_Prog_DAQ reads it
  (comm_ccp.c passes R6 0); callers.py missed that read, and the full
  suite's test_comm_ccp caught the first version, which was `void`.
  `sys/sys_output.c` (the CAPCOM outputs' set-up and resets: ODP2/ODP7,
  CC29IC, CC30IC, XP2IC) the same day; Set_Output_CC29's `ATOMIC #4`
  sequence (P7.5 low, CC29 at T8, its mode and the EXTR'd CC29IC) is
  inline assembly, so the four protected instructions stay exactly
  those. `_bfld` added a no-op half (compiler issue 46, fixed in 0.2.46).
  `sys/sys_adjust.c` (the PWM module's and CAPCOM outputs' start-up and
  shut-down, FuelPump_Out_Init, CC26INT_Imob_Reset, Reset_Dfba4_e0a)
  next. Under EXTR the assembly's `MOV SFR_FE38, PP0_F038` (and its
  PP1-PP3 twins) is PP0 = PP0: the short address 1CH is PP0's in the ESFR
  space. The duties are (period + 1) x 0 / 10000H as before, so 0.
  callers.py lists RH1 as read after IVVT_Hold_Adjust: the reader is
  CCP_Rebuild_CanDaqObjects' `MOVB RL1 / SHL R1, #2`, whose high byte
  never reaches the stored byte. FuelPump_Out_Init's test lets T1 run:
  the secondary air's diagnosis sets capcom_12 bit 14 and the second wait
  ends on T1.
  `sys/sys_combustion.c` (Reset_CC28IC_e22, Output_CC12_P2_12_Disable)
  last: kept in assembly before because FuelPump_Out_Init's caller
  passes R13-R15 on into the bootloader; neither they nor the C that
  FuelPump_Out_Init now is touch R13-R15 (their test checks it).
  `diag/diag_output.c` (the EGR and secondary air output stages'
  diagnosis and resets): its section was fixed at 0A3750H in the page-28H
  block, but only far calls by name reach it, so it moves to region A
  (as comm_process did); 0A3750H-0A38EDH is erased flash now. The USR0
  the assembly left on the restart path is read by no caller.
  `ivvt/ivvt_pwm.c` (Ctl_IVVT_OCV_PWM, the OCV's PWM controller, about
  1000 lines, and Set_IVVT_PWM_State) last: CC16IC held at 0 around the
  intake's PWM variables. Its test reaches the model's step by drawing the
  structure's T1 times around what Read_T1_Extended reads (ign_cc_mode
  and T1 below 8000H). lv_hld_req (0CB40H) is the intake structure's
  +66H flag, so the hold request always takes the path that rewrites
  +28H/+2AH: ivvt_pwm_frq_z (0CB04H) and t_stop_ivvt there are
  overwritten in the same call.
- The page-28H block's output modules (2026-12-07), fixed there by the
  original layout but reached only by far calls by name, move to region A
  as diag_output did. `sys/sys_capture.c` first (the crank and cam timing
  capture's start and stop): its `ATOMIC #01H / BFLDL 0F194H` (and
  0F196H) had no EXTR, so they cleared CC14IC and CC15IC, the crank
  handlers' (the A111 warnings for them are gone); Arm's trap 60H runs
  Get_Status_Marker_a8350, whose only trace is the code address it
  leaves at 0FBF2H, which the tests mask.
  `sys/sys_outputs.c` (the injection outputs' start and stop) next.
  `sys/sys_adcic.c` (the ADC's set-up and the immobilizer error flag's,
  port and CC10 resets): under EXTR the assembly's register-form operands
  are the ESFRs at the same short address, so `EXTR #1 / MOV maf_raw,
  ADDAT` reads ADDAT2 and `EXTR #1 / BSET DP3.0CH` sets ODP3.12. The ADC
  conversion loop waits on ADCON's busy bit with a T1 timeout; the test
  lets T1 run. The simulator doesn't keep a write to ADDAT (the final
  `ADDAT = 0` isn't seen).
  `sys/sys_ign.c` (the ignition outputs' start and stop, a coil fired at
  T1 + R13): the coil functions compared RL12 only, so they take the word
  and use its low byte. The "T1 already past the compare" check is only
  reached with R13 0 while T1 stands still in the tests.
  `sys/sys_smartra.c` (the immobilizer's serial link: flush, transmit
  start through the bootloader's routine at 23EH, the timeout monitor):
  the monitor's `JMPI` table at 0A2158H still lists its arms, `_near`
  functions in the same segment, called from a switch.
  `sys/sys_spin_2.c` (the ports' power-on set-up, the coding nibble, the
  input debounce misnamed SpinHalt_a3d48, the SSC shut-down): the ATOMIC
  groups and the writes to the external output latch at 0A000H (CS3,
  `EXTP #2,#1`) are inline assembly, as is ODP4's clear (0F1CAH, which
  reg167.h doesn't name). Not covered by the test: the latch's contents
  (the simulator doesn't read back what was written) and ODP4; the
  generated code was checked by hand there. With it, every module of the
  page-28H block that only far calls reach is C; what stays there is the
  header, the trampolines and the tables.
- Dispatchers as switches (2026-12-04): a `JMPI` dispatcher whose arms
  all sit in modules that can move to C ports with them. The dispatcher
  becomes a `switch` calling each arm as a `_near` function, and each arm
  restores what it saves itself, so the shared tail popping the
  dispatcher's registers goes away. The tables in data_0xa0500.a66 still
  hold the arms' offsets (`SOF`) but nothing jumps through them, so the
  arms stay in the dispatcher's segment. Ported this way: `int` (the KWP
  adaptation resets), `vs/vs_seq` (Diag_TPS_Det and the cylinder
  sequence), `imob/imob_bw` (Imob_Init's state dispatch),
  `imob/imob_smartra_5` (the SMARTRA run-time authentication),
  `fuel/fuel_flow` (with `tq/tq_fcut.a66`'s Calc_FuelFlow_Add_CP),
  `cp/cp_deac` (CanPurge_Lookup_State, whose other arms were already C)
  and `di` (CanPurge_Calc_RelFlow with `rel.a66`'s and
  `cp/cp_purge_2.a66`'s arms), and `ivvt/ivvt_meas` (with
  `ivvt/ivvt_elec.a66`'s IVVT_CamMeas_Dispatch: the arms took the
  dispatcher's R7-R9 and RL6, now parameters and a return value), and
  `diagcp/diagcp_intr` (the EVAP leak diagnosis: DiagCP_State_Dispatch
  with the arms of `diagcp/diagcp_cp.a66`, `dtp/dtp_st6.a66`,
  `diagcp/diagcp_st7.a66` and `vap.a66`, which all ended in vap.a66's
  L_D3586; that is an empty near function now, as the table's entry for
  states 11-13). The arms can't be called alone in the assembly, so its
  test goes through the dispatcher), and `lsh/lsh_dur` (the upstream
  heater: two dispatches in a loop over one record, R9) and `lsh/lsh_di`
  (the downstream heater, every other call; its USR0 test of the
  factor's saturation bit is a plain bit read and clear), and `tia`
  (Acq_TCO_Mes with `sub.a66`'s coolant-substitute arms, which took the
  model's step in R9: now a parameter), and `imob/imob_fmy` (the SMARTRA
  teach/learn protocol with `imob/imob_smartra_2.a66`'s and
  `imob/imob_smartra_3.a66`'s arms and their tail L_BD656, now an empty
  near function as step 9's table entry), and `imob/imob_fail` (with
  `imob/imob_smartra.a66`: two `JMPI` dispatches into labels of the
  other module and a third into the command arms, no registers pushed;
  the arms and tails already C are called as far functions), and
  `ivvt/ivvt_cam` (Calc_IVVT_CamAd_Pos: the arms read the cam records in
  R8/R9 and the R12 record it pushed; now parameters. The first cam's
  record at 0CADAH holds the inhibit byte at +0 and the adaptation
  counter at +1FH, so its test writes those into the record). The
  calls cost some instructions where
  the assembly jumped (CanPurge_Lookup_State +27% in its test), nothing
  elsewhere. The earlier notes that leave vs_seq, imob_bw and the purge
  dispatchers in assembly describe the state before this.
- Jump tables (2026-12-08): with openc166-llvm 0.2.49 `switch` compiles
  to a `JMPI` through a table after the function (64 tables in 41 modules,
  none in the bootloader); asw went from 232284 to 231618 bytes (-666).
  `tools/reloc_scan.py` checks a named table (`[Ri+#SOF LJTIn]`) by label
  in its own module: every entry has to be symbolic.

### Interrupt handlers

The bootloader's vectors jump to fixed slots in page 28H (bsw/boot_low.a66),
whose trampolines (misc/misc_spin.a66) `JMPS` to the handlers by name, so a
C handler only needs the name: `void _interrupt(-1) f(void)` (no vector of
its own; `_interrupt(n)` would emit one at n x 4). How the assembly's
handlers work (2026-12-06):

- none calls anything or uses R0 as a stack;
- the banked ones switch with `SCXT CP, #bank` to banks that overlap (0FC56H,
  0FC58H, 0FC5AH ... each uses its first few registers), use R0 as scratch,
  and some leave values there that are state (CC12INT_handler's R0 at
  0FC56H keeps CC12's last value; 13 handlers' banks start at 0FD06H, in
  the bit-addressable variables);
- a few use no register at all (bit and bit-field operations).

So a C handler can't save registers on the interrupted R0, which may be a
lower-priority handler's scratch value, nor use it as a stack. tools/cc.py
therefore accepts an interrupt function only if it names no general
register, or switches to a bank of its own (`_using`) and has no
`MOV DPP3:<bank>, R0` before the switch: since openc166-llvm 0.2.47 the
compiler copies the interrupted R0 exactly when the handler needs a stack,
so that line is a direct readout of "uses a stack". difftest calls a handler with an
interrupt's frame (`Case(interrupt=True)`: IP, CSP, PSW on the system
stack, RETI) and its tests check that every register and MDL/MDH/MDC are
preserved.

Ported: `sys/sys_s0_rst.c` (the serial port's three acknowledge-and-pass-on
handlers, split from sys_s0.a66), `comm/comm_pwm3_rst.c` (the two overflow
counters, ign_cc_mode being Read_T1_Extended's high word, and CC28's
acknowledge, split from comm_pwm3.a66) and `sys/sys_call_rst.c` (the SSC
transmit handler, split from sys_call.a66). Where a handler's body has
inline assembly (`_bfld`), the compiler saved and restored MDC/MDH/MDL
around it on the system stack (compiler issue 48, fixed in 0.2.47).

Decided 2026-12-07: the banked handlers stay in assembly (see "Stays in
assembly" below). What was measured:

- RAM for banks of their own: every internal-RAM word the code, the
  bootloader or the symbol tables name, every bank's 32 bytes and the
  stacks (1117 of 1536 words), plus every word the firmware read or wrote
  in the simulator after boot, idle with the ignition on and with crank
  edges on CC14 (528 words, 69 of them reached only through pointers; the
  crank decoding never synced, so engine-running code wasn't exercised).
  Of the gaps left, 0F396H-0F484H holds the bootloader's RAM-resident code
  (the NMI handler at 0F42EH, the flash driver while reprogramming),
  0FB0CH-0FB47H and 0FB52H-0FB8DH are ring buffers written through an
  index (`[R0+#0FB08H]`, `[R0+#0FB50H]`), 0FCC2H-0FCF0H runs into the PEC
  pointers. Only 0F8E4H-0F909H and 0FDC2H-0FDFDH have no known user: two
  banks at most. The handlers run at all 15 interrupt levels, so even one
  bank per level needs 15.
- A register limit for `_using` (the C using only the registers its
  assembly did, in the same bank) would keep the footprint, but some banks
  are state between interrupts (CC12INT_handler's R0 at 0FC56H is CC12's
  last value) or alias variables (the 13 handlers on 0FD06H work on the
  bit-addressable flags through their registers), which C can't express
  without hand-written aliasing.
- These are the timing-critical paths (injection, ignition, crank), where
  the C's larger code is added interrupt latency that difftest doesn't
  measure, and where the tests are weakest (no simulated engine).

### Phase 4: the bootloader

First make its entry points symbolic across link units (export the bsw symbol
table to the asw link, remove the hardcoded `JMPS 8,...`), then rewrite it.

**4a, symbolic entry points (2026-12-08, image byte-identical).** The
bootloader is `$SEGMENTED` at 088000H and links first, together with
`custom/kwp_program_rx.a66` and `custom/kwp_compression.a66` (boot2), as one
unit (`layout.BOOT_UNIT`, `layout.link_boot`). Its `PUBLIC` labels are written
to `build/gen/inc/boot_syms.inc` (and `boot_syms.h` for C), which `boot_low`
and the application modules that call into it include. What changed:

- 67 functions that had only a `; ======== NAME (@addr)` header got a label.
  The four NMI stubs at 0F42EH-0F43AH are `NMITRAP_handler`(`_F432` ...), the
  body at 0F43EH `NMITRAP_handler_body`. `L_CC80` (after the `JMPR cc_ULE`) is
  where kwp_program_rx returns on a timeout.
- page 0's 73 far pointers into the bootloader (the KWP service, session and
  K-line tables) are `DW SOF name, SEG name`; so are the ones in the
  application's tables at 0A0428H, 0A2334H, 0A2816H and 0A284EH, and the
  vectors' `JMPS`. `zone_syms.inc` no longer has bootloader addresses.
- `callers.py` reads page 0 from the built image.

Checked by a shift test: with a NOP inserted before cstart, every one of the
121 words outside the bootloader that changed moved by exactly 2 and nothing else
changed but the two checksums; every remaining `(offset, 0008H)` word left
unmoved that matches a bootloader label decodes as an instruction. Still
numeric, as data rather than entry points: the exec/CCP flash-back addresses
088000H-088004H (`exec.a66`, `comm_ccp_5.a66`), the Boot checksum range in
boot_info, and the bootloader's own references into page 0 and the pinned
tables at 0A0410H on. The shift test only looked for far pointers: it
missed page 0's five near jump tables (below).

**4b, preparation (2026-12-08, image byte-identical).** `reloc_scan.py --boot`
(run by `make reloc`) scans the boot unit and boot_low for numeric references
into the bootloader's body, as the default scan does for the application, plus
`nearimm`: an immediate below 0C000H that is the offset of one of its lines.
What it found, now symbolic:

- page 0's jump tables at 031CH, 034AH, 0358H, 03F8H and 0420H (the K-line
  service, CommObj and KWP protocol state machines' `JMPI` dispatch, read with
  DPP0 = 0): 53 near offsets, `DW SOF L_xxxx` now, 45 arms labelled and PUBLIC;
- cstart's RAM tests: the return addresses they pass in R4;
- the flash driver image that `BL_Flash_RamDriver_CopyExecWipe` and
  `Elevated_Write_Routine` copy into RAM at 0C000H: its program part
  (`BL_FlashDriver_RamImage_Program`, 089130H), erase part (`_Erase`, 089290H),
  the `RETS` copied behind it to 0C160H (`_Rets`) and its end (`_End`). It
  runs from RAM, so it only uses relative jumps and moves as a block; the RAM
  side (0C000H, 0C160H and the 160H size check) stays numeric.

44 findings are acknowledged (`;@reloc-ok` with the reason): RAM addresses at
0C000H and up, masks, magic values, the application signature, a 300000-baud
constant, the flash limit 0FB770H.

**KWP sessions in the simulator.** `tools/kwp_session.py` (`make kwp`,
`KWP_REF=<image>`) runs a scripted tester against two images and compares
every response: fast init and StartCommunication, the programming session,
security access at level 1 (GKFlasher's key) and 0FDH (the key in flash at
3F60H), identification, memory reads (plain and the custom LZSS ones),
routine status, and the refusals (download before erase, unknown services,
short requests). Two scenarios: the bootloader's own download loop (the
application signature at 09FFF0H erased) and the application, which answers
through the bootloader's KWP layer. Reads of code compare only the
response's id and length. With the bootloader shifted by a NOP, the current
tree gives the same session; the 4a tree (jump tables in page 0 still
numeric) stops answering after the session request.

A third scenario, `flash`, programs the image into an ECU without an
application (program area 00H), as GKFlasher does: erase (31 00), the
program in 254-byte TransferData blocks from 0A0010H (1537 of them),
erase and download the calibration, verify (31 02), power-on reset. It
needs openc166 0.7.76 (flash behind CS1, compiler-issues.md 49) and takes
about 2 minutes. Like GKFlasher it sends 83 00 / 83 03 after the session,
which raises P3max to about 63 s: the verify's background checks take
about 15 s, and at the default 5 s the session ended before 31 02 answered
(found by the compiler session, 2026-12-08). Now the whole session works:
erase, download, verify (71 02, signature and header written), and after
a power-on reset the application runs (sampled over 1 s: it calls the
bootloader's CRC step, so one PC sample can land there).

Found on the way: the bootloader (as dumped from the retail ca663057 and
reassembled here) has 45 erased bytes at 08D7D0H-08D7FCH inside the
K-line session tick, which runs through them as BSET R15.15 and a
`MUL R5,R0` (the tail of a JNB); dev_fw_export.bin has coherent code
there. Whether real ECUs carry FFh there is open; the port of that
function has to decide.

**C in the bootloader.** `firmware/bsw/*.c` compiles separately from the
application's C (`cc.BOOT_TOPS`) and may not call the application's runtime
helpers (`___c166_icall`): the application is erased while the bootloader
programs. `layout.link_boot` places it by `firmware/boot_layout.txt`: first behind
the assembly, below the boot2 extension (from `asm_end`, where the
assembly ends as linked), then behind kwp_compression up to the
coherence trailer (08FBA0H-08FFF0H); the Boot checksum runs to the boot
unit's last byte. The code
after a ported function moves down, so `make reloc` (both scans) and
`make kwp` against the previous build come with every port.

Ported (each with its difftest and mutation check):

- 2026-12-08: `bsw/boot_crc.c`, calculate_crc16_checksum (the CRC-16 step of
  the background flash checks and of the MTOS image check; 50 bytes of
  assembly, 34 of C, 35% fewer instructions per byte). Its test also runs
  BL_Crc_Verify_Step with the three checks' block tables pointed at
  calibration. The background checks reach the same verdicts at run time.

- 2026-12-08: `bsw/boot_secacc.c`, the SecurityAccess state: the auto-grant
  fuses (3FBEH, 3E00H) into secacc_unlocked_bits, the penalty delay and its
  tick (the application calls both through page 0), the lockout byte's
  bits. SetPenaltyDelay compares only RL12, as the assembly did (the
  compiler would compare all of R12 for a `char` parameter). 15 of 17
  mutants killed, the other two equivalent.

- 2026-12-08: `bsw/boot_appcheck.c`, what decides whether the application
  starts: the program zone's header (0A0000H) and the signature (09FFF0H),
  the triple-stored blocks (page 0's at 3FE8H and the two the application
  points at) copied to RAM at 0C000H, and their masked mirror compare. Near
  (RET), so in segment 8; difftest calls near functions there now. cstart
  keeps its self-test result in R15 across the header check, and the erase
  routine its R15 across both: the C (one helper, inlined) uses R4, R5,
  R10 and R11 only, and the test checks R15. All mutants that change
  anything killed.

- 2026-12-08: `bsw/boot_kline_io.c`, the K-line UART: ASC0's set-up (S0CON
  bit 13, S0BRS, first; the four control registers' requests, then their
  enables, S0TBIC through EXTR), a byte out and in for a channel below the
  channel table's count (EXTP page:offset), the enables and their shadow,
  the buffer wrappers the protocol layer and page 0 call. Every K-line
  byte of `make kwp` goes through them. BL_Kline_ASC0_Shutdown stays: it
  has no caller. 16 of 18 buildable mutants killed, the other two
  equivalent.

- 2026-12-08: `bsw/boot_kwp_resp.c`, small parts of the KWP layer: the
  receive buffer's resets, the P2 timer's tick, the positive and negative
  response headers, the service table a session selects (only page 0's
  table at 20EH points at it, and nothing reads that). The negative
  response is `BL_KWP_Build_NegResponse`: the application has a
  KWP_Build_NegResponse, and the bootloader's C names reach application
  modules through boot_syms.inc. 21 of 22 mutants killed, the other one
  equivalent. test_cop now gives the 0D800H window the same bytes (its NVM
  block at 0D400H runs into it); 31 more tests put that block there
  without it and pass for now, to be changed the same way when one fails.

- 2026-12-08: `bsw/boot_session.c`: Timer 1's set-up, entering the
  programming session, a finished transfer, the routines' session check,
  a service's permission (also the application's, which calls the service
  through a pointer next with its R12/R13: kept, and tested), the CAN
  buffer's 8-byte copy. BL_Adc_Poll_Accumulate stays: it keeps R5 for the
  `MUL R5,R0` in the erased bytes above. All mutants killed (one didn't
  build).

- 2026-12-08: `bsw/boot_kwp_svc.c`, four KWP services the page-0 tables
  dispatch: 81H StartCommunication, 3EH TesterPresent, 28H/29H
  CommunicationControl, 11H ECUReset (its second call resets with SRST,
  inline assembly; the difftest can't follow it there, so the KWP
  sessions now end with 11 01 and check that cstart ran again). All
  mutants killed.

- 2026-12-08: `bsw/boot_can.c`: the CAN controllers' set-up from page 0's
  templates (four loaders, two pairs of the same code under two names,
  byte by byte through a volatile pointer; page 0 read through a
  zero-extended 16-bit offset: as many instructions as the assembly with
  openc166-llvm 0.2.48, compiler issue 50), a mailbox's status, a handle's pending
  flag (EXTP page:offset reads, offsets wrapping in their page as the
  assembly's do). The lower C region starts at 08EBB0H now. All mutants
  killed but one equivalent.

- 2026-12-08: `bsw/boot_stubs.c`, 17 small entries: single settings, the
  dispatch stubs the page-0 tables point at, the K-line wrappers and the
  session time-out. Their callees read registers the stubs don't set, which
  the assembly passed through: the C ones compile to a tail `JMPS` that
  sets only the arguments, and the difftest compares R12-R15 at each
  callee's entry (watch). difftest's new `Case.stubs` makes a callee return
  at once (RETS at its entry, each image's own address) where it would run
  on random RAM. BL_CAN_Init_Mailboxes is far though it calls the near
  loaders (the test caught a `_near` in the first C). All mutants killed
  but one that doesn't build.

- 2026-12-08: `bsw/boot_kwp_session.c`: 82H StopCommunication, 20H
  StopDiagnosticSession, the receive buffers' reset and the one by session
  state (?KWP_Helper_db92, KWP_RxBuf_Reset_BySession in C), the K-line baud
  setting. KWP_BL_SID_20_StopDiagSession_progB stays: in the application it
  calls through page 0's pointers (rt_callfar_via_r5r4), which the
  bootloader's C can't without ___c166_icall. All mutants killed.

- 2026-12-08: `bsw/boot_flash.c`, the flash path's small parts: the eight
  bank guard stubs (all "allowed"), running the RAM flash driver on an
  address or a page-0 table of them, the elevated write's parameters, the
  download's set-up, 37H RequestTransferExit. The driver routines keep to
  their own stack frames, so the wrappers don't stack their arguments. The
  flash scenario of `make kwp` runs all of them. Mutants killed but one,
  probably equivalent: the address classification rewrites the MTOS
  driver's state the set-up then tests. boot_layout.txt's lower region now
  starts at `asm_end`, where the assembly ends (link_boot fills it in).

- 2026-12-08: `bsw/boot_can_dispatch.c`, the CAN2 channel entries (poll,
  send, receive) and two K-line helpers (both interrupt enables, the
  re-arm). In the application they call through its pointer table
  (0A047EH on) or page 0's: the bootloader's C now has its own
  `___c166_icall` (`bsw/boot_icall.a66`, in the boot unit; the
  application's is erased while the bootloader programs), so these and
  the remaining page-0 indirect calls can be C. The entries pass R12-R15 on
  as they got them (the callees are watched). link_boot builds older trees
  too (difftest's references): boot-unit files they lack are left out, no
  boot_layout.txt means no C there. All mutants killed.

- 2026-12-08: `bsw/boot_kline_drv.c`, the K-line channel driver: selecting
  a channel table (S0CON from its record's mode and parity, the four
  interrupt levels, the baud rate), the reload value and the rate it
  achieves, the channel's status, the three interrupt hooks that call the
  record's callbacks (the application reaches them through 0A2334H on),
  ASC0's shut-down, the default baud rate, a byte sent once the transmitter
  is free, and the page-0 entries' thunks (16 routines). The mode's
  dispatch was a jump table in page 0 (031CH, pointing into the function):
  the C has its own (a `switch`), the page-0 words are 0. The divisions call
  page 0's q_rt_udiv32 as the assembly did, through a far label in
  `bsw/boot_icall.a66` (BL_UDIV32, `c166_regparam`): C's own would be the
  runtime's ___udivsi3. Left over in registers and not the same: the
  status's copy in R13/R14, BaudSelect's R5 and R12-R15, the reload's
  R14/R15 (InitBaud_Default's second callee gets the caller's R15); their
  readers are indirect calls to the K-line routines, which take R12/R13
  only. 30846 to 30422 bytes. Mutants killed but three equivalent (the
  interrupt control registers' high byte, `>=` for `>` where the base rate
  is the baud rate, the shut-down's wait) and two that don't build. test_crc
  starts the boot CRC walk at its first byte and gives the handler's hooks a
  RETS in RAM: the snapshot's walk (the new image's) finished over the
  reference's own bootloader, and 889ECH is no longer a RETS.

- 2026-12-08: `bsw/boot_kwp_mem.c`, the memory and identification
  services: 1AH ReadEcuIdentification with its record copy, 23H
  ReadMemoryByAddress and 3DH WriteMemoryByAddress (each with the `_Loop`
  entry inside it, which nothing reached on its own), 3DH's exec-arm path
  (format 80H: interrupts off around the RAM routine's first two steps).
  The range check (assembly) gets the region table's pointer and count on
  the C's stack, as page 3 and the offset, as before. The test keeps
  addresses where both images hold the same bytes: of the 21 bits the
  check keeps, below 200000H everything but RAM and 090000H-0FFFFFH
  mirrors the flash (the bootloader too); the security byte's pointer
  (0E7D4H) at RAM (above 0E800H it read each image's own memory).
  difftest's `watch` takes a fixed address and count ("NAME", 0E7A0H, 20H:
  the bytes alone), for the exec words the RAM routine sees. Mutants killed
  but two equivalent and the interrupt disable (no interrupt source is
  enabled in the harness; the BCLR/BSET IEN checked by hand). 30422 to
  30342 bytes.

- 2026-12-08: `bsw/boot_kwp_dl.c`, the download services: 34H
  RequestDownload, 36H TransferData with its block write
  (BL_Program_TransferBlock, near), 3BH WriteDataByLocalId (six fixed
  records), and SID 31H's routines 04H/05H (BL_Routine_ProgramLevelFlag).
  The flash writes go through Elevated_Write_Routine_Wrapper with the exec
  magic armed step by step; the test stubs the write and watches its
  arguments, the bytes and the magic it sees. The target's classification
  (assembly) compares the bank and the block counter's byte as one word, so
  a target is valid only while the counter is 0, as 34H leaves it.
  difftest: several watches of one function share its breakpoint (each
  recorded, in order; the second used to replace the first). Mutants killed
  but one equivalent and the level flag's re-read after the write (the
  write is stubbed). 30342 to 30116 bytes.

- 2026-12-09: `bsw/boot_can2_obj.c`, the CAN2 channel on the controllers'
  message objects: a frame sent (object 1), one read (objects 2, 3), the
  poll (bus-off recovery on 0EF00H, the send's completion, a frame
  received). The message control registers take bit pairs, written as the
  assembly writes them. The test makes both controllers' registers and
  objects random and compares them after (not the TXRQ pairs). Mutants
  killed but two equivalent (bit pairs the second write sets or resets
  anyway). 30116 to 29894 bytes.

- 2026-12-09: 27H SecurityAccess (into `bsw/boot_secacc.c`, with its
  helpers) and 83H AccessTimingParameters (`bsw/boot_kwp_timing.c`).
  27H: the level from page 0's tables (sub-functions 4D0H, lengths 4D2H,
  the seeds' addresses 4C8H), the key after the seed; SHL's count is its
  low 4 bits (the level from RAM: `LEVEL & 15`). The test patches the two
  levels' seeds and keys in page 0, the same in both images, and keeps the
  level 0 or 1 (beyond, the tables run into page 0 that differs). 83H:
  limits, defaults and given sets per session type (81H, 82H, 85H; the
  descriptor table patched to RAM in the test), as explicit byte writes and
  compares (no constants of the module's own). Mutants killed but
  equivalent ones (the seeds below 4000H, SetPenaltyDelay's 0 and 1) and
  two that don't build. 29894 to 29638 bytes.

- 2026-12-09: `bsw/boot_kwp_entry.c`, the session entries: 10H
  StartDiagnosticSession, the tester-present dispatch, a channel's status
  class (page 0's jump table at 03F8H zeroed; the C has its own switch),
  the receive channels' reset, entering the standard and the programming
  session, the response's flush. The application's pointer table (read
  through DPP1 at 44xxH) as linear 0A04xxH. Some of its entries point back
  into the bootloader by name (the mailbox status, the segment submit, the
  pending clear, the transmit data). The test stubs the transport and the
  session set-up and watches them with only the arguments they take:
  difftest's `watch` takes ("NAME", n), R12 and the next n-1 registers (the
  rest are their callers' leftovers). The mailboxes' base (0C1AAH) points
  at RAM, the pending clear is stubbed (it writes where random descriptors
  say), and the application's handle lookup runs (a stub would hand back
  its own address's low byte). Mutants killed but two equivalent and the
  programming flag kept across the stubbed restart. 29638 to 29580 bytes.

- 2026-12-09: `bsw/boot_kwp_glue.c`: the programming session's restart
  (KWP_Init_ProgrammingSession), the channels' set-up, the service table's
  dispatch, a request's processing (the service, its response framed and
  sent after the P2 minimum) and ?KWP_Helper_ed26 (no caller). The test
  gives the dispatch a service table in RAM (the handlers the
  application's Nop_dfc02, watched) and stubs the dispatch where the
  request's processing calls it. Mutants killed but two that don't build,
  one equivalent (bit 8 cleared after the flags were zeroed) and two only
  a stubbed callee could see (the session state 1 between the restart's
  callees, bit 13 set again by a real service). 29580 to 29588 bytes.

- 2026-12-09: `bsw/boot_kwp_tick.c`, the K-line session tick
  (KWP_Session_Tick). In the assembly it ran on into
  KWP_SessionTick_SendResponse and ?KWP_SessionTick_Helper1-4 by jumps,
  all leaving through the tick's epilogue (none could be entered alone;
  Helper3/4 had no caller): one function with static parts now. The erased
  words at 08D7D0H-08D7FBH sat in its deferred-change path. There they ran
  as BSET R15.15 and, after them, BSET bl_mode_status_flags.15 and MUL
  R5,R0, before the 300000-baud setting. The C keeps the bit 15 set (R15
  and MD are not read after). The test steers the flag words into the
  paths (no request, a response under way, a request received) besides
  random ones, which rarely reach the deeper paths. And `bsw/boot_kwp_progb.c`:
  20H StopDiagnosticSession of comms table B, and SID 31H's routine 0FAH
  (the uploaded MTOS loader checked: header, "MT", CRC; then run at
  0C014H; its test stub there sets a bit to show the call). Mutants killed
  but one equivalent (the state timer the response's builder overwrites)
  and one that doesn't build. 29588 to 28998 bytes.

- 2026-12-09: `bsw/boot_routines.c`: 31H StartRoutineByLocalId with its
  flash routines (BL_Routine_EraseOrInit, BL_Routine_ComputeChecksum, both
  near). Its first C crashed openc166-llvm 0.2.49 (compiler issue 51,
  fixed in 0.2.52). The test patches the application's signature
  (09FFF0H), the program zone's start (0A0000H) and the triple-stored
  blocks (3FE8H, 0A0068H, 090010H) so every path runs; the near driver
  loop runs with the far driver call stubbed (a stub is a RETS). difftest's
  `watch` takes ("NAME", "R12", "R15", "bytes"): the bytes at a pointer
  into the stacks compared, the pointer not (the 4 bytes the elevated write
  gets). Mutants killed but three equivalent (the bank guards always OK,
  a mask bit past the compared bytes, a message length the entry check
  already fixed). 28998 to 28730 bytes (with 0.2.52).

- 2026-12-09: the memory request's range check
  (BL_Check_Address_Range_Access, into `bsw/boot_kwp_mem.c` with its
  callers 23H/3DH; kwp_compression.a66 calls it too) and the download's
  range classification (BL_Flash_ClassifyOpAddrRange, near, into
  `bsw/boot_flash.c`). The range check walks the region table and runs on
  into the regions that follow without a gap; the asm wrote the request and
  the limit through DPP0 set to their page (offsets below 4000H), the C
  through paged pointers. Its own test (test_boot_rangecheck) builds region
  tables in RAM. The C re-reads the request's 32-bit fields at each use as
  the asm did; caching them in locals made it larger and slower (spills),
  so it stays: 26% more instructions, the bootloader 28730 to 28974 bytes.
  Mutants killed but two that don't build and three equivalent (a
  threshold the earlier test decides, two starts the later checks also
  give 0).

- 2026-12-09: BL_Prog_DeferredResponse_SM into `bsw/boot_kwp_tick.c` (only
  the tick calls it; it shares the tick's rate helpers): the 300000-baud
  switch for a response, then the response's first byte once P2 has
  passed. Mutants killed but one equivalent (the interrupt enables' "on"
  is any non-zero byte). 28974 to 28614 bytes.

- 2026-12-09: 10H StartDiagnosticSession of comms table B
  (KWP_BL_SID_10_StartDiagSession_progB) into `bsw/boot_kwp_progb.c`: the
  session type with the K-line rate it asks for (the default, page 0's five
  at 408H, or selector 06H's own 24-bit rate), set after the response went
  out. Selector 06H is this project's addition. Its 2% check can't reject
  anything: the deviation is (|rate asked - rate achieved| x 1000) / rate
  asked. The assembly's MULU keeps only the product's low word (MDL). Below
  about 30000 baud the reload's rounding keeps the error well under 2%, and
  above that the truncated product over the rate is at most 2 per mille. So
  NRC 22H for a rate too far off never comes. The C keeps this (the low
  word); the two mutants about it survive as equivalent. 28614 to 28204 bytes.

- 2026-12-09: BL_Crc_Verify_Step into `bsw/boot_crc.c`: one byte of each
  of the three background CRC walks (boot zones from page 0's table, the
  ECU's program blocks from the image header, the calibration) per call.
  The tables are read as the asm read them: page 0's with EXTP (the
  offset wrapping in the page) and the application's and calibration's as
  near data through DPP1/DPP2. A first C with linear addresses differed for
  a zone index past the table, where 0BEE8H + index x 8 runs into DPP3's RAM
  (test_crc's Diag_CRC16 caught it). Mutants all killed. 28204 to 28200
  bytes. cut_funcs.py (the scratch helper) now stops at a "C since" note,
  so a cut can't take a data block that follows the routine (it took
  BL_FlashDriver_RamImage_Program's twice before).

- 2026-12-09: `bsw/boot_commobj.c`, the transport's communication-object
  manager: its set-up from a descriptor (CommObj_Manager_Init), a handle's
  pending flag (CommObj_SetPendingByHandle), and ?CommObj_Helper1/2 (no
  caller). CommObj_InitMailboxByHandle stays in assembly for now. The
  receive path calls a descriptor's callback right after it with the
  handle still in R12, which the asm leaves alone; it moves with that
  path. Mutants all killed. 28200 to 28162 bytes.
  BL_validate_app_launch_or_download stays: it sits at 088000H, where
  cstart jumps. So does BL_download_service_loop for now: the main loop
  never returns, so difftest can't compare it, and only make kwp runs it.

- 2026-12-09: the transport's segment routines into `bsw/boot_commobj.c`:
  CommObj_Tp_SetTxData, CommObj_Tp_WriteSegment (its fifth argument on the
  user stack, as the asm passed it and as the C convention does: the
  caller pushes it, the callee finds it at [R0] on entry),
  CommObj_Tp_Send and CommObj_Tp_SubmitSegment. The test passes
  WriteSegment's fifth argument by writing it at difftest's USP, and lets
  CommObj_Tp_BeginSend (assembly) run, since a stub would return its
  leftover RL4. Mutants killed but one equivalent (BeginSend reads only
  R12) and one that doesn't build. 28162 to 27854 bytes.

- 2026-12-09: the transport's frames into `bsw/boot_commobj.c`: a
  message's first frame (CommObj_Tp_BeginSend), its consecutive frames
  (CommObj_Tp_BuildConsecFrame) and a flow control (CommObj_Tp_SendFrame).
  Each builds its frame on the stack and hands it to BL_CAN2_Tx_Dispatch
  (declared with three parameters here, so R15 passes as it was; since the
  shared headers it takes three, none of its callees reading R15). The test
  stubs the dispatch and compares the frame byte by byte. difftest's
  watch takes ("NAME", "R14", "R13", "bytes", 3): the bytes at a pointer
  into the stacks, and R12 and the next 2 registers alone. Mutants all
  killed. 27854 to 27446 bytes.

- 2026-12-09: the transport's state machines into `bsw/boot_commobj.c`:
  CommObj_Tp_TxStateMachine (a frame sent, by the mailbox's state),
  CommObj_Tp_Dispatch (the mailboxes' timers and their expiry) and
  CommObj_Service_All (the polled channels). Page 0's two jump tables at
  034AH and 0358H became switches; their words are zeroed in boot_low and
  their arms' PUBLIC lines are gone. The application's comm_build.c calls
  TxStateMachine by the bootloader's link address: its macro now uses the
  C symbol's (upper case) name. The records' callbacks are a RAM stub that
  stores R12 alone (the tag index or the handle they get; R13-R15 are the
  callers' leftovers). Mutants all killed. 27446 to 27268 bytes.

- 2026-12-09: the transport's receive into `bsw/boot_commobj.c`:
  CommObj_Tp_OnRxFrame (a single, first, consecutive or flow control frame
  by its protocol control nibble) and CommObj_InitMailboxByHandle (kept in
  assembly so far, because its callers passed the handle on in R12; all of
  them are C now). The transport layer is all C. The asm called the
  records' callbacks with the CAN2 read's leftover R12 on most paths; the
  C passes the tag index there (and the handle after a mailbox reset, as
  the asm did). A first frame's length keeps its low byte alone, as the
  asm did. The application's comm_build.c calls OnRxFrame by the C
  symbol's address. The test runs the bootloader's own CAN2 read on
  message objects 2/3 of the controller at 0EF00H, masks 0C192H (the
  read's buffer pointer, a stack address) and counts each callback slot's
  calls in a RAM stub. A record's partner past the table sends a flow
  control's callback through a random pointer (in both), so the test keeps
  partners to records 0-3. Most inputs are crafted so that tag i's
  mailbox and control block expect the frame (its message id, tag,
  state and sequence number), else the consecutive frames' paths stay
  rare. Mutants killed but three: one equivalent (InitMailboxByHandle
  clearing bit 0 when it is clear) and the handle passed to two +18H
  callbacks, which the counting stubs can't see (R12 there was a
  leftover on the other paths). 27268 to 26680 bytes.

- 2026-12-09: the RAM flash driver's runners into `bsw/boot_flash.c`:
  Elevated_Write_Routine (the program routine, on blank flash only when
  armed with 53H, an odd start a byte early) and
  BL_Flash_RamDriver_CopyExecWipe (the erase routine). Both copy their
  image (its labels now PUBLIC) to 0C000H and the common tail to 0C160H,
  call the application's hooks at 0A0462H/0A0466H when it is the caller,
  run the driver and wipe it. The erase routine doesn't save R9 (the asm
  callers saved R6-R9 themselves): the C calls it from inline asm that
  declares R9 clobbered. The tests run the real drivers on the simulated
  am29f400bb, in the bootloader's two blank 8 KB sectors (084000H,
  086000H), patched with random data in both images, and compare them.
  An erase takes about 6M instructions. Inputs kept to what returns:
  an erase armed with 96H samples the supply (ADC channel 1, 2A0H in the
  simulator) and resets the chip above 0C4H, so those target below
  4000H, which the driver refuses first; an odd erase target traps
  (ILLOPA: the driver reads a word there); a write armed with 65H over
  data never completes and waits for the watchdog. Mutants all killed
  (the odd start's address step is one word: an odd low word never
  borrows). Bootloader 26680 to 26442 bytes.

- 2026-12-09: the K-line KWP protocol state machine into
  `bsw/boot_kline_sm.c` (BL_Kline_KwpProtocol_SM, 16 states: the wake
  byte, a request's header and SID, its checksum, the turnaround, the
  response's bytes each after its echo). Page 0's jump table at 0420H
  became a switch (zeroed in boot_low). State 6, a request's data bytes,
  stays in assembly as BL_Kline_ProtoState6: custom/kwp_program_rx.a66's
  fast TransferData receive (boot2, 08F4F8H, GKFlasher's fast flashing)
  is entered by a jump with the state machine's frame (R9 the timer, the
  byte at [R0]) and leaves by jumps to L_CC80, L_CC88 or L_D02A. The shim
  builds that frame and owns those three labels (the original receive
  between them), so the custom code is unchanged; the request pointers'
  check that followed L_D02A is the C's, after the call. The test runs
  the channel's status and receive (the channel table pinned to channel
  0: random, it could point into the stacks) and the rates' computation,
  stubs and watches the calls with effects elsewhere, and counts the
  application's hook (0A041CH) in a RAM stub. 26442 to 25964 bytes.

  The KWP flash session's last step first failed at this size, and
  passed with 2 bytes of padding. The ECU did start the application,
  which spends about 75% of that second in the bootloader's CRC step
  (its background checks). tools/kwp_session.py sampled the PC every
  10 ms, the scheduler's own tick, so every sample saw the same phase of
  it and the count (20-30 of 100, against "more than 20") moved with the
  layout. It samples every 997 us now (1000 samples: 450 here, 0 with a
  blank program area).

A bootloader that differs between the images broke assumptions in the
harness and in tests; changed with this first port:

- difftest's snapshot: the new image boots, and the reference starts from
  the same snapshot with its own flash written over it. By the 1M
  instructions the snapshot is taken at, the application runs and calls the
  bootloader, so booting each image on its own left the timers, an SSC
  transfer and the interrupt requests at different points. Every
  interrupt source's enable is off in the snapshot: a call that sets IEN
  (the scheduler, the flash writes' exit) took whichever request had come
  by then, on the random register bank.
- syms.json has the bootloader's labels; one the application also has
  (case-insensitively: KWP_Build_NegResponse) is `bsw.NAME`.
- 0D800H-0DFFFH through DPP3 is the bootloader's code mirrored (from
  08D800H), not RAM. Fault-memory and shadow-table records past XRAM2, and
  those of empty (FFh) slots and ids, are read from there, in the ECU too
  (Diag_VS_Plaus reads the age of slot FFh at 0DDFAH). Tests that read there
  give both images the same random bytes in the window first
  (`_syms.mirror`: test_backup, test_diag_s3da, test_comm_ccp);
  test_comm_cmd01's "addresses the images agree on" leave the bootloader
  out; test_ex keeps seg_nr a segment number (a random one stored over the
  freeze-frame list).
- The references (build/ref/<commit>) are built once, with the compiler of
  that day, and kept: after a compiler bump the application's C in a
  reference can sit elsewhere than in the new image. A test therefore
  doesn't put an application routine's address into data (a callback, a
  handler); it uses a stub in RAM (the same in both): test_boot_kline_drv's
  stores R12-R15 to compared RAM, test_boot_kwp_glue's sets a bit. Stubs and
  watches by name are fine (each image's own address).
- `reloc_scan.py --boot`'s `nearimm` skips `[Rn+#disp]` displacements and
  the flash-unlock/RAM-test patterns, which coincide with code offsets as
  the code moves.

The
reset code, register self-test and RAM march tests stay in assembly. Test a full
KWP flashing session in the simulator, then on the bench with BSL recovery at
hand. The remaining `custom/kwp_*` modules move with it.

### Stays in assembly

The vector table, the page-28h trampolines, the checksum and ID tables, the
cstart self-tests, and the interrupt handlers that switch register banks
(comm_pwm3, sys_adcint, sys_call, sys_cap, sys_ivvt, sys_s0, sys_segment,
sys_t4, sys_ti, the SMARTRA receive/transmit phases in sys_rx/sys_tx and
custom/kwp_fast_rx): see "Interrupt handlers" above for why. The handlers
that need no register are C.

## Expected compiler issues (to check early)

1. **DPP mapping.** The firmware runs with DPP0 = 24h (calibration),
   DPP1 = 28h, DPP2 = 25h, DPP3 = 3. The compiler's small model assumes
   DPPn = n, so near data in C would get the wrong pages, silently. Using the
   medium/large model instead costs an `EXTS` per access; the likely fix is a
   DPP-map option in the compiler. Fixed: `NOF` and `--dpp` (openc166 0.7.0).
2. Whether 32/16 division lowers to `DIVLU` or calls `__udivsi3`.
3. Asm helpers whose callers test flags after the call, which C cannot return.
4. `char` results returned only in RL4 at the asm boundary.
5. Jump tables (the design notes say `JMPI` jump tables are off). On since
   openc166-llvm 0.2.49 (2026-12-08): each table sits in its function's own
   section, after it, as `DW SOF` entries read with `EXTS #SEG` /
   `[Ri+#SOF LJTIn]`, so it moves with the function. Switch lookup tables
   (constants of the module's own) stay off (`-switch-to-lookup=false`).
6. `_at` on fixed bitwords (0FD00H...) and calibration constants.
7. Interrupt register banks colliding with the firmware's banks (0FC2EH up).

Each issue gets a minimal repro, a fix in openc166-llvm with a lit test, and a
bump of the pinned compiler. Work around in the firmware only when blocked, with
a comment pointing at the issue. Issues found so far are listed in
[compiler-issues.md](compiler-issues.md).

## Checking the callers

`tools/callers.py` does the caller check for a whole module at once: a
liveness analysis over every asm module, the generated C and the
bootloader, which says for each call site what is read after the call
before being written (registers by byte half, flags, MDL/MDH) and where,
following values through returns into the callers' callers. Register saves
in a prologue and restores before a return don't count, a move counts only
if its destination is read, R6-R9 are left out (the C preserves them), and
calls through `rt_callfar_via_r5r4` are followed when the pointer comes
from a DW table or the bootloader's page 0.

    tools/callers.py --module asw/sys/sys_axis.a66 --expect R4
    tools/callers.py --entry Read_MD_Signed      # and what it reads on entry

It reproduces what was found by hand for `rt/` (the byte lookups' callers
read RL4 only; the one `ti_cast` caller that pushes R5). What it can't
see: indirect calls other than those, and a value pushed in one register
and popped into another (it counts the push as a read).

## Done, per module

Its callers are checked (`tools/callers.py`), it builds, `make reloc` says
`open: none`, the A2L is unchanged, the differential tests pass, the size
change is recorded and `make check` passes.
