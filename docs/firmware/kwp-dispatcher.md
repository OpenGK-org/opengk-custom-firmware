# The KWP2000 service dispatcher

How a diagnostic request becomes a call to a service handler, how sessions and
security levels decide what is allowed, and how a handler produces its response.
The byte-level transports (K-Line framing, ISO 15765 on CAN) are covered in
`kwp-transports.md`. This article starts where a complete request is in the
buffer.

> Reverse-engineered firmware: names and readings below are checked against the
> code, but some are still inferences. Anything uncertain is marked, and the
> doubts are collected in [findings.md](findings.md).

## The big picture: the bootloader owns the engine

The KWP stack lives in the **bootloader** (`firmware/bsw/boot_kwp_*.c`,
`boot_session.c`, `boot_secacc.c`), not in the application. The application
does not have a copy. It calls the bootloader's code through the **page-0
entry table** at `0x00202–0x0029F` (`bl_api_*` in `zone_syms.inc`, one far
pointer per entry), and gives the bootloader:

- **service tables** listing the application's own services,
- **channel callbacks** for the CAN transport, and
- a **pointer table** at `0xA0410–0xA047F` (`asw/sys/sys_spin.a66`) for hooks
  that the bootloader calls back into while the application runs. The first one is
  `0xA0410`, the application's dispatcher.

The same code therefore runs in two modes, selected by `bl_mode_status_flags` bit 5:

| bit 5 | who is in charge | transport calls go to |
|---|---|---|
| 1 | the bootloader (no valid application, or reprogramming) | the bootloader's own routines, directly |
| 0 | the application | the application's routines, through `0xA04xx` / page 0 |

You will see this test (`IN_BOOT`) all over `bsw/`. For example, `KWP_Process_Request`
sends with `CommObj_Tp_Send` in the bootloader and through `0xA0434` in the
application.

## Two transports, two table pairs

Each transport has its own set of tables, and those tables list their own
diagnostic sessions:

| | CAN (ISO 15765) | K-Line (ISO 14230) |
|---|---|---|
| application task | `KWP_Process_Req_Task` | `KWP_Session_Tick_Task` |
| bootloader entry | `KWP_Process_Request` (page 0 `22EH`) | `KWP_Session_Tick` (page 0 `232H`) |
| application table | `kwp_can_svc_table` (`0xA2A4A`): 17 services, 8-byte records | `kwp_kline_svc_table` (`0xA2A56`): 17 services, 10-byte records |
| bootloader table | page 0 `0x604`: 15 services | page 0 `0x610`: 16 services |
| sessions (index 0,1,2,3) | `81` `85` `90` | `81` `85` `82` `86` |

Both tasks are entries in the scheduler's task table (`data_0xa0500.a66`,
`0xA22E8`/`0xA22EC`). `KWP_P3_Timeout_Check` and `KWP_Penalty_Tick_Task`
sit next to them. The tasks only pass the bootloader the page:offset of the
application's table.

## Service table layout

A table is a 12-byte **descriptor** plus a run of fixed-size **records**:

```
descriptor                          record (8 bytes CAN, 10 bytes K-Line)
+0  number of sessions (3 or 4)     +0  handler, far pointer (offset, segment)
+1  number of records               +4  SID it serves
+2  record length                   +5  permission byte, one per session
+4  page:offset of the session list      (indexed by kwp_session_type_idx)
+8  page:offset of the first record
```

For example, the application's CAN descriptor `kwp_can_svc_table` (`0xA2A4A`) is
`03 11 08 00 | 10 29 28 00 | 14 29 28 00`. That means 3 sessions, 17 records of
8 bytes, the session list at `28:2910` (`81 85 90 FF`) and the records from
`28:2914` (linear `0xA2914`).

**A permission byte** contains a mask of security levels (bits 0–2). When the
request comes in, `KWP_Check_ServicePermission` (page 0 `216H`) checks it like this:

```
p = record[5 + kwp_session_type_idx] & 7
p == 0                        -> NRC 80h  serviceNotSupportedInActiveSession
p & secacc_unlocked_bits      -> NRC 00h  allowed
otherwise                     -> NRC 33h  securityAccessDenied
```

