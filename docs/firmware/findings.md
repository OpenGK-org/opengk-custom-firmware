# Findings

This file records the problems that we found while we wrote the articles in `docs/firmware/`.
The problems are incorrect names, incorrect descriptions and unusual behaviour.

Each entry gives the evidence and a confidence level.
We correct the problems in separate commits after a review.
For a rename, we use `tools/rename_sym.py`.
After each correction, the image and the A2L must be byte-identical.

The entries keep the **old** names. Thus, you can find them in the history.
**Fixed** gives the current name or the correction.

Confidence levels:

- **high**: we read it directly in the code.
- **medium**: we found it from how the code uses the item.
- **low**: a possible problem that we must examine.

## KWP dispatcher ([kwp-dispatcher.md](kwp-dispatcher.md))

| # | location | finding | confidence | proposal |
|---|---|---|---|---|
| K1 | `bsw/boot_routines.c` `KWP_BL_SID_31_StartRoutineByAddress` | SID 31h is **StartRoutineByLocalIdentifier**. ByAddress is 38h. The handler selects a routine ID (`00`/`01` erase, `FA` MTOS loader). It does not use an address. | high | rename to `KWP_BL_SID_31_StartRoutineByLocalId`. **Fixed: `KWP_BL_SID_31_StartRoutineByLocalId`.** |
| K2 | `asw/comm/comm_function.c` `KWP_App_SubFunction_Dispatcher` | It is the handler for SID **30h InputOutputControlByLocalIdentifier**. The CAN table and the K-Line table both have it at 30h. Its "sub-function" byte is the I/O control parameter. | high | rename to `KWP_SID30_IOControlByLocalId`. Rename the `SubFn_n_case` arms by their parameters. **Fixed (the dispatcher): `KWP_SID30_IOControlByLocalId`. For the arms, see K3.** |
| K3 | the same function, arms 0/1/4/6/7/8 | We do not know which ISO 14230-3 control parameter each arm uses. Arm 0 (returnControlToECU) calls `Calc_Inh_IV_AS`. Arm 1 (reportCurrentState) calls a function with the name `..._IOControl_By_LocalId`. Arm 4 (resetToDefault) calls `KWP_io_adaptive_values_adjustment`. The names do not agree with the standard meanings. | medium | compare the effect of each arm with the standard |
| K4 | `asw/comm/comm_process.c` `KWP_App_Process_Records_0a2ffc`, `_Record_0a312c`, `_Record_0a316a`, `_Records_0a31b0` | These are the OBD mode handlers (01/02, 03/07, 04, 06/09). The comment of the file says this. The names with addresses do not show it. | high | `KWP_OBD_Mode01_02`, `KWP_OBD_Mode03_07`, `KWP_OBD_Mode04`, `KWP_OBD_Mode06_09`. **Fixed: these names.** |
| K5 | `kwp_record_fmt` (RAM) | It contains the **request SID**. The table search compares it with the SID byte of each record. The response is `kwp_record_fmt \| 40h` or `7F kwp_record_fmt NRC`. | high | `kwp_req_sid`. **Fixed: `kwp_req_sid`.** |
| K6 | `bsw/boot_kwp_entry.c` `KWP_Enter_ProgrammingSession` | This is the **"request received"** callback of the CAN channels. It keeps the SID, sets "new request" (`kwp_prog_flags` 13) and sets the timer to zero. It starts the session again only after a P2 or P3 time-out. It has no relation to the programming session. | high | `KWP_OnRequestReceived`. **Fixed: `KWP_OnRequestReceived`. The pointer in page 0 still has the name `bl_api_prog_session`.** |
| K7 | `bsw/boot_kwp_glue.c` `KWP_Init_ProgrammingSession` | It sets the session back to the **default** session (P3 5000, the security levels set again). In the application, it jumps to `0xA0414` = `KWP_Session_Reset`. | high | `KWP_Session_ResetToDefault`. **Fixed: `KWP_Session_ResetToDefault`.** |
| K8 | `asw/comm/comm_callfar.a66` `KWP_Tx_Setup`, `KWP_Comms_Tick` | These are the "receive complete" callbacks of the **physical (7E0h)** and the **functional (7DFh)** channels. `comm_build.c` sends 7E0h to channel 1 and 7DFh to channel 2. Neither function sets up a transmission or counts ticks. `KWP_Comms_Tick` processes a functional `3E 80` itself. It gives all other requests to the request path with `kwp_prog_flags` bit 7 set ("functional"). This bit stops the 11h and 12h negative responses. | high | `KWP_Ch1_Rx_Phys_Done`, `KWP_Ch2_Rx_Func_Done`. **Fixed: these names.** |
| K9 | `bsw/boot_kwp_entry.c` `KWP_Enter_StandardSession` | This is the second callback slot of channel 1. The three slots are possibly "done", "started" and "stopped". The function sets `kwp_prog_flags` 14 and marks the channel pending. This is possibly "multi-frame reception started". It is not a session change. | medium | examine the slots in `boot_commobj.c`, then rename |
| K10 | `bsw/boot_kwp_resp.c` `KWP_SelectServiceTable` | It returns `604h` for 2 and `610h` for 3. These are the **CAN** and the **K-Line** tables. They are not session tables. No code calls the function. | medium | correct the comment; possibly rename to `KWP_TableForTransport`. **Fixed: the comment is correct now. The name stays, because no code calls the function.** |
| K11 | `bsw/boot_low.a66`, comment at `0x614` ("KWP session-type descriptor table") | `0x614`–`0x61B` is the second half of the **descriptor** of the K-Line table at `0x610` (session list at `0x560`, records at `0x564`). | high | correct the comment. **Fixed: the comments at `0x604` and `0x614` describe the two descriptors.** |
| K12 | `asw/sys/data_0xa0500.a66`, CAN table, SID 35h record | All its permission bytes are `00`. Thus, **no tester can use RequestUpload** (NRC 80h in all sessions). The stock firmware possibly does this on purpose. You can use this record for a custom service. | high | document only (done) |
| K13 | K-Line application table, SIDs 01–09 | All their permission bytes are `00`. Thus, **the firmware does not supply the OBD modes on K-Line**. Do a test with a scan tool on a car that has only K-Line. | high (code), not tested on a car | document only (done) |
| K14 | `comm_function.c` `KWP_SID31_StartRoutineByLocalId` | The immobiliser routines 12h–21h operate only if `bl_mode_status_flags` bit 4 is set. The code sets this bit if `c_conf_imob == 0`, or if the immobiliser NVM signature is bad or empty (`imob_bw.c`, `sys_er.c`). Thus, the firmware possibly **refuses key learning and PIN entry on a car with a coded immobiliser that operates correctly**. This is possibly intended (learning only if not coded). Or the bit has a different meaning. | low | examine the other readers of bit 4 before the immobiliser article |
| K15 | `asw/sys/data_0xa0500.a66`, service table descriptors (`0xA2A4A`, `0xA2A56`) | The number of records and the address of the record list are raw `DB` bytes. If you add a record or move a table, the dispatch stops without an error message. | high | use symbols in the descriptors (`DW SOF/SEG`, the number from a label difference). **Fixed: `kwp_can_svc_table` and `kwp_kline_svc_table`. The record lists are between labels. The number of records comes from the label difference. The tasks use the descriptors by name. `inc/tables.inc` checks the addresses.** |
| K16 | session `90h` (CAN) | It is not a standard session. It is the only CAN session with 30h I/O control and the OBD modes. Its P3 is 5000. We do not know its purpose. | — | open question |
| K17 | `bsw/*.c`, the slots of the application interface table (`0xA0410`–`0xA0492`) | The bootloader C code calls the slots by number (`FN(0xA0434UL)`, 30 uses in 7 files). The slot addresses are fixed (section `S_A040C` AT `0A040CH`). Thus, the numbers are correct. But the numbers do not show which function is in each slot. | high | give each slot a name: labels in `sys_spin.a66`, an include file with the fixed slot addresses for the bootloader, and a build check that compares the two (as for `inc/tables.inc`) |

