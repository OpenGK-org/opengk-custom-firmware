# The bootloader

This article describes the bootloader: when it has control, its security levels,
the programming procedure, the flash protection and the memory services.
The start-up decision is also in [architecture.md](architecture.md).
The reset code before it (`cstart`) and the start-up magic words are in [cstart.md](cstart.md).
The KWP engine of the bootloader is in [kwp-dispatcher.md](kwp-dispatcher.md) and [kwp-transports.md](kwp-transports.md).

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.

## Where the bootloader is

| part | address | content |
|---|---|---|
| page 0 | `0x00000`–`0x02085` | vectors, runtime functions, the entry table (`202h`), the KWP service tables (`4E4h`–`61Bh`), the erase tables (`300h`, `318h`), the region tables |
| boot info | `0x03E00`–`0x03FFF` | security bytes, seeds and keys, the boot checksum table, the boot ID |
| main part | `0x88000`–`0x8F4F7` | `cstart`, the KWP stack, the flash driver, the routines (`bsw/*.c`) |
| boot2 | `0x8F4F8`–`0x8FFFF` | the custom extensions of this project (fast K-Line receive, compression, the gates at `8F600h`) |

On the Am29F400BB flash, `0x88000`–`0x8FFFF` is one 32 KB sector.
**Do not erase this sector.** The ECU cannot start or be programmed without it.

## When the bootloader has control

The bootloader has control (`bl_mode_status_flags` bit 5 set) in these conditions:

1. **At reset, if the application is not valid.** `BL_validate_app_launch_or_download` examines three items:
   the program-zone header at `0xA0000` (`4890h 4224h`), the signature at `0x9FFF0` (`2442h 9048h`) and the redundant blocks.
   If one is not correct, the bootloader starts its loop (`BL_download_service_loop`).
2. **After an erase request from the application.** If the application receives `31 00` or `31 01`,
   it calls `Prepare_BL_Entry` (`0xA045E`) and then the loop of the bootloader (page 0 `27Ah`).
   The application does not get control again until the next reset.

In its loop, the bootloader uses only its own KWP tables.
It operates on CAN and on K-Line (see [architecture.md](architecture.md), *The loop of the bootloader*).

## Security levels

`secacc_unlocked_bits` has three bits:

| bit | level | unlock |
|---|---|---|
| 0 | none | always set |
| 1 (`02h`) | "Siemens" | `27 FD` / `27 FE`, or the fuse byte at `0x3FBE` is erased |
| 2 (`04h`) | "Hyundai" | `27 01` / `27 02`, or the fuse byte at `0x3E00` is erased |

`KWP_SecAccess_GrantFromFlashFlags` reads the fuse bytes at each session change.
In this image, both fuse bytes are `00h`. Thus, the levels need a seed and key.

**The seeds and keys are fixed bytes in page 0** (`KWP_BL_SID_27_SecurityAccess`, `bsw/boot_secacc.c`).
The table at `4C8h`–`4D3h` gives their addresses, sub-functions and lengths:

| level | requestSeed | seed | sendKey | key |
|---|---|---|---|---|
| Siemens | `27 FD` | 4 bytes at `0x3F5C`: `OGKS` | `27 FE` | 4 bytes at `0x3F60`: `OGKK` |
| Hyundai | `27 01` | 2 bytes at `0x3E01`: `6A 79` | `27 02` | 2 bytes at `0x3E03`: `D9 D7` |

The ECU sends the same seed each time. The key is a byte-by-byte compare.
This project changed the Siemens seed and key to `OGKS` and `OGKK` (`bsw/boot_info.a66`).

**Penalty.** After two incorrect keys, the ECU refuses `27h` with NRC `37h` for 10 ticks.
It also sets this delay at each start.
The tick is 1 s in the application and 2 s in the bootloader.
Thus, the delay is 10 s in the application and 20 s in the bootloader.

**Fuse routines.** `31 04` and `31 05` (`BL_Routine_ProgramLevelFlag`) write `00h` to the fuse byte at `0x3E00` or `0x3FBE`.
This stops the automatic unlock. They operate only in the default session.
The flash cannot change a `00h` back to `FFh` without a sector erase. Thus, this change is permanent.

## The programming procedure

The usual sequence (for example, the sequence that GKFlasher uses) is:

| step | request | condition | effect |
|---|---|---|---|
| 1 | `10 85` | | programming session |
| 2 | `27 01`, `27 02` | | the Hyundai level |
| 3 | `31 00` (application) or `31 01` (calibration) | Hyundai level, engine stopped | the first response is `78h` (pending). Then the bootloader erases the area. |
| 4 | `34` | bootloader in control, engine stopped | sets the target and the size |
| 5 | `36` … | | writes each block |
| 6 | `37` | | ends the transfer |
| 7 | `31 02` | Hyundai level | examines the CRCs; writes the validity marks |
| 8 | `31 03` | Hyundai level | reads the result bits |
| 9 | `11 01` | | reset |

### Erase (`31 00`, `31 01`)

`BL_Routine_EraseOrInit` (`bsw/boot_routines.c`):

| routine | first | then erases |
|---|---|---|
| `31 00` | writes `0` over the program-zone header at `0xA0000` (the application is then not valid) | the sectors at `0xA0000`, `0xB0000` … `0xF0000` (page 0 table `300h`): **the full application** |
| `31 01` | writes `0` over the signature at `0x9FFF0` | the sector at `0x90000` (table `318h`): **the calibration** |

The first write makes sure that a stopped erase leaves an application that the bootloader does not start.

### Download (`34h`, `36h`, `37h`)

`34h` RequestDownload has the format byte (`80h` or `00h`; the low 5 bits are the bank), a 16-bit address,
a reserved byte (must be 0) and a 24-bit size.
The response gives the maximum block length (the buffer size − 1).