`secacc_unlocked_bits` always has **bit 0** set, so a permission of `07` means
"anyone in this session". Bit 1 is the "Siemens" level and bit 2 the "Hyundai"
level. `SecurityAccess` (27h) grants them, as do the erased-fuse bytes in page 0
(`3FBEh` and `3E00h`, see `KWP_SecAccess_GrantFromFlashFlags`). A permission of
`04` therefore means "only after the Hyundai level is unlocked".

## Dispatch: the application first, then the bootloader

`KWP_ServiceTable_Dispatch` (`bsw/boot_kwp_glue.c`) handles one request, using
`kwp_req_sid` (the request's SID):

```
kwp_nrc = 11h                                   ; serviceNotSupported, unless someone claims it
if an application table was passed:
    KWP_App_Service_Dispatch(app table)         ; 0xA0410 -> asw/comm/comm_permission.a66
        find record whose SID matches
        permission check -> kwp_nrc
        if kwp_nrc == 0:
            set kwp_comms_flags bit 15          ; "handled, skip the bootloader"
            call handler
if kwp_comms_flags bit 15: clear it, done
search the bootloader table (604h or 610h) the same way
```

This leads to three behaviours to keep in mind:

1. **The application overrides the bootloader.** If both tables list a SID (for
   example 31h and 3Bh) and the application's permission check passes, only the
   application's handler runs.
2. **A denied application service falls through.** If the application's
   permission check fails, bit 15 stays clear and the bootloader's table is
   searched as well. If the bootloader also lists the SID, its permission result
   replaces the application's NRC. If it doesn't, the client gets the
   application's 80h/33h.
3. **A handler can decline.** Bit 15 is set *before* the handler runs, so a
   handler that clears it hands the same request on to the bootloader's table.
   `KWP_SID31_StartRoutineByLocalId` (`comm_function.c`) does this for every
   routine that isn't one of its immobiliser routines 12h–21h. Erase, program
   and `31 FA` (run an MTOS loader) are therefore handled by the bootloader's
   SID 31.

## The services and where they are allowed

The permission bytes in the four tables say which service each session allows.
`·` means not allowed (NRC 80h). `7` means anyone. `4` means the Hyundai
security level is needed. When a SID is in both tables, the application row wins
(see above).

### CAN (sessions 81 / 85 / 90)

| SID | service | handler | 81 | 85 | 90 |
|---|---|---|---|---|---|
| 01 02 | OBD mode 1/2 (PIDs, freeze frame) | app `KWP_OBD_Mode01_02` | 7 | · | 7 |
| 03 07 | OBD mode 3/7 (DTCs) | app `KWP_OBD_Mode03_07` | 7 | · | 7 |
| 04 | OBD mode 4 (clear) | app `KWP_OBD_Mode04` | 7 | · | 7 |
| 06 09 | OBD mode 6/9 (tests, vehicle info) | app `KWP_OBD_Mode06_09` | 7 | · | 7 |
| 10 | StartDiagnosticSession | boot `KWP_BL_SID_10_StartDiagnosticSession` | 7 | 7 | 7 |
| 11 | ECUReset | boot `KWP_BL_SID_11_ECUReset` | · | 4 | 7 |
| 12 | ReadFreezeFrameData | app `KWP_SID12_ReadFreezeFrameData` | 7 | · | 7 |
| 14 | ClearDiagnosticInformation | app | 7 | · | 7 |
| 17 | ReadStatusOfDTC | app | 7 | · | 7 |
| 18 | ReadDTCByStatus | app | 7 | · | 7 |
| 1A | ReadEcuIdentification | boot | 7 | 7 | 7 |
| 20 | StopDiagnosticSession | boot | 7 | 7 | 7 |
| 21 | ReadDataByLocalId | app `comm_local.c` | 7 | 7 | 7 |
| 23 | ReadMemoryByAddress | boot, via the custom ReadGate `08F600h` | 7 | 7 | 7 |
| 27 | SecurityAccess | boot `boot_secacc.c` | · | 7 | 7 |
| 28 29 | Disable/EnableNormalMessageTransmission | boot | · | 7 | 7 |
| 2C | DynamicallyDefineLocalId | app | 7 | · | 7 |
| 30 | InputOutputControlByLocalId | app `KWP_SID30_IOControlByLocalId` | · | · | 7 |
| 31 | StartRoutineByLocalId | app (immobiliser) → boot | 7 | 7\* | 7\* |
| 34 | RequestDownload | boot, via the custom DownloadGate `08F604h` | · | 4 | · |
| 35 | RequestUpload | app `KWP_SID35_RequestUpload` | · | · | · |
| 36 | TransferData | boot, via the custom TransferGate `08F608h` | · | 4 | · |
| 37 | RequestTransferExit | boot | · | 4 | · |
| 3B | WriteDataByLocalId | app (shadows the bootloader's `04` record) | · | 7 | · |
| 3D | WriteMemoryByAddress | boot | 7 | · | 7 |
| 3E | TesterPresent | boot | 7 | 7 | 7 |

\* The application's 31h record allows only session 81. In 85 and 90 its
check fails (80h), so the request falls through to the bootloader's 31h, which
allows all three.

Things worth noticing:

- **35h RequestUpload is unreachable** on CAN. Its record exists, but every
  permission byte is 0.
- **30h I/O control only works in session 90h.** That session isn't a standard
  KWP2000 one. On CAN it is the only session where both OBD services and I/O
  control are open. Its exact purpose (EOL? development?) is still an open
  question.
- The entries for 23h, 34h and 36h are **this project's patches**. They point at
  the gates in the custom boot code at `08F600h`–`08F608h` (the read access
  check and the optional compressed transfers, see the README) instead of the
  original handlers.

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
| 23 | boot via ReadGate | 7 | 7 | 7 | · |
| 27 | boot | 7 | 7 | · | 7 |
| 31 | app (81, 86) → boot | 7 | 7 | · | 7 |
| 34 36 37 | boot (34/36 via the gates) | · | 4 | · | · |
| 3B | app (shadows the bootloader's `04` record) | · | 7 | · | · |
| 3D | boot | 7 | · | · | · |
| 3E | boot `..._TesterPresent_progB` | 7 | 7 | 7 | 7 |
| 81 82 83 | boot Start/StopCommunication, AccessTimingParameters | 7 / 7 / 7 | · / · / 7 | · / · / 7 | · |

On K-Line the OBD modes have all-zero permissions, so **OBD over K-Line is
not served** by this table. K-Line has BAh (the manufacturer's DTC list) where
CAN has 35h. 28h/29h exist only on CAN, and 81h–83h (the ISO 14230 communication
services) only on K-Line.

## Sessions

`10h StartDiagnosticSession` (on CAN: `KWP_BL_SID_10_StartDiagnosticSession`) looks up the requested session byte in the transport's
session list, saves its position in `kwp_session_type_idx` (the column used by
every later permission check) and sets the timing:

| session | P3 (`kwp_session_p3_timeout`) | also |
|---|---|---|
| 81 default | `FFEEh` = never times out | |
| 85 programming | 60000 | `BL_EnterProgrammingSession` |
| others (90, 82, 86) | 5000 | |

The values are in `kwp_timing_counter` ticks. They are probably milliseconds,
which would make 5000 the usual 5 s P3max, but that isn't confirmed yet. Every
session change also runs `KWP_SecAccess_GrantFromFlashFlags` again, which drops
any level unlocked with seed/key and goes back to the fuse defaults. The
K-Line variant does that too, except when entering 82h.

On K-Line, 10h can also change the baud rate: an index 1–5 into page 0's rate
table at `408h`, or `06` followed by a 24-bit rate up to 1 030 000 that the UART
must reach within 2%.

The change itself is **deferred**. The handler sets `kwp_comms_flags` bit 13 and
answers at the old timing and rate. The dispatcher calls the same handler
again after the response has gone out, and that second call (bit 13 set)
applies the change. `11h ECUReset` works the same way: the first call answers,
the second executes `SRST`.

`KWP_P3_Timeout_Check` (a scheduler task) ends a non-default session once
`kwp_timing_counter` reaches P3. Any received request restarts the counter, and
so does a `3E 80` with no response.

## Writing a handler

A handler is a far `void` function with no arguments. Its contract with the dispatcher:

| | |
|---|---|
| `kwp_req_ptr` | points at the first byte **after** the SID |
| `kwp_msg_len` | request length **including** the SID |
| `kwp_req_sid` | the SID |
| response data | written over the request, starting at `kwp_buf_base` (the byte after the SID). Restore `kwp_req_ptr = kwp_buf_base` if you advanced it, as `KWP_SID30_IOControlByLocalId` does |
| `kwp_msg_len` (out) | response length **including** the response SID |
| `kwp_nrc` (out) | 0 for a positive response, otherwise the NRC |
| `kwp_comms_flags` bit 10 | set it to send nothing (as `3E 80` does) |
| `kwp_comms_flags` bit 15 | clear it to pass the request on to the bootloader's table |

The dispatcher writes the response SID itself: `SID | 40h` for a positive
response, or `7F SID NRC` for a negative one. On CAN, a request that came in on the
functional channel (`7DFh`) and fails with 11h or 12h gets **no** response
(`kwp_prog_flags` bit 7), which is the ISO 15765-4 rule for functional
requests.

The smallest example in the code base is `KWP_BL_SID_81_StartCommunication`
(`bsw/boot_kwp_svc.c`): it writes `EF 8F` after the SID, sets the length to 3 and
NRC 0, and the client gets `C1 EF 8F`.

NRCs used in the code: `10` generalReject (also used for an over-long request),
`11` serviceNotSupported, `12` subFunctionNotSupported, `22`
conditionsNotCorrect (usually "engine running"), `31` requestOutOfRange,
`33` securityAccessDenied, `79` (used throughout as "wrong length"), `80`
serviceNotSupportedInActiveSession.

## Adding a service of your own

1. **Write the handler** in C under `asw/comm/` (or `custom/`), declare it, and
   follow the contract above.
2. **Give it a record.** The tables are in `asw/sys/data_0xa0500.a66`:
   `kwp_can_records` … `kwp_can_records_end` and `kwp_kline_records` …
   `kwp_kline_records_end`. Their descriptors (`kwp_can_svc_table`,
   `kwp_kline_svc_table`) work out the record count and the addresses from
   those labels, so the tables can grow. You have two options:
   - **Reuse a dead record.** CAN's 35h record is never permitted. Point it at your
     handler, change its SID byte to yours and set the permission bytes. Nothing
     moves.
   - **Append a record** just before the table's `_end` label. The K-Line table
     and the descriptors after it move. Update their addresses in
     `inc/tables.inc`; the build reports any address that no longer matches its
     label. `S_A0500` is a fixed section, so the build also tells you if it would
     run into the next one. The four bytes after the descriptors (`"6621"`) have
     no known reader yet, so check that before relying on their address.
3. **Choose the permissions** per session column. Use `07` for open access
   and `04` to require the Hyundai level.
4. If the SID already exists in the **bootloader's** table and you only want to
   extend it, clear `kwp_comms_flags` bit 15 for the requests you don't handle.
   That's the SID 31h pattern.

`make` checks that a byte-perfect build still matches. Once you change a table,
the image is intentionally different, so check with a tester that the tables
still parse: send your SID in each session and check you get the expected
80h/33h/positive response.

## Where to look

| what | file |
|---|---|
| dispatch, request processing, response framing (CAN) | `bsw/boot_kwp_glue.c` |
| session entry, request reception, response flush | `bsw/boot_kwp_entry.c` |
| K-Line tick and its table dispatch | `bsw/boot_kwp_tick.c`, `bsw/boot_kline_sm.c` |
| permission check | `bsw/boot_session.c` |
| security levels, penalty delay, 27h | `bsw/boot_secacc.c` |
| bootloader services | `bsw/boot_kwp_svc.c`, `boot_kwp_session.c`, `boot_kwp_progb.c`, `boot_kwp_mem.c`, `boot_kwp_dl.c`, `boot_routines.c` |
| bootloader tables | `bsw/boot_low.a66`, `0x4E4`–`0x61B` |
| application dispatcher | `asw/comm/comm_permission.a66` |
| application tasks and CAN channel callbacks | `asw/comm/comm_callfar.a66`, `comm_kline.a66` |
| application tables | `asw/sys/data_0xa0500.a66`, `0xA2910`–`0xA2A61` |
| application services | `asw/comm/comm_process.c` (OBD, 12h, BAh), `comm_function.c` (30h, 31h), `comm_local.c` (21h), `comm_io_ctl.c`, `comm_sid18.c`, `comm_records.c` |