## Architecture ([architecture.md](architecture.md))

| # | location | finding | confidence | proposal |
|---|---|---|---|---|
| A1 | `asw/sys/sys_stack.a66` `Push_To_System_Stack` | It pushes R5:R4 and returns through them. Thus, it is a **far call through R5:R4**. It is the application copy of `rt_callfar_via_r5r4` in page 0. The scheduler calls each task through it. | high | rename to `App_CallFar_R5R4`. **Fixed: `App_CallFar_R5R4`.** |
| A2 | `can_sched_flags0/1/2` (RAM `0FDB0H`…) | These are the **interrupt-deferred events**: pending, overrun and enable mask. The crank interrupts set bits 15 and 14. The scheduler events set bit 13. The CAN2 driver sets bit 12. The serial port sets bits 11–8. Only one source is CAN. | high | rename to `irq_evt_pending`, `irq_evt_overrun`, `irq_evt_enable` |
| A3 | `bsw/bootloader.a66` cstart | The reset code reads the words at linear `0x4FFF0` (page 13H:3FF0H). Through the 512 KB mirror, this is the flash address **`0xCFFF0`**, in the movable code of the application. If the words are `A55Ah C956h`, the code jumps to `0x48004` (≡ `0xC8004`) **and does no other check**. The old comment said "0x3ff0". This was not correct. At this time, the bytes are erased. A layout change can put these four bytes at this address. Then the ECU jumps into the application at reset. | high (the address), unknown (the purpose) | The comment is correct now. **Proposal:** a build check that fails if `image[0x4FFF0:0x4FFF4] == 5A A5 56 C9`, or keep `0xCFFF0`–`0xCFFF3` erased in `layout.txt` |
| A4 | security-access penalty | The application counts the penalty each 1 s (task 37h at the 1 s level). The bootloader counts it each 2 s. Thus, the same 10-tick delay is **10 s in the application and 20 s in the bootloader**. | high | document only (`bootloader.md`) |
| A5 | flag words with the name of their first user: `smartra_comms_status`, `lv_err_com_resp_imob`, `ccp_engine_flags` | `smartra_comms_status` bits 0, 1, 3 and 6 are injection and ignition state (`sys_ti`, `sys_t4`, `sys_cap`). Bits 13–15 are for the SMARTRA. The scheduler sets `lv_err_com_resp_imob` bit 7 on each tick. Bit 15 of this word contains a crank error. `ccp_engine_flags` bits 1 and 5 control the crank interrupts. | high (the uses), medium (the meanings) | give names to the bits (`zone_syms.inc`) in the article of each user; give neutral names to the words |
| A6 | `asw/comm/comm_pwm3.a66`, `comm_pwm3_rst.c` | These files are in `comm/`. But they contain the vehicle speed captures, the software PWM outputs (purge valve, MAF output, immobiliser lamp, O2 heaters), the knock IC commands and the timer overflow counts. None of these items is communication. | high | move to `sys/` (for example `sys_ccpwm.a66`) |
| A7 | event table `0xA2324` | It has only 8 entries (bits 15–8). Other data follows the table. Thus, you cannot use bits 7–0 if you do not move the table. | high | document only |

