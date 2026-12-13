# CCP: the CAN Calibration Protocol

This article describes the CCP 2.1 slave of the ECU:
the commands, the security, the memory access, the DAQ lists and the calibration pages.
It also describes the functions that the A2L does not show.

The top-level [README](../../README.md#a2l) tells you how to use the A2L with INCA or CANape.
The CAN messages are in [can-bus.md](can-bus.md).

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.

## Overview

| item | value |
|---|---|
| protocol | CCP 2.1 (`GET_CCP_VERSION` returns 2.1) |
| station address | `0001h` |
| CRO (commands to the ECU) | `6A0h` |
| DTO (responses and events) | `6A1h` |
| DAQ messages | `6A2h` (segment lists), `6A3h` (list 30), `6A4h` (list 31) |
| bus | CAN2, 500 kbit/s |
| command processor | `CCP_Dispatch` (`asw/comm/comm_cmd01.c`), task `25h` |

The sequence for each command is:

1. CAN2 receives the CRO. `Can2_CCP_CRO_Received` (`comm_build.c`) copies it to `ccp_cro_cmd` … `ccp_cro_7`.
   It sets the scheduler event 0 (`sched_flags2` bit 0).
2. `Task_Queue_Requests` puts task `25h` (`CCP_Dispatch`) in the low ring.
3. `CCP_Dispatch` runs the command. It writes the response into `ccp_dto_pid` … `ccp_dto_7`.
4. It puts task `26h` (`Can2_CCP_Send_CRM_Task`) in the low ring. This task sends the DTO on `6A1h`.

After KWP `28h` DisableNormalMessageTransmission (`kwp_prog_flags` bit 8), the ECU sends no DTO.

## The commands

Before `CONNECT`, the ECU answers only `CONNECT` and `TEST` with station address `0001h`.

| code | command | resource | note |
|---|---|---|---|
| `01` | CONNECT | — | station `0001h` |
| `02` | SET_MTA | — | MTA0 and MTA1; address extension must be 0 |
| `03` | DNLOAD | see regions | writes 1–5 bytes at MTA0 |
| `04` | UPLOAD | see regions | reads 1–5 bytes at MTA0 |
| `05` | TEST | — | |
| `06` | START_STOP | DAQ | starts or stops one DAQ list |
| `07` | DISCONNECT | — | "end of session" also locks all resources again |
| `08` | START_STOP_ALL | DAQ | |
| `09` | GET_ACTIVE_CAL_PAGE | — | always `0x90000` |
| `0C` | SET_S_STATUS | (CAL for STORE and RESUME) | STORE and RESUME only with the CS2 RAM, see below |
| `0D` | GET_S_STATUS | — | |
| `0E` | BUILD_CHKSUM | see regions | CRC-16, maximum 80h bytes |
| `0F` | SHORT_UP | see regions | reads 1–5 bytes at an address in the command |
| `10` | CLEAR_MEMORY | — | not supported (`36h`) |
| `11` | SELECT_CAL_PAGE | CAL | always accepted |
| `12` | GET_SEED | — | constant seed |
| `13` | UNLOCK | — | accepts all keys |
| `14` | GET_DAQ_SIZE | DAQ | |
| `15` | SET_DAQ_PTR | DAQ | |
| `16` | WRITE_DAQ | DAQ | elements of 1, 2 or 4 bytes, RAM only |
| `17` | EXCHANGE_ID | — | the ID at `0CEC6h` (read it with UPLOAD) |
| `18` | PROGRAM | — | not supported (`36h`) |
| `19` | MOVE | — | not supported (`36h`) |
| `1B` | GET_CCP_VERSION | — | 2.1 |
| `20` | DIAG_SERVICE | — | not supported (`36h`) |
| `21` | ACTION_SERVICE | PGM | services `12h`–`15h`, see below |
| `22` | PROGRAM_6 | — | not supported (`36h`) |
| `23` | DNLOAD_6 | see regions | writes 6 bytes at MTA0 |

Error codes: `30h` unknown command, `31h` command too short, `32h` parameter out of range,
`33h` access denied, `36h` not supported, `22h` (START_STOP before GET_DAQ_SIZE), `11h` (the DAQ list runs).

## Security: seed and key

The ECU has three resources:

| bit | resource | available |
|---|---|---|
| `01h` | CAL (calibration) | only if `bl_selftest` bit 14 is clear |
| `02h` | DAQ | always |
| `40h` | PGM (programming) | always |

`ccp_res_avail` is `43h` (all three) or `02h` (DAQ only).

- **The seed is a constant:** `54454544h` (`CCP_Seed`, `asw/comm/comm_ret.c`).
- **UNLOCK accepts all keys.** `CCP_Key_Ok_Cal`, `CCP_Key_Ok_Daq` and `CCP_Key_Ok_Pgm` do not examine the key.
- If CAL is unlocked, `CCP_Unlock` also sets `ADDRSEL2 = 0904h` (see *Calibration pages*).

The DLL `opengk_seedkey.dll` returns the seed as the key (README, *Seed & key*).

## Memory access and the regions

DNLOAD, UPLOAD, SHORT_UP and BUILD_CHKSUM examine the address with `CCP_Find_Region`
(`asw/comm/comm_ccp_region.c`). Each region has an ID. The ID is a mask of resources.
The access is permitted if one of these resources is unlocked.

**Upload and checksum** (`ccp_regions_0`, `0xA0D1A`):

| addresses | ID | content |
|---|---|---|
| `00CEC6`–`00CF01` | `00h` | the EXCHANGE_ID buffer (no resource needed) |
| `00C000`–`00D7FF` | `43h` | RAM |
| `00E000`–`00E7FF` | `43h` | RAM |
| `00F200`–`00FDFF` | `43h` | RAM |
| `082000`–`087FEF` | `43h` | the external RSW window |
| `090000`–`09FFFF` | `43h` | the calibration |

**Download** (`ccp_regions_1`, `0xA0CF2`):

| addresses | ID | content |
|---|---|---|
| `00CED4`–`00CED7` | `03h` | RAM (4 bytes) |
| `090000`–`09000F` | `03h` | the start of the calibration (EPK) |
| `082000`–`087FFF` | `40h` | the external RSW window (through `RSW_Write` after ACTION_SERVICE `13h`) |
| `090000`–`09FFFF` | `01h` | the calibration |

**UPLOAD and SHORT_UP can read all addresses that are not in a region, without a resource.**
If `CCP_Find_Region` finds no region, it returns 0, and `CCP_Upload` permits the access.
Thus, after `CONNECT`, a tool can read the application flash, the bootloader, page 0
and the RAM outside the listed regions. It needs no `GET_SEED` and no `UNLOCK`.
BUILD_CHKSUM does not have this behaviour: it needs a region.

DNLOAD writes directly to the address.
In the calibration area, this is correct only if the CS2 RAM is mapped there (see below).
Without the RAM, the writes go to the flash chip. The flash chip ignores single writes
that are not part of a command sequence. We did not test this on an ECU.

## DAQ lists

The ECU has six DAQ lists. `ccp_daq_list_ids` (`0xA0FA2`) gives their list numbers.
`ccp_odt_tab` (`0xA0F56`) gives their ODT buffers in RAM:

| list number | index | ODTs | first PID | event | DTO |
|---|---|---|---|---|---|
| 1–4 | 0–3 | 9 each | `00h`, `10h`, `20h`, `30h` | crank segment 0–3 (each one time per 720°) | `6A2h` |
| 30 | 4 | 9 | `60h` | 10 ms, the full list | `6A3h` |
| 31 | 5 | 8 | `70h` | 10 ms, one ODT for each event | `6A4h` |

An ODT has up to 7 bytes. An element has 1, 2 or 4 bytes. `WRITE_DAQ` accepts only addresses
that a DPP can reach (`Resolve_Paged_Addr`): RAM, the calibration below `0x98000` and the constant tables in page 28h.
The firmware ignores the prescaler.

The DAQ tasks (`asw/comm/comm_daq.c`):

| task | code | sends |
|---|---|---|
| `CCP_DAQ_Task_A` | `27h` | the list of the current crank segment (queued by `Queue_Segment_Tasks`) |
| `CCP_DAQ_Task_B` | `28h` | list 30 (10 ms) |
| `CCP_DAQ_Task_C` | `29h` | list 31 (10 ms), one ODT for each call |
| `CCP_DAQ_Task_D` | `2Ah` | the highest pending list, after a DAQ message was sent |

`CCP_DAQ_BuildDTO` (`comm_build.c`) fills the transmit records and gives them to the CAN2 interaction layer.
If no record is free, the ECU sends a DAQ overrun event on `6A1h` (PID `FEh`, the ODT, `"DEAD"`).

`DISCONNECT` with "end of session" stops the running lists and marks them for RESUME (state 3).

## Calibration pages

The A2L declares two pages, both at `0x90000`:

| page | content |
|---|---|
| 1, working page | RAM on chip select CS2 |
| 2, reference page | the calibration flash |

If CAL is unlocked, `CCP_Unlock` sets `ADDRSEL2 = 0904h`.
This register maps CS2 at `0x90000`, size 64 KB. Thus, after this, reads and writes at `0x90000`–`0x9FFFF` go to the CS2 RAM.
`CCP_Init_Working_Page` (`comm_build.c`) copies the flash into the RAM at start-up, if `bl_selftest` bit 14 is clear.

**Retail ECUs do not have the CS2 RAM.** Thus, online calibration needs a modified board.
`SELECT_CAL_PAGE` always gives a positive response. `GET_ACTIVE_CAL_PAGE` always returns `0x90000`.

## SET_S_STATUS: STORE and RESUME

STORE and RESUME operate only if CAL is unlocked.
`CCP_Start` offers CAL only if the start-up RAM test passed:
`ccp_res_avail` is `43h` (CAL, DAQ, PGM), or `02h` (DAQ only) if `bl_selftest` bit 14 is set (no RAM on CS2).
Thus, a retail ECU (no RAM) cannot unlock CAL, and STORE and RESUME have no effect on it.
A development unit with the SRAM on CS2 offers CAL. The simulator shows both: `5wy19` gives `02h`, `5wy19_dev` gives `43h`.

`CCP_Set_S_Status` keeps the request in `ccp_s_status`. If CAL is unlocked, it also does these steps:

- STORE: it sets `ccp_store_pend` (`flags_fd60` bit 7).
- RESUME: it sets `ccp_resume_pend` (`flags_fd60` bit 8) and `ccp_resume`.

At power-down, `CCP_Flash_Store` (`asw/comm/comm_ccp_5.a66`, `asw/exec.a66`) does this:

- **STORE:** it erases the calibration sector at `0x90000`. Then it writes the working page into it, from the CS2 window.
- **RESUME:** it does the same. It also erases the sector at `0x88000` to keep the DAQ set-up there.
  On the production flash (Am29F400BB), `0x88000`–`0x8FFFF` is the bootloader's sector. On a development unit, make sure of the flash map before you use RESUME.
The README section *SET_S_STATUS at power-down* has the same warning.
This behaviour stays as it is until the owner decides (see [findings.md](findings.md) P1).

## ACTION_SERVICE: programming through the RSW

`ACTION_SERVICE` (`21h`) has four services. They need PGM:

| service | does |
|---|---|
| `12h` | examines if the engine is stopped (`Is_Eng_Busy`). If yes, it sets "programming ready" (`ccp_eng_idle`, `flags_fd3a` bit 4). |
| `13h` | after `12h`: DNLOAD to `082000`–`087FFF` now goes through `RSW_Write` (`ccp_rsw_write`, `flags_fd3a` bit 3) |
| `14h` | calls the RSW (reprogramming software) in the external window at `082018h` (`call_to_RSW_from_prog_zone`) |
| `15h` | compares an ID block (`ccp_id_blocks_2`) and gives the result |

The RSW is code in an external EEPROM. The call occurs only if the signature of the RSW matches.
Retail ECUs possibly do not have this EEPROM. We did not examine this.

## Where to find the code

| subject | file |
|---|---|
| commands, security, pages, ACTION_SERVICE | `asw/comm/comm_cmd01.c` |
| seed, keys, `ADDRSEL2` | `asw/comm/comm_ret.c` |
| regions, CRC-16 | `asw/comm/comm_ccp_region.c` |
| DAQ list numbers, address check | `asw/sys/sys_index.c` |
| DAQ tasks | `asw/comm/comm_daq.c` |
| DTO and DAQ transmission, working page | `asw/comm/comm_build.c` |
| STORE and RESUME at power-down | `asw/comm/comm_ccp_5.a66`, `asw/exec.a66` |
| tables (`ccp_regions_*`, `ccp_odt_tab`, `ccp_daq_list_ids`, `ccp_id_blocks*`) | `asw/sys/data_0xa0500.a66`, `inc/tables.inc` |
| A2L CCP block | `inc/a2l.inc`, `a2l/ccp.aml` |