`BL_Flash_ClassifyOpAddrRange` puts the range into a class (`bl_dl_area`, RAM `0C18Dh`):

| class | range | download |
|---|---|---|
| 1 | `0xA0010`–`0xFFFFF` | the application |
| 2 | `0x90000`–`0x9FFEF` | the calibration |
| 3 | `0x3E00`–`0x3FFF` | boot info (no download path uses this class) |
| 0 | `0xA0000`–`0xA000F`, `0x9FFF0`–`0x9FFFF`, all other addresses | **refused** |

A download cannot write the validity marks (header and signature). Only `31 02` writes them.

`36h` TransferData writes one block through `BL_Program_TransferBlock` and the flash driver.
`37h` RequestTransferExit is positive if no data remains.
It examines only the low byte and the high byte of the remaining size.
Thus, if a multiple of 256 bytes remains (for example `000100h`), it also accepts the exit.
The stock bootloader does the same, and we keep it: the final `31 02` check finds an incomplete download.

### Check and validity marks (`31 02`, `31 03`)

`BL_Routine_ComputeChecksum` examines:

- the redundant blocks,
- the CRC results of the boot, program and calibration areas (`crc_status`),
- the signature at `0x9FFF0` and the header at `0xA0000`.

If the CRCs are correct and a mark is missing, it writes the mark:
`2442h 9048h` at `0x9FFF0`, `4890h 4224h` at `0xA0000`.
`31 03` returns the result bits. Bit 7 means "all correct".
After this, the bootloader starts the application at the next reset.

### Flash write protection

The flash driver writes only if the four "arm" bytes (`flash_key_0` … `flash_key_3`) have the values
`53h` or `65h`, `ACh`, `CAh`, `35h`. Each step of a service sets one byte after its check.
Each service clears the four bytes at its end.
Thus, a jump into the middle of the code cannot write the flash.

The driver code runs from RAM at `0xC000` (`BL_FlashDriver_RamCode_*`), because the CPU cannot read the flash while it writes.

## Memory services

### ReadMemoryByAddress (`23h`)

The request gives an address and a length. `BL_Check_Address_Range_Access` examines the range with a region table.
Each region has a mask of the levels that it permits (`01h` = always).

In the application (table `0xA2882`, 12 regions):

| range | levels |
|---|---|
| `0x0000`–`0x3FFF` (page 0) | Siemens |
| `0x4000`–`0x7FFF` | Siemens or Hyundai |
| `0x8000`–`0xBFFF` | Siemens |
| RAM `0xC000`–`0xCA07`, `0xCA3E`–`0xD7FF`, `0xE000`–`0xE7FF`, `0xF488`–`0xFDFF` | **no level needed** |
| RAM `0xCA08`–`0xCA3D` | Hyundai |
| RAM `0xE800`–`0xF487` | Siemens |
| `0xFE00`–`0x8FFFF` (SFRs, bootloader) | Siemens |
| `0x90000`–`0x9000E` (EPK) | no level needed |
| `0x9000F`–`0xFFFFF` (calibration, application) | Siemens or Hyundai |

In the bootloader (page 0 table `490h`, 5 regions), the calibration and the application need the Siemens level.

This project sends `23h` through the custom ReadGate (`0x8F600`).
It adds the optional compressed read (README, *Optional compressed KWP transfers*).
A request without the compression marker uses the original handler.

### WriteMemoryByAddress (`3Dh`) and the MTOS loader (`31 FA`)

`3Dh` writes only to RAM `0xC000`–`0xC1FF` (512 bytes), with the Siemens level.
A tool writes a loader program (MTOS) there.

`31 FA` (`BL_Routine_VerifyAndRunMTOS`, Siemens level) examines the loader and starts it:

1. The header at `0xC00C` must agree with the reference in page 0 at `0x3FE8` (6 bytes) and contain `"MT"`.
2. A CRC-16 over the range that `0xC004`–`0xC008` gives must agree with the value at `0xC000`.
3. Then it calls the entry point at `0xC014`. The loader runs until it returns.

GKFlasher's MTOS mode uses this path for fast reads (README, *K-Line performance*).

### WriteDataByLocalId (`3Bh`)

Only in the bootloader, with the Hyundai level, in session `85h`. Six fixed records:

| ID | address | bytes |
|---|---|---|
| `8A` | `0x97FE2` | 10 |
| `8B` | `0x97FEC` | 4 |
| `90` | `0xA008C` | 17 |
| `98` | `0xA00A9` | 10 |
| `99` | `0xA00B3` | 4 |
| `FA` | `0x03E01` | 4: **the Hyundai seed and key** |

These are flash writes. A flash bit can change from 1 to 0 only.
Thus, each record can be written correctly only one time after an erase.

## Where to find the code

| subject | file |
|---|---|
| start-up, RAM tests, the loop ([cstart.md](cstart.md)) | `bsw/bootloader.a66` |
| validity checks | `bsw/boot_appcheck.c` |
| SecurityAccess, penalty | `bsw/boot_secacc.c` |
| 31h routines (erase, check, fuses, MTOS) | `bsw/boot_routines.c`, `bsw/boot_kwp_progb.c` |
| 34h, 36h, 3Bh | `bsw/boot_kwp_dl.c` |
| 37h, flash driver, address classes | `bsw/boot_flash.c` |
| 1Ah, 23h, 3Dh, range check | `bsw/boot_kwp_mem.c` |
| CRC | `bsw/boot_crc.c` |
| seeds, keys, fuse bytes, IDs | `bsw/boot_info.a66` |
| vectors, tables | `bsw/boot_low.a66` |
| custom extensions (boot2) | `custom/kwp_program_rx.a66`, `custom/kwp_compression.a66` |
