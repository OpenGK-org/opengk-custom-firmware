# The KWP2000 service dispatcher

This article tells you how the firmware sends a diagnostic request to a service handler.
It also tells you how the session and the security level control access to a service.
It also tells you how a handler makes its response.

The transport layers (K-Line frames, ISO 15765 on CAN) are in `kwp-transports.md`.
This article starts at the point where a full request is in the buffer.

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> We mark these items. [findings.md](findings.md) has a list of the open questions.

## Overview: the bootloader contains the KWP stack

The KWP stack is in the **bootloader** (`firmware/bsw/boot_kwp_*.c`,
`boot_session.c`, `boot_secacc.c`). The application does not have a copy of the stack.

The application calls the bootloader code through the **page-0 entry table**.
This table is at `0x00202–0x0029F`. Each entry is one far pointer
(`bl_api_*` in `zone_syms.inc`).

The application gives these items to the bootloader:

- **Service tables.** These tables list the services of the application.
- **Channel callbacks.** The CAN transport layer calls these functions.
- **A pointer table** at `0xA0410–0xA047F` (`asw/sys/sys_spin.a66`).
  The bootloader uses these pointers to call application functions while the application runs.
  The first pointer, `0xA0410`, is the dispatcher of the application.

Thus, the same code operates in two modes. `bl_mode_status_flags` bit 5 sets the mode:

| bit 5 | control | the transport calls go to |
|---|---|---|
| 1 | the bootloader (no valid application, or reprogramming) | the bootloader routines, directly |
| 0 | the application | the application routines, through `0xA04xx` and page 0 |

Many functions in `bsw/` do a test of this bit (`IN_BOOT`).
Example: to send a response, `KWP_Process_Request` does one of these two steps:

- In the bootloader, it calls `CommObj_Tp_Send` directly.
- In the application, it calls the far pointer in slot `0xA0434` of the interface table (see below).

In this image, slot `0xA0434` also points to `CommObj_Tp_Send`. Thus, both modes use the same function.
The slot gives an application the possibility to replace the function.

### The application interface table

The interface table is in `asw/sys/sys_spin.a66`, from `0xA0410`.
Each slot is a far pointer to an application function, or to a bootloader function.

The section `S_A040C` is fixed at `0xA040C` (`SECTION … AT`).
Thus, the **slots** do not move if the layout changes.
The **functions** can move. The linker then writes their new addresses into the slots.
The bootloader is a different link unit. It cannot use the names of the application,
so it must use the fixed slot addresses.

Each slot has a label in `sys_spin.a66` and a name in `inc/tables.inc` (`app_if_*`).
The bootloader C code uses these names, for example `FN(app_if_tp_send__addr)`.
The build makes sure that each name in `tables.inc` agrees with its label.

| slot | name | function in this image | the bootloader uses it for |
|---|---|---|---|
| `0xA0410` | `app_if_kwp_dispatch` | `KWP_App_Service_Dispatch` | the application service tables |
| `0xA0414` | `app_if_kwp_session_reset` | `KWP_Session_Reset` | return to the default session |
| `0xA0418` | `app_if_commobj_handle` | `Pass_0_To_2` | find the CAN channel handles |
| `0xA041C` | `app_if_kwp_set_pending` | `KWP_CommObj_SetPending` | mark a CAN channel pending |
| `0xA0420`, `0xA0424` | `app_if_kwp_hook_pre`, `app_if_kwp_hook_post` | `Nop_KWP_Hook_Pre`, `Nop_KWP_Hook_Post` | hooks around a session end (empty) |
| `0xA0428` | `app_if_mbx_status` | `CommObj_ReadMailboxStatus` | transport layer |
| `0xA042C` | `app_if_set_pending_by_handle` | `CommObj_SetPendingByHandle` | transport layer |
| `0xA0430` | `app_if_tp_submit_segment` | `CommObj_Tp_SubmitSegment` | transport layer |
| `0xA0434` | `app_if_tp_send` | `CommObj_Tp_Send` | transport layer: send a response |
| `0xA0438` | `app_if_clear_pending` | `CommObj_ClearPendingFlagByHandle` | transport layer |
| `0xA043C` | `app_if_tp_set_tx_data` | `CommObj_Tp_SetTxData` | transport layer: set the response buffer |
| `0xA0440`, `0xA045E` | `app_if_bl_entry_prep`, `app_if_bl_entry` | `Prepare_BL_Entry` | before the bootloader takes control |
| `0xA0444`–`0xA0459` | `app_if_rd_mem_regions` | data | pointers to the ReadEcuIdentification tables |
| `0xA045A` | `app_if_app_main` | `App_Main` | the start of the application |
| `0xA0462`, `0xA0466` | `app_if_flash_hook_pre`, `app_if_flash_hook_post` | `Nop_Flash_Hook_Pre`, `Nop_Flash_Hook_Post` | hooks around the flash driver (empty) |
| `0xA046A` | `app_if_flash_write_pre` | `Reset_ADCIC` | before a flash write |
| `0xA046E` | `app_if_init_adc` | `Init_ADC` | not examined yet |
| `0xA0472` | `app_if_nvm_write` | `NVM_Write_Hooked` | not examined yet |
| `0xA0476` | `app_if_flash_write_post` | `Resume_After_Flash` | after a flash write |
| `0xA047A` | `app_if_stop_outputs` | `Stop_All_Outputs` | stop the outputs |
| `0xA047E`–`0xA0486` | `app_if_can2_rx_read`, `app_if_can2_poll` | `App_CAN2_Rx_ReadMsgObj`, `App_CAN2_Tx_SetupMsgObj`, `App_CAN2_Poll_Status` | the CAN driver |
| `0xA048A`–`0xA0492` | `app_if_reserved_0`, `app_if_reserved_2` | `Nop_BL_Hook` | not used (empty) |

