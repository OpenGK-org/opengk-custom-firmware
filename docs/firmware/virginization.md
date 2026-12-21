# ECU virginization

This article tells you how to make a used ECU "virgin": as it was before it went into a vehicle.
A virgin ECU has no immobiliser data, no adaptations, no coding that it learnt from the vehicle and an empty fault memory.
Use this before you install the ECU in another vehicle, or before you use it on a bench.

The article gives the data that the ECU keeps from a vehicle, the methods that reset it, and a full procedure.
The NVM format is in [nvm-and-adaptations.md](nvm-and-adaptations.md).
The immobiliser details (the states, the key learning, the vehicle secret) are in [immobilizer.md](immobilizer.md).

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.
> **We did not test the procedures in this article on an ECU.**

## Summary

| method | what it resets | what it does not reset | equipment |
|---|---|---|---|
| [a new software version](#method-1-a-new-software-version) | all adaptations, the coding, the fault memory and its history, the OBD data | the immobiliser, the run time, the OBD in-use counters, the VIN | the usual programming tool |
| [KWP services](#method-2-kwp-services) | one group at a time | the MAF trim, the OBD counters, the A/C coding, the history, the immobiliser (only with its secret) | a tester |
| [battery disconnect](#method-3-battery-disconnect) | most adaptations, the fault memory | the coding, the history, the MAF trim, the immobiliser | none |
| [calibration switches](#method-4-calibration-switches) | the adaptations that you select, at each power-down | the coding, the immobiliser | the usual programming tool |
| [NVM erase](#method-5-erase-the-nvm) | **all** NVM data, the immobiliser included | the VIN | a flash programmer |

For a full virgin ECU, use [the full procedure](#full-procedure).

## What the ECU keeps from a vehicle

All of these items are in the NVM (the boot flash `0x4000`–`0x7FFF`), except the VIN.
The offsets are from the data area of the NVM block.

| item | NVM offset | module | resets with a new version |
|---|---|---|---|
| **immobiliser**: keys, vehicle secret, PIN, state | `102h`, `138h`, `16Eh` (three copies) | `imob/imob_bw.c` | **no** |
| run time (`trt_word`) | `000h`–`004h` | `diag/diag_trt.c` | no |
| NVM save counter | `006h` | `diag/diag_nvm.c` | no |
| serial number | `00Ah` | `diag/diag_nvm.c` | written again from the software |
| **knock adaptation**, global knock retard | `00Eh`–`0FEh` | `knk/knk_iga_2.c` | yes |
| altitude MAF factor | `1A4h` | `diag/diag_s1a4.c` | yes |
| altitude adaptation (`amp_ad`) | `1A8h` | `diag/diag_s1a8.c` | yes |
| **throttle idle position** | `1B0h` | `tps/tps_mmv.c` | yes |
| **lambda adaptation**, cold-start counter | `1B4h`–`1BFh` | `bank/bank_s1b4.c` | yes |
| OBD times and distances | `1C2h`–`1CCh` | `comm/comm_obd.c` | yes |
| misfire counters | `1CEh` | `diag/diag_s1ce.c` | yes |
| **purge adaptation** | `1FAh` | `mem/mem_cppwm.c` | yes |
| EVAP in-use counters | `200h` | `evap/evap_s200.c` | yes |
| **fault memory** | `210h`–`3D9h` | `fmy.c` | yes |
| **fault memory history** (10 records) | `3DAh`–`471h` | `diag/diag_s3da.c` | yes |
| backup of the adaptations | `474h`–`4A3h` | `backup.c` | yes |
| roughness threshold adaptation | `4AAh` | `diag/diag_s4aa.c` | yes |
| freeze frames, readiness | `4C2h`–`569h` | `diag/diag_s4c2.c` | yes |
| catalyst and misfire sums | `56Eh`, `574h` | `diag/diag_s56e.c` | yes |
| catalyst-damage misfire flag | `578h` | `mis/mis_b4.c` | yes |
| roughness adaptation memories | `57Ch` | `mem/mem_s57c.c` | yes |
| **cam adaptation** | `582h`–`5A8h` | `cam/cam_nvmy.c` | yes |
| **TCS coding** (`conf_tcs_seen`) | `5AAh` | `tcu/tcu_s5aa.c` | yes |
| **TCU coding** (`lv_conf_tcu_can`, `lv_at`) | `5AEh` | `tcu/tcu_s5aa.c` | yes |
| **idle torque adaptation** | `5B2h` | `is/is_s5b2.c` | yes |
| distance with the MIL on | `5C6h` | `diag/diag_s5c6.c` | yes |
| knock sensor gains | `5D2h` | `knk/knk_iga.c` | yes |
| ignition efficiency (standard conditions) | `5D8h` | `stnd.c` | yes |
| OBD in-use counters (19 monitors) | `5DCh`–`62Dh` | `sys/sys_inhibit.c` | no (it examines another flag) |
| oil and coolant stop temperatures | `62Eh`, `62Fh` | `toil/toil_s62e.c`, `diag/diag_s62eb.c` | yes |
| **MAF trim** | `632h`–`638h` | `maf/maf_trim.c` | yes |
| CCP RESUME request | `63Ah` | `comm/comm_s63a.c` | yes |
| idle CO trim (engines without lambda) | `63Eh` | `co.c` | yes |
| **A/C coding** (`conf_ac_nvm`) | `640h` | `tooth/tooth_ac.c` | yes (to "A/C fitted") |
| **vehicle speed source** (`conf_vs`) | `641h` | `tps/tps_vs.c` | yes (to "learn") |
| MWSS maximum voltage difference | `642h` | `mwss/mwss_vdif.c` | yes |
| ambient temperature | `643h` | `tam.c` | yes |
| **VIN** | not in the NVM: page 0 `0x3E1D`, 17 bytes | `sys/sys_vin.c` | no |

### The coding that the ECU learns

The ECU finds these items itself. After a reset, it finds them again in the new vehicle.

| item | after a reset | how the ECU learns it |
|---|---|---|
| TCU (`lv_conf_tcu_can`, `lv_at`) | manual gearbox | a TCU frame (`43Fh`) on CAN after the start (see [can-bus.md](can-bus.md)) |
| TCS (`conf_tcs_seen`) | no TCS | a TCS frame (`153h`) on CAN after the start |
| A/C (`conf_ac_nvm`, `lv_conf_acc`) | **A/C fitted** | stays fitted. No code clears it. Only the value `00h` in the NVM means "no A/C". |
| vehicle speed source (`conf_vs`) | 3: learn | it learns the input from the signals (see [vehicle-inputs.md](vehicle-inputs.md)) |

**Note:** The ECU never clears the TCU or the TCS coding itself.
If the old vehicle had an automatic gearbox and the new vehicle has a manual gearbox, you must reset the coding.

## Method 1: a new software version

Each NVM block contains the software version of the application (10 bytes from `0xA005C`).
At start-up, `NVM_Open` (`asw/comm/comm_nvm.a66`) compares them with the version of the software in the flash.
If they are different, it sets `lv_ecu_stat` bit 2.
`NVM_Restore_s00c` (`asw/diag/diag_trt.c`) also sets bit 2 if the serial number in the NVM is not the serial number of the software.

When bit 2 is set, each module that examines it uses its default values (see the table above).
At the next power-down, the ECU writes a new block with the new version. Thus, this reset occurs one time only.

The version comes from `firmware/ids.txt` (the field `asw`). `tools/build.py` writes it into the image.

1. Change the field `asw` in `firmware/ids.txt`, for example from `OGA0.1.1` to `OGA0.1.2`.
2. Build the image.
3. Program the application with the usual procedure (see [bootloader.md](bootloader.md)).
   A calibration download alone does not change the version, because the version is in the application.
4. Turn the ignition on. The ECU uses the default values.
5. Turn the ignition off. Wait until the main relay opens. The ECU writes the NVM during this time.

**This method does not reset the immobiliser.** If the ECU had keys, it keeps them.

## Method 2: KWP services

Use these services if you want to reset one group only.
`30h` needs session `90h` on CAN, or session `81h` on K-Line (see [kwp-dispatcher.md](kwp-dispatcher.md)).

| request | what it resets | conditions |
|---|---|---|
| `30 50 04` | all adaptation groups below (`51`–`55`, `59`–`5C`) | ignition on, idle (`lv_cdn_diag_maf_dif_ch_int` bit 11) |
| `30 51 04` | altitude adaptation, altitude MAF factor | idle |
| `30 52 04` | knock adaptation, ignition efficiency | idle or closed loop |
| `30 53 04` | throttle idle position | idle |
| `30 54 04` | lambda adaptation | idle or closed loop, lambda fitted |
| `30 55 04` | idle torque adaptation | idle, closed loop or part load |
| `30 59 04` | ignition roughness memory | idle |
| `30 5A 04` | purge adaptation | idle |
| `30 5B 04` | roughness threshold adaptation | idle, misfire detection configured |
| `30 5C 04` | cam reference edges | idle |
| `30 40 08 00` | TCU coding | ignition on |
| `30 41 08 00` | TCS coding | ignition on |
| `30 42 08 00` | vehicle speed source (to "learn") | ignition on, `c_conf_vs` not 0 |
| `14` (KWP) or mode `04` (OBD) | fault memory, freeze frames, readiness | see [obd-services.md](obd-services.md) |
| `31 1A`, `31 20 01` | immobiliser: neutral state (not virgin) | the vehicle secret (see [immobilizer.md](immobilizer.md)) |

We did not examine if "idle" needs the engine to run.

No KWP service resets the MAF trim, the OBD times and counters, the A/C coding, the run time or the fault memory history.
The history (`3DAh`) is a second copy of the last 10 DTCs. Only its start-up check (`NVM_Restore_s3da`) clears it.
Thus, we think that `14h` does not clear it.

## Method 3: battery disconnect

The pin P3.3 (MEMPWR MON, see [io-map.md](io-map.md)) monitors the permanent supply of the ECU.
At start-up, `lv_vb_off` gets its state (`asw/diag/diag_trt.c`).
If `c_conf_nvmy_rst` is `1` (this calibration: `1`), the ECU sets `lv_vb_off_act`. Then:

- The ECU clears the fault memory (`DTC_Clear_FaultMemory`).
- Each module in the table below uses its default values.

The calibration byte `c_conf_ad_rst` (this calibration: `2`) selects the adaptations:

| item | `c_conf_ad_rst` = 0 | 1 | 2 |
|---|---|---|---|
| altitude MAF factor, catalyst and misfire sums, coolant start values, freeze frames and readiness, ambient temperature, knock sensor gains | reset | reset | reset |
| knock, altitude, throttle idle, idle torque, cam, purge, roughness memories, ignition efficiency, oil stop temperature | kept | reset | reset |
| lambda adaptation | kept | the cold-start counter only (`Reset_ctr_cold_st_b96`) | the full adaptation (`Lam_Adapt_Init_NVM`) |
| coolant stop temperature, roughness threshold adaptation | kept | reset | kept |

The battery disconnect does not reset the coding, the MAF trim, the OBD times and counters, the history or the immobiliser.

## Method 4: calibration switches

At each power-down, `Power_Latch_End` (`asw/sys/sys_stack.a66`) resets the adaptations that the calibration selects,
before it writes the NVM.

| byte | address | resets |
|---|---|---|
| `c_clr_ad_all` | `0x90139` | all groups below |
| `c_clr_ad_maf` | `0x90140` | altitude adaptation, altitude MAF factor |
| `c_clr_ad_knk` | `0x9013E` | knock adaptation |
| `c_clr_ad_tps` | `0x90144` | throttle idle position |
| `c_clr_ad_isa` | `0x9013C` | idle torque adaptation |
| `c_clr_ad_lam` | `0x9013F` | lambda adaptation |
| `c_clr_ad_ivvt` | `0x9013D` | cam reference edges |
| `c_clr_ad_mis` | `0x90141` | roughness threshold adaptation (if misfire detection is configured) |
| `c_clr_ad_ch` | `0x9013A` | ignition roughness memory |
| `c_clr_ad_cps` | `0x9013B` | purge adaptation |
| `c_clr_ad_tco_stop`, `c_clr_ad_toil_stop` | `0x90142`, `0x90143` | the stop temperatures |
| `c_clr_fmy` | `0x90145` | the fault memory |
| `c_clr_fmy_backup` | `0x90146` | the history (at each start, `NVM_Restore_s3da`) |

A value that is not `0` selects the item. In this calibration, all of them are `0`.

**CAUTION:** The switches operate at **each** power-down. The ECU then cannot keep its adaptations.
Set them for one drive cycle only. Then program the calibration again with the switches at `0`.

## Method 5: erase the NVM

This is the only method that also erases the immobiliser data.

**WARNING:** Do not erase or write the sector `0x0000`–`0x3FFF` or `0x8000`–`0xFFFF`.
They contain the vectors, the bootloader and the VIN. If you erase them, the ECU cannot start or be programmed.

**CAUTION:** The bootloader download (`34h`, `36h`) refuses addresses `0x4000`–`0x7FFF`.
You need a flash programmer on the board, or your own loader program in RAM (`3Dh` and `31 FA`, see [bootloader.md](bootloader.md)).
This project has no such loader.

### Erase the two NVM sectors

1. Read the full flash and keep a copy.
2. Erase the sectors `0x4000`–`0x5FFF` and `0x6000`–`0x7FFF`.
3. Turn the ignition on.

The ECU finds no valid NVM block (`lv_ecu_stat` bit 0 clear). `nvm_cur_off` and `nvm_cur_pag` stay `0`.
Thus, the modules read page 0 (the vectors) in place of a block. Then:

- The immobiliser data goes to the virgin state (`reset()` in `asw/imob/imob_bw.c`), because bit 0 is clear.
- The serial number check fails, and `lv_ecu_stat` bit 2 is set: all modules that examine it use their default values.
- The other checks also fail on the page 0 bytes. With the image of this project, the run time and the OBD in-use counters go to `0`.
- The save counter starts again at `0`.

The ECU is then as a new ECU, except the VIN.

### Erase only the immobiliser data

Use this together with method 1 if you want to keep the run time.

1. Read the full flash and keep a copy.
2. Find the newest valid block: the highest sequence number (+0), its complement at +`7F8h`, and a correct CRC (see [nvm-and-adaptations.md](nvm-and-adaptations.md)).
3. Write `FFh` into the three copies of the immobiliser data: block + `112h`, + `148h`, + `17Eh`, 36h bytes each.
4. Calculate the CRC again and write it at +`7FEh`:
   `nvm_crc16` (`asw/comm/comm_crc.c`), reflected CRC-16, polynomial `A001h`, start value `000Fh`,
   over the first *length* bytes of the block (the length is the word at +`7F6h`).
5. Write the sector back.

If the CRC is not correct, the ECU uses an older block. The older block can have the old keys.
If the three copies of one byte are all different, the immobiliser goes into state 0 and the engine does not start
(see [immobilizer.md](immobilizer.md#key-data-that-is-not-valid)). Always write all three copies.

## The immobiliser

Two items control the immobiliser (see [immobilizer.md](immobilizer.md#is-the-immobiliser-on)):

- the calibration byte `c_conf_imob` (`0x9014E`): `00h` = immobiliser, `01h` = no immobiliser (this calibration: `01h`),
- the signature of the key data in the NVM: `ACh` switches the immobiliser on, also if `c_conf_imob` is `01h`.

The signature is `ACh` after the ECU read a key one time. Thus, on a used ECU, `c_conf_imob` = `01h` is not sufficient.

To switch the immobiliser off completely:

1. Set `c_conf_imob` to `01h` in the calibration.
2. Erase the immobiliser data (method 5).

After this, the ECU does not talk to the SMARTRA, and the engine starts with all keys.
At each power-down, the ECU does not write the immobiliser data, because the immobiliser is off. Thus, it stays off.

To use the immobiliser in the new vehicle, set `c_conf_imob` to `00h` and learn the keys (see [immobilizer.md](immobilizer.md#procedure-learn-keys)).
If you know the secret of the old ECU, you can also neutralize the ECU with KWP and learn new keys, without a flash programmer.

**CAUTION:** Do not neutralize an ECU (`31 20 01`) and then set `c_conf_imob` to `01h`.
The signature stays `ACh`, the immobiliser stays on, and the neutral state does not start the engine.

## The VIN

The VIN is in page 0 at `0x3E1D` (17 bytes), in the boot info area (see [vehicle-inputs.md](vehicle-inputs.md#vin)).
`3B 90` writes it one time. The flash cannot change a written bit back to `1` without a sector erase.
That sector also contains the vectors and the bootloader. Thus, no method in this article erases the VIN.

To remove the VIN, you must use a flash programmer: read the sector `0x0000`–`0x3FFF`, set the 17 bytes to `FFh`, erase the sector and write it back.
**If this write fails, the ECU cannot start.** Do it only if the new vehicle needs it.

## Full procedure

This procedure makes a used ECU virgin. It keeps the VIN.

1. Read the full flash with a flash programmer and keep a copy.
2. In the calibration, set `c_conf_imob`:
   `01h` if the new vehicle has no immobiliser, `00h` if you will learn keys.
3. Erase the two NVM sectors `0x4000`–`0x7FFF` (method 5).
4. Program the calibration (and the application, if necessary).
5. Turn the ignition on. Do not start the engine. Make sure that the fault memory is empty.
6. Turn the ignition off. Wait until the main relay opens.
7. Install the ECU in the new vehicle. On the first drive, the ECU learns the TCU, TCS and vehicle speed coding, and the adaptations start again.
8. If the new vehicle has no A/C, the ECU still assumes an A/C. We do not know a procedure to change this, other than an NVM edit (`640h` = `00h`).

If you have no flash programmer, you can do most of this without one:

1. Use method 1 (a new software version). This resets all items except the immobiliser, the run time, the OBD in-use counters and the VIN.
2. If the ECU had keys, neutralize it with the vehicle secret and learn the new keys (see [immobilizer.md](immobilizer.md#procedure-neutralize-with-kwp)).
   Without the secret, you cannot remove the immobiliser data without a flash programmer.

## Where to find the code

| subject | file |
|---|---|
| the NVM blocks, the version compare (`lv_ecu_stat` bit 2) | `asw/comm/comm_nvm.a66`, `asw/comm/comm_scan.a66` |
| the start-up sequence, the serial check, the battery disconnect | `asw/diag/diag_trt.c` |
| the save sequence | `asw/diag/diag_nvm.c` |
| the calibration switches at power-down | `asw/sys/sys_stack.a66` |
| the KWP adaptation resets | `asw/comm/comm_adapt_reset.c` |
| the KWP coding resets | `asw/comm/comm_io_ctl.c`, `asw/tcu/tcu_s5aa.c` |
| the A/C coding | `asw/tooth/tooth_ac.c` |
| the immobiliser data | `asw/imob/imob_bw.c`, `asw/imob/imob_smartra_4.c` |
| the VIN | `asw/sys/sys_vin.c` |
