# The reset code (cstart) and the start-up magic words

This article describes the code that runs first after each reset: `cstart_reset_selftest_ramtest`.
It also describes the fixed words ("magic words") that this code and the start-up decision read.
These words decide where the CPU goes after a reset.
[architecture.md](architecture.md) gives the full path from reset to the application.
[bootloader.md](bootloader.md) describes what the bootloader does if it keeps control.

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.

## Summary

| step | address | what it does | result if it fails |
|---|---|---|---|
| 1 | `0x88046` | sets up the CPU, the bus, the stack and the DPPs, then `EINIT` | — |
| 2 | `0x880C4` | register self-test with `5555h` | endless loop (the watchdog resets the CPU) |
| 3 | `0x8814C` | makes sure that `SYSCON` is `E30Eh` | software reset (`SRST`) |
| 4 | `0x8816E` | sets three port pins | — |
| 5 | `0x88182` | **the shortcut:** if `0x4FFF0` contains `A55Ah C956h`, it jumps to `0x48004` | — (no shortcut) |
| 6 | `0x881A8` | records a watchdog reset, sets up the watchdog | — |
| 7 | `0x881B8` | stack self-test, then the program-zone header check | sets bit 15 of R15 |
| 8 | `0x881D4` | RAM tests of five regions, which also clear the RAM | sets one bit of R15 for each region |
| 9 | `0x882D0` | writes R15 to `bl_selftest`, clears the registers | — |
| 10 | `0x882FA` | jumps to `BL_validate_app_launch_or_download` (`0x88000`) | — |

