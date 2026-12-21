# NVM and adaptations

This article describes where the ECU keeps its learned values and counters between drives,
how it writes them at power-down, and which module owns which data.

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.

## The NVM is in the flash

The ECU has no EEPROM. It keeps its NVM data in two 8 KB sectors of the boot flash:
`0x4000`–`0x5FFF` and `0x6000`–`0x7FFF`.
Each sector has four blocks of 2 KB. Each save writes a **new** block. Thus, the flash wears less.

A block (`asw/comm/comm_nvm.a66`):

| offset | content |
|---|---|
| +0 | sequence number (32 bits) |
| +4 | the software version (10 bytes from `0xA005C`) |
| +10h | the data of the modules |
| +7F2h | a marker |
| +7F6h | the length of the data |
| +7F8h | the complement of the sequence number |
| +7FEh | the CRC of the block (`nvm_crc16`) |

## Start-up: read

`NVM_Open` (called by `Calc_TRT_Word` in `asw/diag/diag_trt.c` at start) finds the newest valid block (`NVM_Find_Newest`, `comm_scan.a66`).
It keeps the address of its data in `nvm_cur_off` / `nvm_cur_pag`. Then each module restores its data.

`lv_ecu_stat` gives the result:

| bit | meaning |
|---|---|
| 0 | a valid block was found |
| 1 | a block with a newer sequence number was seen |
| 2 | the version of the block is not the version of this software |

Each module examines the CRC of its own part (`nvm_crc16` over its bytes) and its limits.
If the CRC is not correct or bit 2 is set, the module uses its default values.

## Power-down: write

At ignition off, the main relay keeps the ECU on (power latch, `asw/pwl.c`).
`Power_Latch_End` (`asw/sys/sys_stack.a66`) then does these steps:

1. It resets the adaptations that the calibration asks for (`c_clr_ad_*`, `c_clr_fmy` for the fault memory).
2. It stops all outputs (`Stop_All_Outputs`).
3. It writes the NVM (`NVM_Write_Block`).

`NVM_Write_Block` takes the next blank block of the current sector.
If the sector is full, it takes the other sector, and erases it first if necessary.
The ECU does not erase the old sector after the first write in the new sector.
It erases the old sector at the next save (the second block of the new sector).
Thus, after a sector change, both sectors hold valid blocks for one drive cycle.
The newest block has the highest sequence number.
All writes go through the flash write of the bootloader (`NVM_Flash_Write`).
A write failure sets `lv_ecu_stat` bit 3.

`Calc_ECU_Diag_SF_2` (`asw/diag/diag_nvm.c`) calls the save function of each module in sequence.

## What is in the NVM

Offsets from `nvm_blk_off` (the data area of the current block). Each part has its own CRC after its data.

| offset | content | module |
|---|---|---|
| `000h`–`004h` | the run time (`trt_word`, three copies) | `diag_nvm.c` |
| `006h` | a 32-bit counter | `diag_nvm.c` |
| `00Ah` | the serial number | `diag_nvm.c` |
| `00Eh`–`0FEh` | the four knock adaptation maps and the global knock retard | `knk/knk_iga_2.c` |
| `1B0h` | the throttle idle position (`tps_ad_mmv_is`) | `tps/tps_mmv.c` |
| `1B4h`–`1BFh` | the lambda adaptation (offset, factor), catalyst byte, lambda delay, fuel system counters, cold-start counter | `bank/bank_s1b4.c` |
| `1C2h`–`1CCh` | OBD times and distances (since clear, with MIL on) | `comm/comm_obd.c` |
| `200h`–`20Eh` | the in-use counters of the EVAP diagnosis | `evap/evap_s200.c` |
| `56Ah` | bytes of `diag_nvm.c` | `diag_nvm.c` |
| `578h` | the catalyst-damage misfire flag | `mis/mis_b4.c` |
| `582h`–`5A8h` | the cam reference and edge positions | `cam/cam_nvmy.c` |
| `5AAh`, `5AEh` | the transmission coding (TCU, automatic) | `tcu/tcu_s5aa.c` |
| `5B2h`–`5C4h` | the idle torque adaptation | `is/is_s5b2.c` |
| `5D2h`–`5D6h` | the knock sensor gains | `knk/knk_maps.c` |
| `632h`–`638h` | the MAF trim | `maf/maf_trim.c` |
| `63Ah`–`63Ch` | the CCP RESUME request and its retry count | `comm/comm_s63a.c` |

Other `asw/diag/diag_s*.c` files hold more parts (their file name gives the offset, for example `diag_s1a4.c` at `1A4h`).

## Adaptations: reset

| method | effect |
|---|---|
| OBD mode 04, KWP `14h` | the fault memory and the readiness (see [obd-services.md](obd-services.md)). It calls the reset function of each DTC. We did not examine if one of these functions resets an adaptation. |
| calibration bytes `c_clr_ad_all`, `c_clr_ad_maf`, `c_clr_ad_lam`, `c_clr_ad_knk`, `c_clr_ad_ivvt`, … | the adaptation is reset at the next power-down |
| a new software version | the block has another version (`lv_ecu_stat` bit 2). Modules that examine this bit use their default values (for example `comm_s63a.c`). |

## Where to find the code

| subject | file |
|---|---|
| blocks, write, sectors | `asw/comm/comm_nvm.a66` |
| search for the newest block | `asw/comm/comm_scan.a66` |
| CRC | `asw/comm/comm_crc.c` (`nvm_crc16`) |
| save sequence, run time, serial | `asw/diag/diag_nvm.c`, `asw/diag/diag_trt.c` |
| power-down | `asw/sys/sys_stack.a66`, `asw/pwl.c` |
| read and write helpers for C | `inc/nvm.h` |