## Two transports, two pairs of tables

Each transport has its own tables. Each table has its own list of diagnostic sessions.

| | CAN (ISO 15765) | K-Line (ISO 14230) |
|---|---|---|
| application task | `KWP_Process_Req_Task` | `KWP_Session_Tick_Task` |
| bootloader entry | `KWP_Process_Request` (page 0 `22EH`) | `KWP_Session_Tick` (page 0 `232H`) |
| application table | `kwp_can_svc_table` (`0xA2A4A`): 17 services, 8-byte records | `kwp_kline_svc_table` (`0xA2A56`): 17 services, 10-byte records |
| bootloader table | page 0 `0x604`: 15 services | page 0 `0x610`: 16 services |
| sessions (index 0, 1, 2, 3) | `81` `85` `90` | `81` `85` `82` `86` |

The two tasks are in the task table of the scheduler (`data_0xa0500.a66`,
`0xA22E8` and `0xA22EC`). `KWP_P3_Timeout_Check` and `KWP_Penalty_Tick_Task`
are adjacent to them. Each task gives the page:offset of its application table to the bootloader.
The tasks do no other work.

## The layout of a service table

A table has a 12-byte **descriptor** and a list of **records**. All records have the same length.

```
descriptor                          record (8 bytes CAN, 10 bytes K-Line)
+0  number of sessions (3 or 4)     +0  handler, far pointer (offset, segment)
+1  number of records               +4  the SID of the service
+2  record length                   +5  one permission byte for each session
+4  page:offset of the session list      (the index is kwp_session_type_idx)
+8  page:offset of the first record
```

Example: the CAN descriptor of the application is `kwp_can_svc_table` (`0xA2A4A`).
Its bytes are `03 11 08 00 | 10 29 28 00 | 14 29 28 00`. These bytes give:

- 3 sessions,
- 17 records of 8 bytes,
- the session list at `28:2910` (`81 85 90 FF`),
- the first record at `28:2914` (linear `0xA2914`).

**A permission byte** is a mask of security levels (bits 0–2).
`KWP_Check_ServicePermission` (page 0 `216H`) examines this byte for each request:

```
p = record[5 + kwp_session_type_idx] & 7
p == 0                        -> NRC 80h  serviceNotSupportedInActiveSession
p & secacc_unlocked_bits      -> NRC 00h  access is permitted
all other conditions          -> NRC 33h  securityAccessDenied
```

**Bit 0** of `secacc_unlocked_bits` is always set.
Thus, the permission `07` gives access to all testers in that session.
Bit 1 is the "Siemens" level. Bit 2 is the "Hyundai" level.
`SecurityAccess` (27h) unlocks these levels.
Two fuse bytes in page 0 also unlock them if the bytes are erased
(`3FBEh` and `3E00h`, see `KWP_SecAccess_GrantFromFlashFlags`).
Thus, the permission `04` gives access only after the Hyundai level is unlocked.

## Dispatch: first the application, then the bootloader

`KWP_ServiceTable_Dispatch` (`bsw/boot_kwp_glue.c`) processes one request.
`kwp_req_sid` contains the SID of the request.

```
kwp_nrc = 11h                                   ; serviceNotSupported, if no table has the SID
if the caller gave an application table:
    KWP_App_Service_Dispatch(app table)         ; 0xA0410 -> asw/comm/comm_permission.a66
        find the record with the same SID
        permission check -> kwp_nrc
        if kwp_nrc == 0:
            set kwp_comms_flags bit 15          ; "processed, do not search the bootloader table"
            call the handler
if kwp_comms_flags bit 15 is set: clear it and stop
search the bootloader table (604h or 610h) in the same way
```

