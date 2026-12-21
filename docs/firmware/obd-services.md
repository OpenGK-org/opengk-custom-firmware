# OBD services (SAE J1979 / ISO 15031-5)

This article describes the OBD-II services of the ECU: modes 01–09,
and the KWP services that read and clear the fault memory.
The fault memory itself (how a DTC is set and debounced) is in `dtc-manager.md`.

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.

The PIDs and the mode 09 info types have names in `firmware/inc/obd_ids.inc`, with the value in the name:
`OBD_PID_0x0C_ENGINE_RPM`, `OBD_INFOTYPE_0x02_VIN`, and for mode 06 the monitor IDs (`OBD_MID_0xA2_MISFIRE_CYL_1`) and the test IDs (`OBD_TID_0x0C_MISFIRE_COUNT`).
C includes `obd_ids.h`, which the build makes from it.
The modes are SIDs: `KWP_SID_0x01_OBD_CURRENT_DATA` … (`kwp_ids.inc`).

## Where the OBD services operate

The OBD modes are KWP services with the SIDs `01h`–`09h`.
The KWP dispatcher sends them to the application handlers ([kwp-dispatcher.md](kwp-dispatcher.md)).

| transport | sessions that permit OBD | note |
|---|---|---|
| CAN (`7DFh` functional, `7E0h` physical) | `81h` (default) and `90h` | the usual OBD access |
| K-Line | none | all permission bytes are 0: the ECU answers `7F xx 80` (tested in the simulator) |

The OBD services operate only if `conf_fmy_obd` (`flags_fd8e` bit 4) is set (the OBD variant).
If this bit is clear, each handler returns `FFh`, and the ECU sends no response.

**No response for unsupported items.** OBD does not use negative responses for an unsupported PID.
A handler starts with `kwp_nrc = 7Fh`. Each supported PID in the request sets `kwp_nrc = 0`.
If no PID in the request is supported, the handler sets `kwp_comms_flags` bit 10.
The ECU then sends no response.

A request can contain up to 6 PIDs (modes 01, 06, 09) or 3 PID/frame pairs (mode 02).
The response contains only the supported ones.

## Mode 01: current data

`KWP_OBD_Mode01_02` calls `KWP_OBD_Svc01_ReadPID` (`asw/comm/comm_m01.c`) for each PID.

| PID | content | function |
|---|---|---|
| `00` | supported PIDs 01–20 | `OBD_M01_PID00_SupportedPID_01_20` |
| `01` | monitor status since DTCs cleared, MIL | `…PID01_MonitorStatus_SinceClear` |
| `03` | fuel system status | |
| `04` | calculated load | |
| `05` | coolant temperature | |
| `06`, `07` | short and long term fuel trim, bank 1 | |
| `0C` | engine speed | |
| `0D` | vehicle speed | |
| `0E` | timing advance | |
| `0F` | intake air temperature | |
| `10` | MAF air flow | |
| `11` | throttle position | |
| `13` | O2 sensors present | |
| `14`, `15` | O2 sensor B1S1 (with trim), B1S2 | |
| `1C` | OBD standard | |
| `1F` | run time since start | |
| `20` | supported PIDs 21–40 | |
| `21` | distance with MIL on | |
| `2E` | commanded purge | only with canister purge (`conf_cp`) |
| `2F` | fuel level | only with the EVAP diagnosis (`conf_diagcp`) |
| `30` | warm-ups since DTCs cleared | |
| `31` | distance since DTCs cleared | |
| `32` | EVAP vapour pressure | only with the EVAP diagnosis |
| `33` | barometric pressure | |
| `3C` | catalyst temperature B1S1 | |
| `3E` | catalyst temperature B1S2 | |
| `40` | supported PIDs 41–60 | |
| `41` | monitor status this drive cycle | |
| `42` | control module voltage | |
| `43` | absolute load | |
| `44` | commanded equivalence ratio | |
| `45` | relative throttle position | |
| `46` | ambient air temperature | |
| `4D` | time with MIL on | |
| `4E` | time since DTCs cleared | |

Some items change with the variant:

- If `conf_lam_fitted` (`flags_fd8e` bit 0) is clear, PIDs `03`, `06`, `07`, `14` are not supported (the masks change: `B8 1F A0 13` instead of `BE 1F B8 13`).
- `0B` (intake MAP), `18` and `19` (bank 2 O2 sensors) have handlers, but they always answer "not supported".

The scaling functions are in `asw/comm/comm_scale.c` (`OBD_Scale_RPM`, `OBD_Scale_Temp`, `OBD_Scale_FuelTrim`, `OBD_Scale_FuelSys`).

## Mode 02: freeze frame