## Calibration and maps ([maps-and-runtime.md](maps-and-runtime.md))

| # | location | finding | confidence | proposal |
|---|---|---|---|---|
| M1 | `cal/cal.inc`, the size comments of 92 word axes | They said "N byte(s), axis: length byte + k breakpoints". A word axis starts with a length **word**. Example: `ldp_maf_ip_er_std_thd` is `08 00`, then 8 words, 18 bytes. The A2L was correct (`NO_AXIS_PTS_X … UWORD`). Only the comments were not correct. | high | **Fixed:** "2+2k byte(s), axis: length word + k breakpoints". |
| M2 | byte-axis lookups | A byte axis uses only the **low byte** of its input (`ip.h`: `x &= 0xFF`). Thus, an input above 255 wraps. It does not stop at the last breakpoint. If a caller gives a word and does not scale or limit it, the lookup uses an incorrect breakpoint. `ti_cast` gives `vo` (a word) to a byte axis of a 3D lookup. | high (the mechanism), not examined (which callers have the problem) | examine the callers of `Get_IP_Byte_*_Axis` and of the `…XByte…`/`…YByte…` descriptor lookups for word inputs, one module at a time |
| M3 | `cal/cal.inc`, the `*_pts` labels (287) | These labels have the mark "[OpenGK inferred axis]". Each one points to the first breakpoint of an axis. No code and no A2L entry uses them. | high | remove them, or keep them (they cause no problem) |
| M4 | `ldpm_tco_st_accin_dly_4` and other "used by ip_…" comments | The comment gives `ip_accin_dly_4`, but the table is `id_accin_dly_4__tco_st`. Thus, the "used by" lists do not always agree with the labels. | medium | make the "used by" comments again from the `x=` and `y=` references in the `;@a2l` lines |