This procedure has three results that are important:

1. **The application has priority over the bootloader.**
   Both tables can have the same SID (for example 31h and 3Bh).
   If the application permission check is satisfactory, only the application handler runs.
2. **If the application refuses a service, the bootloader table gets the request.**
   If the application permission check fails, bit 15 stays clear.
   The dispatcher then searches the bootloader table.
   If that table has the SID, its permission result replaces the NRC of the application.
   If that table does not have the SID, the tester gets the 80h or 33h of the application.
3. **A handler can refuse a request.**
   The dispatcher sets bit 15 *before* it calls the handler.
   If the handler clears bit 15, the bootloader table gets the same request.
   `KWP_SID31_StartRoutineByLocalId` (`comm_function.c`) uses this method.
   It processes only its immobiliser routines 12h–21h.
   Thus, the bootloader SID 31 processes erase, program and `31 FA` (start an MTOS loader).

## The services and the sessions that permit them

The permission bytes in the four tables show which services each session permits.
The symbols in the tables are:

- `·`: not permitted (NRC 80h).
- `7`: permitted for all testers.
- `4`: permitted after the Hyundai security level is unlocked.

If a SID is in both tables, the application row applies (see above).

### CAN (sessions 81 / 85 / 90)

| SID | service | handler | 81 | 85 | 90 |
|---|---|---|---|---|---|
| 01 02 | OBD mode 1/2 (PIDs, freeze frame) | app `KWP_OBD_Mode01_02` | 7 | · | 7 |
| 03 07 | OBD mode 3/7 (DTCs) | app `KWP_OBD_Mode03_07` | 7 | · | 7 |
| 04 | OBD mode 4 (clear) | app `KWP_OBD_Mode04` | 7 | · | 7 |
| 06 09 | OBD mode 6/9 (tests, vehicle information) | app `KWP_OBD_Mode06_09` | 7 | · | 7 |
| 10 | StartDiagnosticSession | boot `KWP_BL_SID_10_StartDiagnosticSession` | 7 | 7 | 7 |
| 11 | ECUReset | boot `KWP_BL_SID_11_ECUReset` | · | 4 | 7 |
| 12 | ReadFreezeFrameData | app `KWP_SID12_ReadFreezeFrameData` | 7 | · | 7 |
| 14 | ClearDiagnosticInformation | app | 7 | · | 7 |
| 17 | ReadStatusOfDTC | app | 7 | · | 7 |
| 18 | ReadDTCByStatus | app | 7 | · | 7 |
| 1A | ReadEcuIdentification | boot | 7 | 7 | 7 |
| 20 | StopDiagnosticSession | boot | 7 | 7 | 7 |
| 21 | ReadDataByLocalId | app `comm_local.c` | 7 | 7 | 7 |
| 23 | ReadMemoryByAddress | boot, through the custom ReadGate `08F600h` | 7 | 7 | 7 |
| 27 | SecurityAccess | boot `boot_secacc.c` | · | 7 | 7 |
| 28 29 | Disable/EnableNormalMessageTransmission | boot | · | 7 | 7 |
| 2C | DynamicallyDefineLocalId | app | 7 | · | 7 |
| 30 | InputOutputControlByLocalId | app `KWP_SID30_IOControlByLocalId` | · | · | 7 |
| 31 | StartRoutineByLocalId | app (immobiliser) → boot | 7 | 7\* | 7\* |
| 34 | RequestDownload | boot, through the custom DownloadGate `08F604h` | · | 4 | · |
| 35 | RequestUpload | app `KWP_SID35_RequestUpload` | · | · | · |
| 36 | TransferData | boot, through the custom TransferGate `08F608h` | · | 4 | · |
| 37 | RequestTransferExit | boot | · | 4 | · |
| 3B | WriteDataByLocalId | app (it hides the `04` record of the bootloader) | · | 7 | · |
| 3D | WriteMemoryByAddress | boot | 7 | · | 7 |
| 3E | TesterPresent | boot | 7 | 7 | 7 |

\* The 31h record of the application permits only session 81.
In sessions 85 and 90, its permission check fails (80h).
The request then goes to the bootloader 31h record. That record permits all three sessions.

Important items:

- **No tester can use 35h RequestUpload** on CAN.
  The record is in the table, but all its permission bytes are 0.