The code is in `firmware/bsw/bootloader.a66`. It stays in assembly
([c-migration.md](../c-migration.md#stays-in-assembly)), because no C environment exists before it ends.
The application header and signature checks are in C, in `firmware/bsw/boot_appcheck.c`.

## The magic words

| words | address | reader | meaning |
|---|---|---|---|
| `A55Ah C956h` | `0x4FFF0` (≡ `0xCFFF0`) | cstart, step 5 | jump to `0x48004` (≡ `0xC8004`) with no checks |
| `4890h 4224h` | `0xA0000` | cstart step 7, `BL_validate_app_launch_or_download` | the program zone (application) is valid |
| `2442h 9048h` | `0x9FFF0` | `BL_validate_app_launch_or_download` | the calibration is valid (the "signature") |
| `5555h`, `AAAAh`, `5556h` | registers, RAM | cstart, steps 2 and 8 | test patterns only |
| `81CCh` | stack | cstart, step 7 | stack test pattern only |

All words are 16-bit little-endian. Thus, in the image file, `A55Ah C956h` is the bytes `5A A5 56 C9`.
`BL_Routine_ComputeChecksum` (`31 02`) writes the header and the signature after a correct download.
`31 00` and `31 01` write `0` over them before an erase.
[bootloader.md](bootloader.md#check-and-validity-marks-31-02-31-03) describes this.

## Step 1: CPU and bus set-up

The reset vector at `0x0000` (`bsw/boot_low.a66`) contains `JMPS 08:8046`.
At reset, the CPU uses the reset values of all registers. The watchdog runs.
The interrupts are off.

cstart sets these registers:

| register | value | meaning |
|---|---|---|
| `CP` | `F206h` | the register bank: R0 at `0F206h`, R15 at `0F224h` |
| `DPP0`, `DPP1`, `DPP2` | `24h`, `28h`, `25h` | the same DPPs as the application (`0x90000`, `0xA0000`, `0x94000`) |
| `XPERCON` | `0C03h` | CAN1, CAN2 and both XRAM blocks on |
| `SYSCON` | `E30Eh` | segmented mode, no internal ROM, CLKOUT on, X-peripherals on |
| `ADDRSEL1`, `BUSCON1` | `1008h`, `858Eh` | CS1: 1 MB at `0x100000` (the flash again), 16-bit, 1 wait state |
| `ADDRSEL2`, `BUSCON2` | `FFF0h`, `052Eh` | CS2: parked at `0xFFF000`, 8-bit. Step 8 moves it for a short time. |
| `ADDRSEL3`, `BUSCON3` | `00A0h`, `85AFh` | CS3: 4 KB at `0x0A000`, the output latch |
| `ADDRSEL4`, `BUSCON4` | `FFE0h`, `013Fh` | CS4: off |
| `BUSCON0` | `45BFh` | CS0 (the flash): 16-bit demultiplexed, no wait state |
| `PICON` | `CFh` | input thresholds |
| `STKOV`, `STKUN`, `SP` | `F228h`, `F2C4h`, `F2C4h` | the system stack: `0F228h`–`0F2C3h` |

Then it writes `3Bh` to `out_latch` and to the output latch at `0x0A000` (through `EXTP #02h`).
Then it executes `EINIT`. After `EINIT`, the CPU does not accept changes to `SYSCON`, `BUSCON0` and some other registers.

## Step 2: register self-test

cstart puts `5555h` in R0–R15. It adds R15 to each register. Each register then contains `AAAAh`.
It negates R15 (`5556h`) and adds it to each register. Each sum must be `0`.
At the end, R15 + `AAAAh` must also be `0`.

If one sum is not `0`, the CPU stays in an endless loop at `0x8814A`.
The watchdog then resets the CPU, because the code does not service it.
A CPU with a defective register thus resets again and again.

## Step 3: SYSCON check

cstart compares `SYSCON` with `E30Eh`.
If they are not the same, it writes `0` to the words at `0F200h`, `0F202h` and `0F204h`.
Then it executes `SRST` (software reset).
We do not know the purpose of these three words.

## Step 4: port pins

| pin | level | function ([io-map.md](io-map.md)) |
|---|---|---|
| P4.5 | high, output | PSU ENABLE: keeps the power supply on |
| P6.6 | low, output | HIP0045 IN1 |
| P8.6 | low, output | selects the line of ASC0 (K-Line or W-Line) |

## Step 5: the shortcut (`A55Ah C956h`)

cstart reads two words with `EXTP #13h`, offset `3FF0h` and `3FF2h`:

```asm
        MOV R1,#DATA16 03FF0H
        EXTP #013H, #01H
        MOV R1,[R1]                 ; word at linear 4FFF0H
        CMP R1,#DATA16 0A55AH
        JMPR cc_NE,L_81A8           ; not the magic word: usual start-up
        MOV R1,#DATA16 03FF0H
        ADD R1,#02H
        EXTP #013H, #01H
        MOV R1,[R1]                 ; word at linear 4FFF2H
        CMP R1,#DATA16 0C956H
        JMPR cc_NE,L_81A8
        JMPS 004H,08004H            ; to linear 48004H
```

Page `13h` starts at linear `0x4C000`. Thus, the words are at linear `0x4FFF0` and `0x4FFF2`.

### Why 0x4FFF0 is the same as 0xCFFF0

The flash (Am29F400BB, 512 KB) is on CS0. It uses the address lines A0–A18 only.
The CPU does not send A19 to the flash. Thus, the flash shows the same 512 KB at `0x00000` and at `0x80000`.
Linear `0x4FFF0` and linear `0xCFFF0` read the same flash cell.
The jump target `0x48004` is also the same cell as `0xC8004`.
The image file (`build/out/opengk01.bin`, 512 KB) uses the same addresses: file offset `0x4FFF0`.

### What is at these addresses

- `0xCFFF0`–`0xCFFF3` is in the movable code of the application (`asw/**`, placed by `firmware/layout.txt`).
  In the stock layout, `asw/sys/sys_stack.a66` was at this address. Its label `L_CFFF0` shows this.
- In the current image, these four bytes are erased (`FF FF FF FF`). Thus, the shortcut does not operate.
- `0xC8004` is also in the movable code of the application. In the current image, it is not the start of a function.

### What the shortcut skips

If the words agree, the CPU goes to `0xC8004` with this state:

| item | state |
|---|---|
| CPU, bus, stack, DPPs | set up (steps 1–4), `EINIT` done |
| registers | R1 = `C956h`, R8 = `E30Eh`, the other registers `0` |
| interrupts | off |
| watchdog | still at its reset setting (`WDTIN = 0`, `WDTREL = 00h`): about 5.5 ms at 24 MHz. The code at `0xC8004` must service it. |
| RAM | **not tested and not cleared** |
| `bl_selftest` | not written |
| application header, signature, redundant blocks | **not examined** |
| bootloader | **not started.** No KWP on CAN or on K-Line. |

The code at `0xC8004` gets control at each reset, before all other checks.
We do not know the purpose of the shortcut. It is possibly a development or production-test function.

### The risk, and the build check

If an image has `5A A5 56 C9` at `0x4FFF0`, the CPU jumps into the application code at each reset.
The bootloader does not start. Thus, `31 00` and a new download are not possible on CAN or K-Line.
To recover the ECU, you must then use a flash programmer.

A change of `layout.txt` can move any module to `0xCFFF0`.
Thus, `tools/build.py` examines the image after it links all units.
If the four bytes are `5A A5 56 C9`, the build fails with this message:

```
ERROR: 0xCFFF0 holds A55Ah C956h, the bootloader's reset shortcut to 0xC8004: change firmware/layout.txt
```

If you change the layout and get this error, move a module so that other bytes are at `0xCFFF0`.

### To use the shortcut on purpose

We do not recommend this. If you must do it, obey these rules:

1. Put your code at `0xC8004`. It must service the watchdog in less than 5 ms.
2. Your code must clear the RAM that it uses. cstart did not do this.
3. Your code must make it possible to get back to the bootloader.
   For example, jump to `0x88046` with the shortcut words disabled, or call `BL_download_service_loop` after its set-up.
4. Remove the build check in `tools/build.py` only for this image.
5. Before you flash it, make sure that you have a flash programmer that can write the ECU.

## Step 6: watchdog

If `WDTCON` bit 1 (`WDTR`) is set, the last reset came from the watchdog. cstart then sets bit 0 of R15.
Then it writes `9201h` to `WDTCON` (reload value `92h`, input `fCPU/128`) and executes `SRVWDT`.

> Step 8 clears this bit again. See *The R15 overwrite* below.

## Step 7: stack self-test and header check

cstart pushes `81CCh`, pops it and compares it.
If the value is correct, it calls `Compare_start_of_PRG_zone_to_hardcoded_values_rets_bool_rl4`.
This function examines the program-zone header at `0xA0000` (`4890h 4224h`).
It returns 1 (correct), 2 (erased) or 0 (other value).

If the stack test fails, or the result is not 1, cstart sets bit 15 of R15.
In cstart, this bit only has an effect on the first RAM test (step 8): the test then covers the full region.
The real start-up decision examines the header again at `0x88000`.

## Step 8: RAM tests

cstart tests five regions. The tests also clear the RAM. Thus, the C code later finds `0` in all tested RAM.

| R3 (bit in R15) | region | end that the application gives | test |
|---|---|---|---|
| `0002h` | internal RAM `0F220h`–`0FDFEh` | word at `0xA0454` (`FDFEh`) | word test (`_BL_Cstart_StackFill`) |
| `0004h` | XRAM `0E000h`–`0E7DEh` | word at `0xA0456` (`E7DEh`) | word test |
| `0008h` | XRAM `0C000h`–`0D7FEh` | word at `0xA0458` (`D7FEh`) | word test |
| `4000h` | CS2 RAM at linear `0x91000`–`0x93FFE` | none (`FFFFh`, thus the full region) | word test |
| `0010h` | CAN1 message objects 1–15, data bytes (`0EF17h`–`0EF1Fh`, …) | none | byte test (`BL_RamTest_March`) |

### The word test

`_BL_Cstart_StackFill` gets the start (R0), the end (R1), the end that the application gives (R2), the result bit (R3) and the return address (R4).
It returns with `JMPI [R4]`, because no RAM is ready for a `CALL`.

1. It selects the end. If R15 bit 15 is set, or R2 is not between R0 and R1, it uses R1. Otherwise, it uses R2.
2. It writes a walking 1 (`0001h` … `8000h`) and then a walking 0 (`FFFEh` … `7FFFh`) to the first word. It reads each value back.
3. It fills the region with `5555h`.
4. From the end to the start, it adds `5555h` to each word (the result must be `AAAAh`), then `5556h` (the result must be `0000h`).
5. If a check fails, it sets the R3 bit in R15 and writes `0` to the full region.

### The CS2 RAM

For this test, cstart sets `ADDRSEL2` to `0904h` (64 KB at `0x90000`). With `DPP0 = 24h`, the offsets `1000h`–`3FFEh` are linear `0x91000`–`0x93FFE`.
This is the calibration area of the flash. A development ECU has RAM on CS2 at this address.
A production ECU has no RAM there: the test then fails, and bit 14 stays set.
After the test, cstart sets `ADDRSEL2` to `FFF0h` again.
CCP uses bit 14 to offer or refuse the CAL resource ([ccp.md](ccp.md)).

### The byte test

`BL_RamTest_March` tests the CAN1 message objects at `0EF10h`–`0EFFFh`.
For each 16-byte object, it tests bytes 7–15 (the 8 data bytes and the byte after them).
It writes `55h`, adds `55h` (`AAh`), adds `55h` (must be `FFh`), and adds `01h` (must be `00h`).
If a check fails, it sets bit 4 of R15 and writes `0` to the data bytes.

### The RAM that cstart does not clear

| range | content |
|---|---|
| `0F200h`–`0F21Fh` | three words at `0F200h`–`0F204h`, then R0–R12 of the register bank |
| `0E7E0h`–`0E7FFh` | the reset cause (`rst_cause` at `0E7FCh`, `rst_cause_inv` at `0E7FEh`): it stays after a reset |

## Step 9: the result (`bl_selftest`)

cstart writes R15 to `bl_selftest` (`0E79Eh`) and `bl_selftest_2` (`0E7B8h`).
Then it writes `0` to R1–R15 and sets R0 (the user stack) to `0F37Ch`.

| bit | meaning | reader |
|---|---|---|
| 0 | the last reset came from the watchdog | `ecu_diag_sf_word` bits 0–4 (`diag_trt.c`) |
| 1 | internal RAM failed | `ecu_diag_sf_word` |
| 2 | XRAM `0E000h` failed | `ecu_diag_sf_word` |
| 3 | XRAM `0C000h` failed | `ecu_diag_sf_word` |
| 4 | CAN1 message objects failed | `ecu_diag_sf_word` |
| 14 | no RAM on CS2 | CCP (`comm_cmd01.c`, `comm_ret.c`, `comm_build.c`) |
| 15 | stack test failed or the header is not valid | — |

### The R15 overwrite

The internal-RAM test starts at `0F220h`. The register bank starts at `CP = 0F206h`.
Thus, the test writes over R13 (`0F220h`), R14 (`0F222h`) and **R15 (`0F224h`)**.
After a correct test, R15 is `0`. After a failed test, the test writes `0` to the full region, and R15 is also `0`.

Thus, bits 0, 1 and 15 of `bl_selftest` are always `0`. Only bits 2, 3, 4 and 14 can be set.
We tested this in the simulator (`5wy19`): with an erased header, R15 is `8000h` before the test and `0000h` after it.
The stock bootloader does the same. Refer to [findings.md](findings.md) B7.

## Step 10: the start-up decision

cstart jumps (`JMPA`) to `BL_validate_app_launch_or_download` at `0x88000`. This routine examines three items:

1. the program-zone header at `0xA0000`: `4890h 4224h`,
2. the signature at `0x9FFF0`: `2442h 9048h`,
3. the triple-stored blocks (page 0 at `0x3FE8`, and the two blocks that the application pointers at `0xA049A` and `0xA04BE` give). The result must be `20h`.

If all three are correct, it reads a far pointer at `0xA045A` (`app_if_app_main`) and calls it.
In the current image, this pointer is `0xA49C0` (`App_Main`). `App_Main` does not return.

If one item is not correct, it sets `bl_mode_status_flags` bits 5 and 6, starts the K-Line UART, starts the security-access penalty delay,
and starts `BL_download_service_loop`. This loop does not return.

## The application interface words that cstart reads

The application interface table (`asw/sys/sys_spin.a66`) has these words for the reset code:

| address | label | value | use |
|---|---|---|---|
| `0xA0454` | `app_if_ramtest_end` | `FDFEh` | end of the internal-RAM test |
| `0xA0456` | | `E7DEh` | end of the XRAM `0E000h` test |
| `0xA0458` | | `D7FEh` | end of the XRAM `0C000h` test |
| `0xA045A` | `app_if_app_main` | `App_Main` | the entry point of the application |

If the application is erased, these words are `FFFFh`. The RAM tests then use the full regions.

## Where to find the code

| subject | file |
|---|---|
| reset vector | `bsw/boot_low.a66` |
| cstart, RAM tests, start-up decision | `bsw/bootloader.a66` |
| header, signature, redundant blocks | `bsw/boot_appcheck.c` |
| the words at `0xA0454`–`0xA045D` | `asw/sys/sys_spin.a66` |
| the build check of `0xCFFF0` | `tools/build.py` |