Mode 02 uses the same handler as mode 01 (`KWP_OBD_Mode01_02`).
The request has pairs of PID and frame number.
`KWP_ReadRecord_Fmt2` (`asw/comm/comm_records.c`) answers from the stored freeze frame.
There is only frame 0. It exists only if `obd_sf` bit 4 is set.

The frame contains the DTC that caused it (PID `02`) and these PIDs:
`0C`, `0D`, `04`, `05`, `03`, `06`, `07`, `0E`, `0F`, `10`, `11`.

## Modes 03 and 07: DTCs

`KWP_OBD_Mode03_07` calls `KWP_ReadRecord_Single`:

- mode 03: the confirmed emission-related DTCs,
- mode 07: the pending DTCs.

The response is the number of DTCs, then the 2-byte code of each DTC.

## Mode 04: clear diagnostic information

`KWP_OBD_Mode04` calls `KWP_OBD_ClearDiagInfo`. This function does these steps:

1. It examines the conditions: ignition on (`lv_ecu_stat` bit 9) and engine stopped
   (`lv_cdn_diag_maf_dif_ch_int` bit 11). If a condition is not satisfied, the response is NRC `22h`.
2. It calls `DTC_Clear_FaultMemory` (`asw/dtc/dtc_adaptive.c`). This function clears:
   - the full fault memory and the freeze frames,
   - the state of each DTC (through the reset function of each DTC table entry),
   - the readiness (`Reset_OBD_Readiness_Group`), the OBD status, the IUMPR monitor states.
   It also keeps the run time of the clear (`trt_word_dtc_clr`).

KWP `14h` ClearDiagnosticInformation (group `0000h` or `FF00h`, `KWP_SID14_ClearGroup`) calls the same function.
The ECU also calls it at power-down if `c_clr_fmy` is 1, and at start-up if `lv_pl` bit 12 is set.

## Mode 06: test results

`KWP_OBD_Mode06_09` calls `KWP_OBD_Svc06_ReadMonitor` (`asw/comm/comm_m01_2.c`).

| test ID | monitor |
|---|---|
| `00`, `20`, … `A0` | supported test IDs |
| `01`, `02` | O2 sensors and catalyst |
| `21` | catalyst |
| `39`–`3D` | EVAP system |
| `41`, `42` | O2 sensor heaters |
| `81` | fuel system |
| `A1`–`A5` | misfire counts |

Each test result has 9 bytes: test ID, unit and scaling ID, value, minimum, maximum (big-endian words).
If a monitor is not ready since the clear and has not completed in this drive cycle, all values are 0.

## Mode 09: vehicle information

`KWP_OBD_Mode06_09` calls `KWP_OBD_Svc09_VehicleInfo` (`asw/comm/comm_scale.c`).

| info type | content | source |
|---|---|---|
| `00` | supported info types | |
| `02` | VIN | the calibration, or page 0 at `3E1Dh` (if `c_conf_kwp_io_vin` is not 0, which sets `lv_maf_trim` bit 0) |
| `04` | calibration ID | `0x9004C` (`ids.txt`, `chassis`) |
| `06` | calibration verification number | `cvn_cal` |
| `08` | in-use performance counters (IUMPR) | made in RAM at `0C4D0h` |

For type `08`, `OBD_Mode09_Build_IUMPR` (`asw/rbm/rbm_tmp.c`) makes a 32-byte record:
the OBD condition counter, the ignition cycle counter, then four monitor groups (numerator and denominator).

## KWP services for the fault memory

These are manufacturer services (ISO 14230), not OBD. A dealer tester uses them.

| SID | service | content |
|---|---|---|
| `12h` | ReadFreezeFrameData | the freeze frame (record 0, or `FFh` for all) |
| `14h` | ClearDiagnosticInformation | group `0000h` or `FF00h`: the same clear as mode 04 |
| `17h` | ReadStatusOfDTC | the status of one DTC |
| `18h` | ReadDTCByStatus | filter `00h` stored, `02h` pending, `FAh` the second fault memory; then the number and 3 bytes for each DTC (code and status) |
| `BAh` | (manufacturer) read DTCs | K-Line only; the number and 3 bytes for each DTC |

## Where to find the code

| subject | file |
|---|---|
| mode handlers, 12h, BAh | `asw/comm/comm_process.c` |
| mode 01 PIDs | `asw/comm/comm_m01.c` |
| mode 02, 03/07, 04 records | `asw/comm/comm_records.c` |
| mode 06 | `asw/comm/comm_m01_2.c` |
| mode 09, scaling | `asw/comm/comm_scale.c` |
| 14h | `asw/comm/comm_nrc.c` |
| 18h | `asw/comm/comm_sid18.c` |
| the clear of the fault memory | `asw/dtc/dtc_adaptive.c` |
| readiness, OBD status | `asw/comm/comm_readiness.c`, `asw/comm/comm_obd.c` |