- **30h I/O control operates only in session 90h.**
  Session 90h is the session of Hyundai's workshop tester (GDS).
  ISO 14230-3 gives the values 90h–F9h to the vehicle manufacturer, and 90h is the first of them.
  On CAN, it is the only session that permits the OBD services and I/O control together, because the tester does all of its work in this one session.
  See [the tester's session](#the-testers-session-90h) below.
- **The entries for 23h, 34h and 36h are changes from this project.**
  They point to the gates in the custom boot code at `08F600h`–`08F608h`.
  These gates are the read access check and the optional compressed transfers (see the README).
  The original handlers do not get these requests.

### K-Line (sessions 81 / 85 / 82 / 86)

| SID | handler | 81 | 85 | 82 | 86 |
|---|---|---|---|---|---|
| 01–09 (OBD modes) | app | · | · | · | · |
| 10 | boot `..._StartDiagSession_progB` (with a baud rate) | 7 | 7 | 7 | 7 |
| 11 | boot | · | 4 | · | · |
| 12 14 2C 30 BA | app | 7 | · | · | · |
| 17 18 21 | app | 7 | · | 7 | · |
| 1A | boot | 7 | 7 | · | · |
| 20 | boot `..._StopDiagSession_progB` | 7 | 7 | 7 | 7 |
| 23 | boot through ReadGate | 7 | 7 | 7 | · |
| 27 | boot | 7 | 7 | · | 7 |
| 31 | app (81, 86) → boot | 7 | 7 | · | 7 |
| 34 36 37 | boot (34 and 36 through the gates) | · | 4 | · | · |
| 3B | app (it hides the `04` record of the bootloader) | · | 7 | · | · |
| 3D | boot | 7 | · | · | · |
| 3E | boot `..._TesterPresent_progB` | 7 | 7 | 7 | 7 |
| 81 82 83 | boot Start/StopCommunication, AccessTimingParameters | 7 / 7 / 7 | · / · / 7 | · / · / 7 | · |

Differences between K-Line and CAN:

- On K-Line, the OBD modes have the permission 0 in all sessions.
  Thus, **this table does not supply OBD on K-Line**.
- K-Line has BAh (the DTC list of the manufacturer). CAN has 35h at that position.
- Only CAN has 28h and 29h.
- Only K-Line has 81h–83h (the ISO 14230 communication services).

## 21h ReadDataByLocalId

The request is `21 <local ID>`.
`KWP_SID21_ResolveLID_Descriptor` (`asw/comm/comm_lid.c`) first calculates the scaled values of the local ID (the `kwp_m_*` and `kwp_lid*_stat*` bytes).
Then it selects a descriptor: a list of 16-bit addresses, one for each response byte (`kwp_lid_ptr_tab`, `kwp_lid_len_tab`, page 28h).
`comm_local.c` copies one byte from each address into the response.
An address of `5C06h` (page 28h, a flash byte that is always `00h`) fills the positions that this firmware does not supply.

| local ID | bytes | content |
|---|---|---|
| `01` | 36 | 4 identification bytes, then the switch and state bits (`kwp_lid1_stat0`–`8`) |
| `02` | 58 | airflow, MAP, load, throttle, engine speed, altitude, battery, temperatures, purge, injection times |
| `03` | 47 | torque, O2 heaters, idle set point and actuator, engine speed, oil temperature (measured and model), ignition angles, vehicle speed |
| `04` | 45 | lambda adaptation, gear, exhaust temperature, catalyst diagnosis |
| `05` | 64 | lambda frequency diagnosis, misfire counters, purge diagnosis state |
| `08` | 24 | cam position and set point |
| `80` | 30 | O2 sensor voltages, lambda correction and adaptation, knock retard and knock adaptation per cylinder, lambda delay, cam reference difference and adaptation |
| `90` | 17 | the VIN |
| `91` | 161 | conditions, CVVT and ignition values (GDS reads the dwell time and the cam positions here) |
| `92` | 103 | monitor states, tank pressure |
| `F0` | — | the local ID that `2Ch` defined |
| `F1` | 40 | a compact set of live values |

### What the GDS tester reads

The GDS definition of the Beta 2.0 engine ECU (see [the tester's session](#the-testers-session-90h)) names the values that it reads with `21h`.
The positions count from the response SID (`61h` = 1, the local ID = 2, the first data byte = 3).
This table gives the GDS name, and the firmware variable at that position in this image:

| LID | position | GDS name | GDS scale | firmware variable |
|---|---|---|---|---|
| `01` | 9 | MT/AT, A/C switch (`10h`), A/C status (`08h`) | bits | `kwp_lid1_stat2`: `lv_at`, `lv_im_acin`, `lv_im_accin` |
| `01` | 10 | A/C compressor (`02h`), fan low (`08h`), fan high (`10h`), ignition (`40h`) | bits | `kwp_lid1_stat3` |
| `01` | 11 | closed throttle, full throttle, fuel cut, start, fuel pump, main relay, synchronisation (`01h`–`40h`) | bits | `kwp_lid1_stat4`: `lv_ct`, `lv_fl`, `lv_puc`, `lv_st`, … `syn_eng` |
| `01` | 12 | lambda control B1S1 (`01h`), B1S2 (`04h`) | bits | `kwp_lid1_stat5` |
| `01` | 13, 15 | knock detection, canister purge | bits | `kwp_lid1_stat6` (`lv_knk`), `kwp_lid1_stat8` (`lv_cp_act`) |
| `02` | 7 | MAF sensor voltage | 0.00488 V | `maf_bas` |
| `02` | 9 | air flow | 0.1 kg/h | `kwp_m_maf_kgh` (`maf_kgh_mes` × 10 / 32) |
| `02` | 25, 27, 28 | throttle voltage, throttle PWM, adapted throttle | 0.000076 V, 0.39 %, 0.0015 % | `tps_mes` (low byte), `tpspwm`, `kwp_m_tps` |
| `02` | 30, 32 | engine speed, battery | 40 rpm, 0.0681 V | `kwp_m_rpm_b`, `kwp_m_vbat` |
| `02` | 34, 35, 36 | coolant, coolant model, intake air | 0.75 °C − 48 | `tco`, the high byte of `tco_sub`, `tia` |
| `02` | 39, 43 | purge duty, relative fuel part of purge | 0.0015 %, 0.047 % | `kwp_m_cppwm`, `kwp_m_purge_flow` |
| `02` | 45–51 | injection time, cylinders 1–4 | | `kwp_m_ti_cyl1`, `_cyl4`, `_cyl2`, `_cyl3` (all four have the same value) |
| `03` | 7 | actual torque | 0.0015 % | `tqi_acor_can` (the high byte is the `00h` filler) |
| `03` | 11, 13 | O2 heater time B1S1, B1S2 | 10 ms | `kwp_m_lshpwm_up`, `kwp_m_lshpwm_down` |
| `03` | 29, 30 | target idle speed, idle actuator | 10 rpm, 0.0015 % | `kwp_m_n_sp_is`, `isapwm_isa` |
| `03` | 36 | engine speed | 0.25 rpm | `kwp_m_rpm_w` |
| `03` | 38 | oil temperature | 0.75 °C − 48 | `kwp_m_toil` |
| `03` | 39 | **calculated oil temperature** | 0.0234375 °C − 273.15 | `kwp_m_knk_lvl`: (`toil_mdl` high byte × 20 + `1237h`) × 32 / 15. With the GDS scale, this is the oil temperature model in °C − 40 (see [findings.md](findings.md), K18) |
| `03` | 41–44 | ignition angle, cylinders 1–4 | 0.75 ° | `kwp_m_iga_cyl1`, `_cyl4`, `_cyl2`, `_cyl3` |
| `03` | 49 | vehicle speed | 1.25 km/h | `kwp_m_vs` |
| `04` | 11 | long-term fuel trim, idle | 0.047 % | `kwp_m_lam_ad` |
| `05` | 19–25, 35–41 | misfire counters (emission, damage), cylinders 1–4 | 1 | `mis_b_0_`, `_3_`, `_1_`, `_2_` and `mis_a_0_`, `_3_`, `_1_`, `_2_` |
| `05` | 51, 53 | misfire sums | 1 | `mis_sum_b`, `mis_sum_a` |
| `80` | 7, 9, 11 | O2 sensor B1S1, B1S2, short-term fuel trim | 0.00488 V, 0.0015 % | `vls_up`, `vls_down`, `ti_lam` (`lam_bank_1_*`) |
| `91` | 108 | dwell time | 0.004 ms | `td_bas` |
| `91` | 144, 145 | cam position, cam set point | 0.375 ° + 60 | `ivvt_in_1_struct_pos_ivvt_cam`, `ivvt_in_struct_sp_ivvt_cam_sp_ivvt` |
| `92` | 31 | tank pressure | 0.00125 hPa | `dtp_sword` |

GDS also reads `08` position 13 (long-term fuel trim, part load).
In this firmware, that position is a `00h` filler. The part-load adaptation is in LID `80` (positions 13–14, `ti_ad_fac_mmv`).

**The cylinder order.** The firmware keeps each per-cylinder value in firing order (1-3-4-2):
index 0 is cylinder 1, index 1 cylinder 3, index 2 cylinder 4, index 3 cylinder 2.
The descriptors put them in cylinder order. Thus GDS "cylinder 2" is index 3 (`iga_av_3`, `mis_b_3_`).
The injector tests of `30h` agree: `3Ah` (injector 2) sets bit 3 of `inh_iv_as`, `3Bh` (injector 3) bit 1.
The names `kwp_m_iga_cyl1`–`4` and `kwp_m_ti_cyl1`–`4` count the index + 1, not the cylinder (K18).

## 30h InputOutputControlByLocalId

The request is `30 <local ID> <control parameter> [data]`.
`KWP_SID30_IOControlByLocalId` (`comm_function.c`) selects the handler by the control parameter.
The control parameters are the ISO 14230-3 ones:

| parameter | ISO meaning | handler | local IDs |
|---|---|---|---|
| `00` | returnControlToECU | `KWP_IO_Return_Control` (`comm_lid.c`) | `3F` (all output tests off), `70`, `8E`, `8F`, `90`, `91`, `A0` |
| `01` | reportCurrentState | `KWP_IO_Report_State` (`comm_lid.c`) | the output tests, `40`–`42`, `70`–`7A`, `8F`–`96`, `A0` |
| `04` | resetToDefault | `KWP_IO_Reset_Adaptives` (`comm_adapt_reset.c`) | `50`–`5C`: the adaptive values, one group each |
| `06` | executeControlOption | `KWP_IO_Execute_Option` (`comm_io_ctl.c`) | `95` the purge diagnosis's end-of-line test, `96` the IVVT diagnosis |
| `07` | shortTermAdjustment | `KWP_IO_Short_Term_Adj` (`comm_io_ctl.c`) | the output tests below, `70`–`7A` (injection), `8F`–`91`, `A0` (idle) |
| `08` | longTermAdjustment | `KWP_IO_Long_Term_Adj` (`comm_io_ctl.c`) | `40`, `41`, `42` (the coding resets), `90`, `91` (the idle offsets) |

The other parameters (`02`, `03`, `05`) and higher values give NRC `12h`.

The output tests (`07`, data `01` on, `00` off; `01` reads the state back).
They need the ignition on and the engine stopped (the injector tests: at idle), and the main relay test must not be in progress:

| local ID | output | condition |
|---|---|---|
| `10` | check engine light (MIL) | a MIL is configured (`conf_mil_on`) |
| `11` | EVAP canister close valve | |
| `12` | fuel pump relay | |
| `13` | A/C compressor relay | an A/C is configured (`lv_conf_acc`) |
| `14` | fuel pump control | |
| `15` | immobiliser lamp | an immobiliser is configured (`lv_conf_imob`) |
| `16` | canister close valve lock | |
| `1A` | cooling fan relay, high | |
| `1B` | cooling fan relay, low | |
| `1C` | main relay | |
| `20` | canister purge valve | a purge valve is configured (`conf_cp`) |
| `23` | idle speed actuator | |
| `24` | CVVT valve | |
| `31` | ignition coil 1 and 4 | |
| `32` | ignition coil 2 and 3 | |
| `39`–`3C` | injector, cylinder 1–4: the injection is cut while the test is on | the engine at idle (not stopped); the data must be `FFh`, any other value ends the test |

The coding resets (`08`): `40` clears the TCU coding (`lv_conf_tcu_can`, `lv_at`), `41` clears the TCS coding (`conf_tcs_seen`).
Then the ECU learns again from the CAN frames that it receives if the car is MT or AT, and if it has TCS.
`42` sets the vehicle speed source.

`30` (fuel cut-off of the 4 cylinders, on engines without CVVT) and `33` (coils of a V6) are not in this firmware: they give NRC `31h`.

## Sessions

`10h StartDiagnosticSession` (on CAN: `KWP_BL_SID_10_StartDiagnosticSession`) does these steps:

1. It finds the requested session byte in the session list of the transport.
2. It keeps the position of the byte in `kwp_session_type_idx`.
   All subsequent permission checks use this value as the column.
3. It sets the timing:

| session | P3 (`kwp_session_p3_timeout`) | other action |
|---|---|---|
| 81 default | `FFEEh` (no time-out) | |
| 85 programming | 60000 | `BL_EnterProgrammingSession` |
| all other (90, 82, 86) | 5000 | |

The unit of these values is one `kwp_timing_counter` tick.
The unit is one millisecond. `CC26INT_handler` increments the counter each 1 ms
(in the bootloader: its 1 ms loop step). Thus, 5000 is the usual P3max of 5 s.

Each session change also calls `KWP_SecAccess_GrantFromFlashFlags`.
This call removes all levels that seed and key unlocked.
The levels then go back to the fuse values.
The K-Line version also does this, but not for session 82h.

On K-Line, 10h can also change the baud rate. The request can give:

- an index 1–5 into the rate table in page 0 at `408h`, or
- `06` and a 24-bit rate, maximum 1 030 000. The UART must get this rate with an error of 2% or less.

The change occurs **after** the response.
The handler sets `kwp_comms_flags` bit 13. It sends the response with the old timing and the old rate.
After the response, the dispatcher calls the same handler again.
In this second call, bit 13 is set, and the handler makes the change.
`11h ECUReset` uses the same method: the first call sends the response, the second call executes `SRST`.

`KWP_P3_Timeout_Check` (a scheduler task) stops a session that is not the default session.
It does this if `kwp_timing_counter` gets to P3.
Each received request sets the counter to zero.
A `3E 80` request (no response) also sets it to zero.


### The tester's session (90h)

The GDS definitions for the Beta 2.0 DOHC engine ECU (the systems `ES10`–`ES1F` of Hyundai's and Kia's vehicle lists) show how the tester uses this firmware on CAN.
The definition with the same 30h local IDs as this firmware does these steps:

| step | request (`7E0h`) | response (`7E8h`) |
|---|---|---|
| connect | `10 90` | `50` |
| keep the session | `3E 00` | `7E` |
| fault codes | `18 00 FF 00` | `58` |
| clear the fault codes | `14 FF 00` | `54` |
| identification | `1A 8C`, `1A 8D`, `1A 8E` | `5A` |
| output test on | `30 <local ID> 07 FF` | `70 <local ID>` |
| output test off | `30 <local ID> 07 00` | `70 <local ID>` |
| disconnect | `20` | `60` |

Thus the tester stays in session 90h from the connection to the disconnection.
It never uses session 81h.
This explains the permission column of 90h: the tester needs the OBD services, the fault memory, `21h` and `30h` in the same session, and session 90h permits all of them.
The P3 of 5000 (5 s) is the usual P3max; the tester keeps the session with `3E`.

The tester sends `FFh` as the data byte of each output test.
The output tests accept any value that is not `00h`.
The injector tests (`39h`–`3Ch`) accept only `FFh` (see the output test table above): they are the cylinder cut-off of a power balance test, at idle.

Other GDS definitions (other engine ECUs) connect in session 81h and change to 90h only for one test: `10 90`, `30 ...`, `10 81`.

## How to write a handler

Use the names, not the numbers. `firmware/inc/kwp_ids.inc` has:

- the sessions (`KWP_SESSION_0x81_DEFAULT`, `KWP_SESSION_0x85_FLASH_REPROGRAMMING` …), the SIDs (`KWP_SID_…`) and the NRCs (`KWP_NRC_…`);
- the IDs of each service, with the value in the name: `KWP_IOCLID_0x15_IMMOBILISER_LAMP` (30h), `KWP_RLID_0x02_AIR_FUEL` (21h), `KWP_WLID_0x99_PROG_DATE` (3Bh), `KWP_ROUTINE_0x01_ERASE_CALIBRATION` (31h), `KWP_ECUID_0x8E_CALIBRATION_VERSION` (1Ah);
- the other parameters: `KWP_SECACC_0xFD_SIEMENS_SEED` (27h), `KWP_TPI_0x02_READ_ACTIVE` (83h), `KWP_TP_0x80_NO_ANSWER` (3Eh), `KWP_RESP_REQ_0x02_NO` (28h/29h), `KWP_DTC_STATUS_0x02_PENDING` and `KWP_DTC_GROUP_0xFF00_ALL` (18h), `KWP_DEFINE_0x03_BY_MEMORY` (2Ch), `KWP_BAUD_0x06_GIVEN` (10h).

The same byte has a different meaning in each service (`90h` is an I/O control, a read and a write ID). Thus, each service has its own group.
C includes `kwp_ids.h` (the build makes it from the `.inc`: each group is an `enum`). Assembly includes `kwp_ids.inc`. The service tables in `data_0xa0500.a66` and `boot_low.a66` use the names.

A handler is a far `void` function without arguments.
The handler and the dispatcher use these items:

| item | content |
|---|---|
| `kwp_req_ptr` | points to the first byte **after** the SID |
| `kwp_msg_len` | the request length, **with** the SID |
| `kwp_req_sid` | the SID |
| response data | write it over the request, from `kwp_buf_base` (the byte after the SID). If you increment `kwp_req_ptr`, set it back to `kwp_buf_base` at the end. `KWP_SID30_IOControlByLocalId` is an example. |
| `kwp_msg_len` (output) | the response length, **with** the response SID |
| `kwp_nrc` (output) | 0 for a positive response, or the NRC |
| `kwp_comms_flags` bit 10 | set this bit to send no response (`3E 80` is an example) |
| `kwp_comms_flags` bit 15 | clear this bit to give the request to the bootloader table |

The dispatcher writes the response SID:

- `SID | 40h` for a positive response,
- `7F SID NRC` for a negative response.

On CAN, some requests get **no** response (`kwp_prog_flags` bit 7).
These are the requests on the functional channel (`7DFh`) that fail with 11h or 12h.
This is the ISO 15765-4 rule for functional requests.

The smallest example is `KWP_BL_SID_81_StartCommunication` (`bsw/boot_kwp_svc.c`).
It writes `EF 8F` after the SID. It sets the length to 3 and the NRC to 0.
The tester then gets `C1 EF 8F`.

The code uses these NRCs:

| NRC | name in C (`kwp_ids.h`) | meaning |
|---|---|---|
| `10` | `KWP_NRC_0x10_GENERAL_REJECT` | generalReject (also for a request that is too long) |
| `11` | `KWP_NRC_0x11_SERVICE_NOT_SUPPORTED` | serviceNotSupported |
| `12` | `KWP_NRC_0x12_SUBFUNCTION_NOT_SUPPORTED` | subFunctionNotSupported |
| `22` | `KWP_NRC_0x22_CONDITIONS_NOT_CORRECT` | conditionsNotCorrect (usually "the engine runs") |
| `31` | `KWP_NRC_0x31_REQUEST_OUT_OF_RANGE` | requestOutOfRange |
| `33` | `KWP_NRC_0x33_SECURITY_ACCESS_DENIED` | securityAccessDenied |
| `79` | `KWP_NRC_0x79_WRONG_LENGTH` | the code uses it for "incorrect length" |
| `80` | `KWP_NRC_0x80_NOT_IN_ACTIVE_SESSION` | serviceNotSupportedInActiveSession |

## How to add a service

1. **Write the handler** in C, in `asw/comm/` or `custom/`.
   Declare the handler. Obey the rules in the table above.
2. **Add a record for the handler.**
   The tables are in `asw/sys/data_0xa0500.a66`:
   `kwp_can_records` … `kwp_can_records_end` and `kwp_kline_records` … `kwp_kline_records_end`.
   The descriptors (`kwp_can_svc_table`, `kwp_kline_svc_table`) calculate
   the number of records and the addresses from these labels.
   Thus, you can make the tables longer. Use one of these two methods:
   - **Use the unused record.** No session permits the CAN 35h record.
     Set its pointer to your handler. Change its SID byte to your SID.
     Set the permission bytes. No data moves.
   - **Add a record** immediately before the `_end` label of the table.
     The K-Line table and the descriptors after it then move.
     Change their addresses in `inc/tables.inc`.
     The build shows each address that is not the same as its label.
     `S_A0500` is a fixed section. The build also shows an error if the section gets into the next section.
     No known code reads the four bytes after the descriptors (`"6621"`).
     Examine this before you use their address.
3. **Set the permission** for each session column.
   Use `07` for open access. Use `04` to require the Hyundai level.
4. Your SID can already be in the **bootloader** table.
   If you want to add only some requests, clear `kwp_comms_flags` bit 15 for the other requests.
   SID 31h uses this method.

`make` makes sure that the byte-perfect build is still the same.
If you change a table, the image changes. This is correct.
Then use a tester to make sure that the tables are correct:
send your SID in each session. Make sure that you get the expected 80h, 33h or positive response.

## Where to find the code

| subject | file |
|---|---|
| dispatch, request processing, response frames (CAN) | `bsw/boot_kwp_glue.c` |
| session entry, received request, response flush | `bsw/boot_kwp_entry.c` |
| K-Line tick and its table dispatch | `bsw/boot_kwp_tick.c`, `bsw/boot_kline_sm.c` |
| permission check | `bsw/boot_session.c` |
| security levels, penalty delay, 27h | `bsw/boot_secacc.c` |
| bootloader services | `bsw/boot_kwp_svc.c`, `boot_kwp_session.c`, `boot_kwp_progb.c`, `boot_kwp_mem.c`, `boot_kwp_dl.c`, `boot_routines.c` |
| bootloader tables | `bsw/boot_low.a66`, `0x4E4`–`0x61B` |
| application dispatcher | `asw/comm/comm_permission.a66` |
| application tasks and CAN channel callbacks | `asw/comm/comm_callfar.a66`, `comm_kline.a66` |
| application tables | `asw/sys/data_0xa0500.a66`, `0xA2910`–`0xA2A61` |
| application services | `asw/comm/comm_process.c` (OBD, 12h, BAh), `comm_function.c` (30h, 31h), `comm_local.c` (21h), `comm_io_ctl.c`, `comm_sid18.c`, `comm_records.c` |
