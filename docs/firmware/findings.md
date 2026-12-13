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
| K6 | `bsw/boot_kwp_entry.c` `KWP_Enter_ProgrammingSession` | This is the **"request received"** callback of the CAN channels. It keeps the SID, sets "new request" (`kwp_prog_flags` 13) and sets the timer to zero. It starts the session again only after a P2 or P3 time-out. It has no relation to the programming session. | high | `KWP_OnRequestReceived`. **Fixed: `KWP_OnRequestReceived`. The pointer in page 0 is now `bl_api_on_request` (see K9).** |
| K7 | `bsw/boot_kwp_glue.c` `KWP_Init_ProgrammingSession` | It sets the session back to the **default** session (P3 5000, the security levels set again). In the application, it jumps to `0xA0414` = `KWP_Session_Reset`. | high | `KWP_Session_ResetToDefault`. **Fixed: `KWP_Session_ResetToDefault`.** |
| K8 | `asw/comm/comm_callfar.a66` `KWP_Tx_Setup`, `KWP_Comms_Tick` | These are the "receive complete" callbacks of the **physical (7E0h)** and the **functional (7DFh)** channels. `comm_build.c` sends 7E0h to channel 1 and 7DFh to channel 2. Neither function sets up a transmission or counts ticks. `KWP_Comms_Tick` processes a functional `3E 80` itself. It gives all other requests to the request path with `kwp_prog_flags` bit 7 set ("functional"). This bit stops the 11h and 12h negative responses. | high | `KWP_Ch1_Rx_Phys_Done`, `KWP_Ch2_Rx_Func_Done`. **Fixed: these names.** |
| K9 | `bsw/boot_kwp_entry.c` `KWP_Enter_StandardSession` | This is the second callback slot of channel 1. The three slots are possibly "done", "started" and "stopped". The function sets `kwp_prog_flags` 14 and marks the channel pending. This is possibly "multi-frame reception started". It is not a session change. | medium | examine the slots in `boot_commobj.c`, then rename. **Fixed:** the transport record has three callbacks: +10h message complete, +14h first frame received, +18h error. This function is the +14h callback of channel 1. New names: `KWP_OnRxFirstFrame`, `KWP_Disp_Rx_FirstFrame_Ch1` (bootloader), `KWP_Ch1_Rx_FirstFrame` (application), `bl_api_on_rx_first_frame` (page 0). With K6: `KWP_Disp_Rx_Phys_Done_Ch1`, `KWP_Disp_Rx_Func_Done_Ch2` (was `KWP_Dispatch_TesterPresentProg`), `bl_api_on_request` (was `bl_api_prog_session`). |
| K10 | `bsw/boot_kwp_resp.c` `KWP_SelectServiceTable` | It returns `604h` for 2 and `610h` for 3. These are the **CAN** and the **K-Line** tables. They are not session tables. No code calls the function. | medium | correct the comment; possibly rename to `KWP_TableForTransport`. **Fixed: the comment is correct now. The name stays, because no code calls the function.** |
| K11 | `bsw/boot_low.a66`, comment at `0x614` ("KWP session-type descriptor table") | `0x614`–`0x61B` is the second half of the **descriptor** of the K-Line table at `0x610` (session list at `0x560`, records at `0x564`). | high | correct the comment. **Fixed: the comments at `0x604` and `0x614` describe the two descriptors.** |
| K12 | `asw/sys/data_0xa0500.a66`, CAN table, SID 35h record | All its permission bytes are `00`. Thus, **no tester can use RequestUpload** (NRC 80h in all sessions). The stock firmware possibly does this on purpose. You can use this record for a custom service. | high | document only (done) |
| K13 | K-Line application table, SIDs 01–09 | All their permission bytes are `00`. Thus, **the firmware does not supply the OBD modes on K-Line**. Do a test with a scan tool on a car that has only K-Line. | high (code), not tested on a car | **Confirmed in the simulator:** over K-Line (physical address 11h) the application answers `7F xx 80` to `01`, `03`, `04`, `07` and `09` in the sessions 81h, 85h and 86h (89h, 90h and 92h are refused with 22h); it does not answer the OBD functional address (33h), not even StartCommunication. OBD is on CAN only. Document only: [obd-services.md](obd-services.md). |
| K14 | `comm_function.c` `KWP_SID31_StartRoutineByLocalId` | The immobiliser routines 12h–21h operate only if `bl_mode_status_flags` bit 4 is set. The code sets this bit if `c_conf_imob == 0`, or if the immobiliser NVM signature is bad or empty (`imob_bw.c`, `sys_er.c`). Thus, the firmware possibly **refuses key learning and PIN entry on a car with a coded immobiliser that operates correctly**. This is possibly intended (learning only if not coded). Or the bit has a different meaning. | low | examine the other readers of bit 4 before the immobiliser article **Explained:** bit 4 (with `lv_conf_mis` bit 8) means "the immobiliser is not active": `c_conf_imob` = 0, the key data neutral (signature `ACh`), or not valid. Thus, the KWP immobiliser routines work only on a neutral ECU or an ECU without immobiliser. This is possibly intended (keys learnt only on a neutral ECU). See [immobilizer.md](immobilizer.md). The names stay as part of C1. |
| K15 | `asw/sys/data_0xa0500.a66`, service table descriptors (`0xA2A4A`, `0xA2A56`) | The number of records and the address of the record list are raw `DB` bytes. If you add a record or move a table, the dispatch stops without an error message. | high | use symbols in the descriptors (`DW SOF/SEG`, the number from a label difference). **Fixed: `kwp_can_svc_table` and `kwp_kline_svc_table`. The record lists are between labels. The number of records comes from the label difference. The tasks use the descriptors by name. `inc/tables.inc` checks the addresses.** |
| K16 | session `90h` (CAN) | It is not a standard session. It is the only CAN session with 30h I/O control and the OBD modes. Its P3 is 5000. We do not know its purpose. | — | open question |
| K17 | `bsw/*.c`, the slots of the application interface table (`0xA0410`–`0xA0492`) | The bootloader C code calls the slots by number (`FN(0xA0434UL)`, 30 uses in 7 files). The slot addresses are fixed (section `S_A040C` AT `0A040CH`). Thus, the numbers are correct. But the numbers do not show which function is in each slot. | high | **Fixed:** a label for each slot in `sys_spin.a66` (`app_if_*`) and its name in `inc/tables.inc`. The build compares them. The bootloader C uses the names (`FN(app_if_tp_send__addr)`); no slot number is left in `bsw/*.c`. |

## KWP transports ([kwp-transports.md](kwp-transports.md))

| # | location | finding | confidence | proposal |
|---|---|---|---|---|
| T1 | `0E76Bh`, `0E76Ch` (`kwp_resp_state_timer_prev`, `kwp_resp_state_timer`); `RST`/`RST_PREV`/`TIMER` in `boot_kline_sm.c`, `boot_kwp_tick.c`, `boot_kwp_resp.c` | These bytes are not a timer. They are the **target and source addresses** of the K-Line header. The K-Line state machine reads them in states 2 and 3 and sends them in states 9 and 10. `restart_timer()` made the response addresses: the target is the source of the request, and the source is `11h` (this ECU). `0E76Ah` and `0E76Dh` are the format byte and the length byte. | high | **Fixed:** `kwp_hdr_tgt`, `kwp_hdr_src`, `kwp_hdr_fmt`, `kwp_hdr_len`; the C macros `HDR_TGT`, `HDR_SRC`; `resp_addresses()`. |
| T2 | `boot_kwp_tick.c`, two comments | "a request half read" was the **checksum** check (the calculated sum against the received byte). "the request's echo isn't the one sent" was the **address** check (`11h` physical, `10h` functional, `FFh`). | high | **Fixed:** the comments. |
| T3 | `boot_kline_sm.c` state 7, `boot_kwp_tick.c` `fast_baud` | The comments said "the programming session's 300000 baud". The code sets 300000 baud after **each** request, for the P2min wait. It sets the session rate again before the first response byte. The purpose of the 300000-baud wait is not known. | high (the behaviour), unknown (the purpose) | **Fixed:** the comments. The purpose stays an open question. |
| T4 | `BL_Kline_InitBaud_Default`, the "wake byte 0E0H" | The default rate `0F0h` is 240 baud. At this rate, the ISO 14230 fast-init wake-up pattern (25 ms low) reads as `E0h`. The comments did not say this. | high | **Fixed:** the comments in `boot_kline_drv.c`, `boot_kline_sm.c`, `comm_kline.a66`. |
| T5 | transport records, +4 (a word: 6, 6, 1) and +6 | The transport loads +4 into the mailbox timer, which `CommObj_Tp_Dispatch` decreases each 5 ms. Thus, the time-outs are possibly 30 ms (channels 0 and 1) and 5 ms (channel 2). ISO 15765 N_Bs and N_Cr are 1000 ms. We did not examine which time-out these values control. | low | examine `CommObj_Tp_Dispatch` and the timer users; compare with a tester that pauses between frames |

## Architecture ([architecture.md](architecture.md))

| # | location | finding | confidence | proposal |
|---|---|---|---|---|
| A1 | `asw/sys/sys_stack.a66` `Push_To_System_Stack` | It pushes R5:R4 and returns through them. Thus, it is a **far call through R5:R4**. It is the application copy of `rt_callfar_via_r5r4` in page 0. The scheduler calls each task through it. | high | rename to `App_CallFar_R5R4`. **Fixed: `App_CallFar_R5R4`.** |
| A2 | `can_sched_flags0/1/2` (RAM `0FDB0H`…) | These are the **interrupt-deferred events**: pending, overrun and enable mask. The crank interrupts set bits 15 and 14. The scheduler events set bit 13. The CAN2 driver sets bit 12. The serial port sets bits 11–8. Only one source is CAN. | high | rename to `irq_evt_pending`, `irq_evt_overrun`, `irq_evt_enable` **Fixed:** `irq_evt_pending`, `irq_evt_overrun`, `irq_evt_enable`. |
| A3 | `bsw/bootloader.a66` cstart | The reset code reads the words at linear `0x4FFF0` (page 13H:3FF0H). Through the 512 KB mirror, this is the flash address **`0xCFFF0`**, in the movable code of the application. If the words are `A55Ah C956h`, the code jumps to `0x48004` (≡ `0xC8004`) **and does no other check**. The old comment said "0x3ff0". This was not correct. At this time, the bytes are erased. A layout change can put these four bytes at this address. Then the ECU jumps into the application at reset. | high (the address), unknown (the purpose) | The comment is correct now. **Proposal:** a build check that fails if `image[0x4FFF0:0x4FFF4] == 5A A5 56 C9`, or keep `0xCFFF0`–`0xCFFF3` erased in `layout.txt` **Fixed:** `tools/build.py` stops the build if `0xCFFF0` holds `A55Ah C956h` (file offset `0x4FFF0`). |
| A4 | security-access penalty | The application counts the penalty each 1 s (task 37h at the 1 s level). The bootloader counts it each 2 s. Thus, the same 10-tick delay is **10 s in the application and 20 s in the bootloader**. | high | document only (`bootloader.md`) |
| A5 | flag words with the name of their first user: `smartra_comms_status`, `lv_err_com_resp_imob`, `ccp_engine_flags` | `smartra_comms_status` bits 0, 1, 3 and 6 are injection and ignition state (`sys_ti`, `sys_t4`, `sys_cap`). Bits 13–15 are for the SMARTRA. The scheduler sets `lv_err_com_resp_imob` bit 7 on each tick. Bit 15 of this word contains a crank error. `ccp_engine_flags` bits 1 and 5 control the crank interrupts. | high (the uses), medium (the meanings) | **Fixed:** `flags_fd5c`, `flags_fd5e`, `flags_fd60`; named bits such as `igc_a_on`, `smartra_tx`, `adc_idle`, `crk_sync`, `ccp_store_pend`, `can2_msg_ena`. The words have neutral names by address now; a bit with an A2L name keeps it (an `EQU` member), the others have `BIT` names in `zone_syms.inc`, and the code uses `FLAG`/`PUTFLAG`/`GETFLAG` and the `BIT` symbols. Image and A2L unchanged. Not named (purpose not clear): `flags_fd60` bits 1 and 4. |
| A6 | `asw/comm/comm_pwm3.a66`, `comm_pwm3_rst.c` | These files are in `comm/`. But they contain the vehicle speed captures, the software PWM outputs (purge valve, MAF output, immobiliser lamp, O2 heaters), the knock IC commands and the timer overflow counts. None of these items is communication. | high | move to `sys/` (for example `sys_ccpwm.a66`) **Fixed:** `asw/sys/sys_ccpwm.a66`, `asw/sys/sys_ccpwm_rst.c` (section `S_SYS_CCPWM`), test `tests/diff/test_sys_ccpwm_rst.py`. |
| A7 | event table `0xA2324` | It has only 8 entries (bits 15–8). Other data follows the table. Thus, you cannot use bits 7–0 if you do not move the table. | high | document only |

## Calibration and maps ([maps-and-runtime.md](maps-and-runtime.md))

| # | location | finding | confidence | proposal |
|---|---|---|---|---|
| M1 | `cal/cal.inc`, the size comments of 92 word axes | They said "N byte(s), axis: length byte + k breakpoints". A word axis starts with a length **word**. Example: `ldp_maf_ip_er_std_thd` is `08 00`, then 8 words, 18 bytes. The A2L was correct (`NO_AXIS_PTS_X … UWORD`). Only the comments were not correct. | high | **Fixed:** "2+2k byte(s), axis: length word + k breakpoints". |
| M2 | byte-axis lookups | A byte axis uses only the **low byte** of its input (`ip.h`: `x &= 0xFF`). Thus, an input above 255 wraps. It does not stop at the last breakpoint. If a caller gives a word and does not scale or limit it, the lookup uses an incorrect breakpoint. `ti_cast` gives `vo` (a word) to a byte axis of a 3D lookup. | high (the mechanism), not examined (which callers have the problem) | **Examined:** `tools/check_byte_axes.py` compiles all C against a copy of `rt.h` that refuses a wider byte-axis input. 5 calls remain (`ti_cast.c` `vo`, at most 173 with this calibration; `mis_crank_seg >> 5` three times, wraps from 8192 rpm; `teg_cold.c` `load`, bytes). No code change: the behaviour is the OEM's. No assembly module calls these lookups now. See [maps-and-runtime.md](maps-and-runtime.md). The earlier note on `ti_cast` was about the right call. |
| M3 | `cal/cal.inc`, the `*_pts` labels (287) | These labels have the mark "[OpenGK inferred axis]". Each one points to the first breakpoint of an axis. No code and no A2L entry uses them. | high | **Kept** (owner decision): they cause no problem. |
| M4 | `ldpm_tco_st_accin_dly_4` and other "used by ip_…" comments | The comment gives `ip_accin_dly_4`, but the table is `id_accin_dly_4__tco_st`. Thus, the "used by" lists do not always agree with the labels. | medium | **Fixed:** the lists come from the `x=`/`y=` references of the `;@a2l` lines now: 26 corrected (most missed the `id_` tables at a breakpoint), 32 axes without a list have one, 22 `_pts` notes corrected. |

## CAN ([can-bus.md](can-bus.md))

| # | location | finding | confidence | proposal |
|---|---|---|---|---|
| C1 | `zone_syms.inc`, 438 flag words with the description "member of c_…" | The OEM A2L describes each flag word with the list of its bits, in bit order. Example: `lv_cam_err` (`0FD7Ah`, mask `40h`) is "member of c_lv_tps_err_lv_tps_plaus_err_lv_maf_err_lv_maf_plaus_err_lv_maf_dif_diag_ch_int_err_lv_crk_err_lv_cam_err_lv_vs_err". Thus, bit 0 is `lv_tps_err`, bit 1 `lv_tps_plaus_err`, bit 2 `lv_maf_err` … bit 6 `lv_cam_err`, bit 7 `lv_vs_err`. `comm_can1.c` agrees: it uses bits 0/1 as TPS faults, bits 2/3 as MAF faults and bit 5 as a crank fault. The word has the name of one bit only. Thus, code such as `TST(lv_cam_err, 1)` hides that it is a TPS fault. This also explains A5. | high (the order, examined on one word with the code) | **Fixed (different method):** each member of a flag word is already a `zone_syms.inc` symbol at the word's address, with its own mask (the list order does **not** give the bit: `lv_er_std_fdout` is bit 4 at list index 3). `gen_c_headers.py` now gives each flag `name__word` and `name__bit`, and `bits.h` has `FLAG(m)`, `GETFLAG(m)`, `PUTFLAG(v, m)`, which expand to the old form. 1161 `TST` and 390 `_putbit` uses in 172 files use the flag names now (example: `TST(lv_cam_err, 1)` is `FLAG(lv_tps_plaus_err)`). Uses through local aliases (`#define ASR U16(lv_asr_req)`) and the assembly are not converted. |
| C2 | `zone_syms.inc` `can1_rx_b1` … `can1_rx_b7` | `can1_rx_b1` was data byte **0**. The buffer starts at `0F83Ch` with the configuration byte, then data bytes 0–7. The transmit names (`can1_tx_b0` …) start at 0. The last data byte (`0F844h`) had no name. | high | **Fixed:** `can1_rx_cfg`, `can1_rx_d0` … `can1_rx_d7`; `RX(n)` in `comm_can1.c` is data byte n. |
| C3 | CAN2 descriptor table `0xA2378`, message table `0xA23C8` | Both tables have exactly 8 entries. The code uses the number 8 in its loops. Thus, you cannot add a CAN2 message without moving data and changing the code. | high | **Fixed:** the counts come from the label differences (`CAN2_N_DESC`, `CAN2_N_MSG`); the descriptors and messages are written with labels (`can2_desc_*`, `can2_msg_*`) and expressions (the identifier, the object, the near pointers `POF label + 4000H`, the queue head), image unchanged; the message states' RAM is checked at build time (`can2_states_fit`). The only manual step left is moving the states to free RAM for a ninth message. [can-bus.md](can-bus.md) has the steps. |
| C4 | `asw/can1.a66` comment of `CAN1_Rx_ReadObject` | The comment said "Gates on C1MCRn MSGVAL". Bits 9–8 of the message control register are NEWDAT. The function also clears NEWDAT and copies a second time if a new frame came during the copy. | high | **Fixed:** the comment. |
| C5 | `comm_can1.c` macro `PROG` | It was `kwp_prog_flags` bit 8. KWP `28h` DisableNormalMessageTransmission sets this bit, and `29h` clears it. It is not related to programming. | high | **Fixed:** `TX_OFF`, with a comment. |
| C6 | the two CAN controllers | We do not know if CAN1 and CAN2 connect to the same wires. | — | **Answered from the schematic** (`ecu-reverse-engineering/5wy19`): one PCA82C250 transceiver, RXD to P4.7, TXD from P4.6 through a 74HC08 gate; both controllers write `0100h` to their port register (`C1IR` renamed `C1PCIR`), so both use these pins: one bus. [can-bus.md](can-bus.md). The meaning of the value 0100h is from the board, not from the C167CS manual (not at hand). |

## CCP ([ccp.md](ccp.md))

| # | location | finding | confidence | proposal |
|---|---|---|---|---|
| P1 | `CCP_Set_S_Status`, `CCP_Flash_Store` | With CAL unlocked, STORE or RESUME makes the power-down erase the calibration sector. RESUME also erases the bootloader sector (`0x88000`). No code examines if the CS2 RAM is installed. The README already has a warning. | high (code), not tested on an ECU | **Closed, not a problem** (owner, confirmed in the simulator): `CCP_Start` offers CAL only if the start-up RAM test passed (`bl_selftest` bit 14 clear). The production board (`5wy19`, no RAM on CS2) gives `ccp_res_avail` 02h, DAQ only, so STORE and RESUME cannot be armed; the development unit (`5wy19_dev`, 128 KB SRAM on CS2) gives 43h. The finding's "no code examines the RAM" was wrong; README and ccp.md corrected. |
| P2 | `CCP_Upload`, `CCP_Short_Up` | An address outside all regions is readable without a resource: `CCP_Find_Region` returns 0, and the access is permitted. Thus, after `CONNECT`, a tool can read the full flash (application, bootloader, page 0) and all RAM. The seed is constant and all keys are accepted, so the regions protect nothing in practice. | high | **Kept, intended** (owner): reading all memory over CCP is a wanted feature. |
| P3 | `asw/hi/hi_iga.c` `Build_DAQ_SignalList` | It is not a DAQ function. It is the task batch of one crank segment (event bit 15): it puts the ignition, injection, knock and segment-DAQ tasks in the high and middle rings. | high | **Fixed:** `Queue_Segment_Tasks`. |
| P4 | `kwp_cebe`, `kwp_cec0` | Only `CCP_Disconnect` touches them (it clears them). They are not KWP data. | high | **Fixed:** `ccp_cebe`, `ccp_cec0`. Their meaning is still not known. |
| P5 | `lv_cp_act` bits 2, 3, 4 | CCP uses these bits: bit 2 the region flag, bit 3 "RSW write" (ACTION_SERVICE `13h`), bit 4 "programming ready" (ACTION_SERVICE `12h`). The word has the name of a canister purge bit (see C1). | high | **Fixed:** `flags_fd3a`; `ccp_region_flag`, `ccp_rsw_write`, `ccp_eng_idle`, and the purge's own bits (`cp_hold_lam` … `cp_new`). The words have neutral names by address now; a bit with an A2L name keeps it (an `EQU` member), the others have `BIT` names in `zone_syms.inc`, and the code uses `FLAG`/`PUTFLAG`/`GETFLAG` and the `BIT` symbols. Image and A2L unchanged. |
| P6 | `CCP_Seed` | It sets `lv_ch` bit 2 each time that it makes a seed. We do not know what bit 2 of this word controls. | low | examine the readers of `lv_ch` bit 2 |
| P7 | `RSW_Write` (`sys_sub32.a66`) | It accepts targets `082000h`–`087FFFh`, but maps CS2 with `ADDRSEL2 = 0821h`, an 8 KB window (`082000h`–`083FFFh`). Writes at `084000h` and above go to the flash as plain bus writes, which the flash ignores. Tested in the simulator (`5wy19_dev`). | high | document only (ccp.md); a correction (`0803h`, 32 KB at `080000h`, would also cover the boot code at `080000h`–`081FFFh`) needs a decision |

## OBD services ([obd-services.md](obd-services.md))

| # | location | finding | confidence | proposal |
|---|---|---|---|---|
| O1 | `asw/dtc/dtc_adaptive.c` `Reset_Adaptive_LearnedValues`, `asw/comm/comm_records.c` `KWP_ClearLearnedValues` | They do not reset adaptations. They clear the full fault memory, the freeze frames, the state of each DTC, the readiness, the OBD status and the IUMPR monitor states. OBD mode 04 and KWP `14h` use them. The comments said "the learned values' reset". | high | **Fixed:** `DTC_Clear_FaultMemory`, `KWP_OBD_ClearDiagInfo`; the comments in `comm_records.c`, `comm_nrc.c`, `comm_process.c`, `dtc_adaptive.c`, `sys_stack.a66` and two tests. |
| O2 | `asw/comm/comm_nrc.c` `Compare_r9_to_0xff00_return_rl6_xFE_xFD_or_xFF` | The name described the instructions, not the function: it is the group check and the clear of KWP `14h`. | high | **Fixed:** `KWP_SID14_ClearGroup`. |
| O3 | `asw/comm/comm_m01.c` `OBD_M01_PID3E_CatTemp_B2S1` | In SAE J1979, PID `3Eh` is catalyst temperature **bank 1 sensor 2**. `3Dh` is bank 2 sensor 1. | high | **Fixed:** `OBD_M01_PID3E_CatTemp_B1S2`. |
| O4 | `asw/rbm/rbm_tmp.c` `OBD_Mode09_CountItems` | It counts nothing. It makes the 32-byte IUMPR record of mode 09 type `08` and always returns 0. Thus, the `FDh` path in `OBD_Build_Mode09_Status` never occurs. (If it did occur, `KWP_OBD_Mode06_09` would use `FDh` as a length.) | high | **Fixed:** `OBD_Mode09_Build_IUMPR`; the comment in `comm_scale.c`. |

## Bootloader ([bootloader.md](bootloader.md))

| # | location | finding | confidence | proposal |
|---|---|---|---|---|
| B1 | RAM `0C18Dh` (`mtos_driver_state`; `MTOS_STATE`, `MTOS_DRIVER` in `boot_kwp_dl.c`, `boot_routines.c`, `boot_flash.c`, `boot_session.c`) | It is not a state of an MTOS driver. `BL_Flash_ClassifyOpAddrRange` writes the class of the download range there: 0 refused, 1 application, 2 calibration, 3 boot info. The download substate (`0E7C4h`) is 1 for the calibration and 2 for the application; the comment said "an MTOS image into RAM". | high | **Fixed:** `bl_dl_area`, `DL_AREA`; the comments. |
| B2 | `boot_routines.c`, the comments of `31 00`/`31 01` and `BL_Routine_EraseOrInit` | They said "the erase of bank 10's/9's header region", and the file header had the two banks the wrong way round. `31 00` erases the full application (`0xA0000`–`0xFFFFF`, six sectors); `31 01` erases the calibration sector (`0x90000`). Each first clears the validity mark. | high | **Fixed:** the comments. |
| B3 | `KWP_BL_SID_37_RequestTransferExit` | It examines `SIZE_LO \| SIZE_HI`, but not `SIZE_MID`. Thus, if a multiple of 256 bytes remains (for example `000100h`), the ECU accepts the exit. The assembly does the same. The final `31 02` CRC check still finds an incomplete download. | high | document only; a correction changes the image |
| B4 | `boot_kwp_dl.c` `prog_session()`, `boot_flash.c` `PROG_SESSION` | They examine the engine state (`st_eng_pwr` 0 or 5), not the session. | high | **Fixed:** `engine_idle()`, `ENG_STATE`. |
| B5 | security bytes in page 0 | The seeds and keys are constant bytes in flash (`0x3E01`–`0x3E04`, `0x3F5C`–`0x3F63`). `23h` reads page 0 only with the Siemens level. But CCP UPLOAD reads all addresses outside its regions without security (P2), page 0 included. Thus, a CCP tool can read the Hyundai key, then unlock the programming services. | high | **Kept, intended** (owner): reading all memory over CCP is a wanted feature. |
| B6 | `31 04`, `31 05`, `3B FA` | These write to page 0: the fuse bytes (to `00h`) and the Hyundai seed and key. A flash bit changes only from 1 to 0. Thus, these changes are permanent until the boot sector is erased. | high | document only (done) |

## Crank and cam ([crank-cam-sync.md](crank-cam-sync.md))

| # | location | finding | confidence | proposal |
|---|---|---|---|---|
| Y1 | `idx_knk_load_zone`, `ctr_cyl_knk` (from `seg_tab` in `Calc_Seg_Timing`) | `seg_tab` is the rotating list `1 2 3 0 1 2`. Thus, `idx_knk_load_zone` = (segment + 1) mod 4 and `ctr_cyl_knk` = (segment + 2) mod 4. The names say "knock load zone" and "knock cylinder counter", but the values are segment numbers. The knock window code (`knk_iga.c`) and `Queue_Segment_Tasks` use the first one to select per segment. The `seg_tab` comment says "its knock zone, cylinder and previous segment". | medium | **Fixed:** `seg_next` (the next segment: it selects the knock window and some segment tasks) and `cyl_knk` (the cylinder of the knock and coil checks; `knk_iga.c` and `igc.c` use it as the cylinder number, not as a counter). The `seg_tab` comment is correct now. |
| Y2 | `asw/cycnr.c` | The file has the O2 sensor response diagnoses of bank 1, not a cycle number. | high | **Fixed:** `asw/lam/lam_resp_diag.c` (test `test_lam_resp_diag.py`). |

## Air path ([air-path-and-load.md](air-path-and-load.md))

| # | location | finding | confidence | proposal |
|---|---|---|---|---|
| L1 | `asw/maf/maf_s632.a66` | It contained only `Prepare_BL_Entry`, the hand-over to the bootloader. It has no relation to the MAF. | high | **Fixed:** `asw/sys/sys_bl_entry.a66`, section `S_SYS_BL_ENTRY`. |
| L2 | `lv_cp_set_close` bit 14 | `Calc_MAF_Variables` uses this bit to select the measured air mass (set) or the model (clear). The word has the name of a canister purge bit (see C1). | high (the use) | **Fixed:** `flags_fd40`; the bit is `lv_maf_ctl`. The words have neutral names by address now; a bit with an A2L name keeps it (an `EQU` member), the others have `BIT` names in `zone_syms.inc`, and the code uses `FLAG`/`PUTFLAG`/`GETFLAG` and the `BIT` symbols. Image and A2L unchanged. See also E2. |

## IVVT ([ivvt.md](ivvt.md))

| # | location | finding | confidence | proposal |
|---|---|---|---|---|
| V1 | 55 C files (example: `ivvt_transition.c` `IP2D(0x4528)`, `vo.c` `IP3D(0x470C)`) | 168 map descriptors in page 28h are used by their address, not by a name. This breaks the rule "no raw addresses" of the README. The descriptors are in `data_0xa0500.a66` as `DW POF x, PAG x`, so the map that each one points to is known. Example: `0x4528` (`0xA0528`) is `ip_toil_max_ivvt` over `ldpm_n_32_3_ivvt`. | high | **Fixed:** 166 descriptors got a label named after their map (for example `ip2d_toil_max_ivvt`) in `data_0xa0500.a66` and a line in `inc/tables.inc`. The C uses `IP2D(name__near)`; no descriptor number is left. Note: the older hand-made name `ip3d_cam_meas_max` points to the map `ip_cyc_min_adh_ivvt`; it was kept. |
| V2 | `asw/ivvt/ivvt_inci.c` comment | It named `ivvt_elec.a66`, which no longer exists. | high | **Fixed:** `ivvt_meas.c (was ivvt_elec.a66)`. |

## Fuel injection ([fuel-injection.md](fuel-injection.md))

| # | location | finding | confidence | proposal |
|---|---|---|---|---|
| F1 | `asw/comm/comm_can1.c` `Calc_TI_AS` | The after-start injection times are in the CAN1 module. They have no relation to CAN. To move a function to a different file changes the module sizes and the layout. Thus, the image is then not byte-identical. | high | **Fixed:** `asw/ti/ti_cast.c`. The image changed (new layout); the A2L did not, and the full difftest, `make kwp` and `make ccp` pass. |
| F2 | `asw/fcut.c` | The file is the engine speed limiter (a PI torque limit), not a fuel cut-off. | high | **Fixed:** `asw/n_max.c` (test `test_n_max.py`). |
| F3 | `lv_act_cle_slv_ivvt` | The speed limiter uses bits 2–7, and the torque reserve uses bits 12–14. The word has the name of one IVVT bit (see C1). | high (the uses) | **Fixed:** `flags_fd0e`; its bits all have A2L names (`lv_n_max`, `lv_tq_add_req` …). The words have neutral names by address now; a bit with an A2L name keeps it (an `EQU` member), the others have `BIT` names in `zone_syms.inc`, and the code uses `FLAG`/`PUTFLAG`/`GETFLAG` and the `BIT` symbols. Image and A2L unchanged. |

## Torque structure ([torque-structure.md](torque-structure.md))

| # | location | finding | confidence | proposal |
|---|---|---|---|---|
| Q1 | `asw/driv.c` | Besides the driver request, it has the temperature model of the IVVT solenoid. | high | **Fixed:** new `asw/ivvt/ivvt_tmag.c`. The image changed (new layout); the A2L did not, and the full difftest, `make kwp` and `make ccp` pass. |
| Q2 | `asw/red.c` | Besides the charge reduction factors, it has the battery voltage DTCs (records `0D63Ah`, `0D648h`). | high | **Fixed:** new `asw/vb.c`. The image changed (new layout); the A2L did not, and the full difftest, `make kwp` and `make ccp` pass. |
| Q3 | `docs/firmware/architecture.md` | The article did not give the overflow bit of the high ring (`sched_flags` bit 1). | high | **Fixed.** |

## Idle speed ([idle-speed.md](idle-speed.md))

| # | location | finding | confidence | proposal |
|---|---|---|---|---|
| I1 | `asw/sys/sys_adjust.c` `IVVT_Hold_Adjust`, `IVVT_Hold_Adjust_2` | They set up (or stop) all four channels of the PWM module and the CAPCOM outputs (O2 heaters, purge valve, MAF output, immobiliser lamp) at start and at shut-down. Only one of these outputs is the IVVT valve. | high | **Fixed:** `Outputs_Start`, `Outputs_Off`. |
| I2 | `asw/tpspwm.c` | "Throttle actuator PWM output". We did not examine if this ECU drives a throttle actuator, or if the name is incorrect. | low | **Fixed:** PWM channel 2 (P7.2) drives an open-collector stage (BC846) to connector pin b33, "TPS PWM Out" in the schematic: the throttle position as a signal (5 % at idle, up to 86 % wide open) for the idle air control valve (owner), not an actuator drive. The `tpspwm.c` header corrected. |

## EVAP ([evap-purge.md](evap-purge.md))

| # | location | finding | confidence | proposal |
|---|---|---|---|---|
| E1 | `lv_fcut_fast` bits 6–12, 14 | The purge state machine (`cp_purge.c`, `cp_purge_3.c`) and the solenoid (`cps.c`) use these bits. The word has the name of a fuel cut-off bit (see C1). | high (the uses) | **Fixed:** `flags_fd10`; new `acp_grd_high`, `cps_odd_call`, `dist_mil_cnt`. `Calc_Fcut_State` (the distance with the MIL on) is `Calc_Dist_MIL_On`. The words have neutral names by address now; a bit with an A2L name keeps it (an `EQU` member), the others have `BIT` names in `zone_syms.inc`, and the code uses `FLAG`/`PUTFLAG`/`GETFLAG` and the `BIT` symbols. Image and A2L unchanged. Not named: bit 12 (only cleared). |
| E2 | `lv_cp_set_close` bits 0 and 9; `CanPurge_Set_Close`, `_2`, `_3`, `_4`; `Set_lv_cp_set_close`, `SetBits_lv_cp_set_close` | The word's name made the code and the articles say "the purge valve closes". The purge code does not read bits 0 or 9. Bit 0 (`lv_is_ad_inh_obd`) stops the idle adaptation on coil, cam, lambda, CAN or purge valve faults; bit 9 (`lv_lam_stop_intr`) stops the lambda closed loop on a wall-film excess. The six functions had names from the word, not from what they do. | high | **Fixed:** `Calc_IS_AD_Inh`, `Calc_Lam_TCO_Release`, `Calc_Lam_Release`, `Reset_LS_Ready`, `LamCtl_Open`, `Set_lv_t_min_ls`; the comments and idle-speed.md, lambda-control.md and evap-purge.md corrected. The only purge hold from this word is `lam_lim_vls_diag` (bit 7). |

## DTC manager ([dtc-manager.md](dtc-manager.md))

| # | location | finding | confidence | proposal |
|---|---|---|---|---|
| D1 | 57 calls of `DTC_Update_*` | They give the record and the descriptor as numbers, for example `DTC_Update_Debounced(0xD3E0, 0x56FE, …)`. The README convention has names for DTC records (`dtc_rec_…`, `dtc_done_…`), but the calls do not use them. The descriptors (22 bytes in `dtc_desc`) have no names. | high | **Fixed:** for DTC index i, the record is `dtc_rec_<name>` (`zone_syms.inc`, at `0D0D0h` + 14 × i) and the descriptor `DTC_DESC(DTC_ID_<NAME>)` (`asw/dtc/dtc.h`). The name comes from the existing `dtc_done_<name>`, or from the P-code. 85 DTCs are named; no record or descriptor number is left in the C (direct calls, macro arguments and loops in 36 files). |

## NVM ([nvm-and-adaptations.md](nvm-and-adaptations.md))

| # | location | finding | confidence | proposal |
|---|---|---|---|---|
| N1 | `xor_routine` (`asw/comm/comm_crc.c`), 54 files | It is a reflected CRC-16 (polynomial A001h, start 0Fh), not an XOR. | high | **Fixed:** `nvm_crc16`. |

## Immobiliser ([immobilizer.md](immobilizer.md))

| # | location | finding | confidence | proposal |
|---|---|---|---|---|
| G1 | `lv_conf_mis` bit 8, `bl_mode_status_flags` bit 4 | Both mean "the immobiliser is not active". `bl_mode_status_flags` is the bootloader flag word, but only the application uses bit 4. | high | **Fixed:** `flags_fd8e` (`lv_conf_imob` is bit 8) and `bl_imob_inactive` (`bl_mode_status_flags` bit 4); the configuration bits are `conf_lam_fitted`, `conf_cat_eff_on`, `conf_tcs_seen`, `conf_fmy_obd`, `conf_mil_on`, `conf_done` and others. The words have neutral names by address now; a bit with an A2L name keeps it (an `EQU` member), the others have `BIT` names in `zone_syms.inc`, and the code uses `FLAG`/`PUTFLAG`/`GETFLAG` and the `BIT` symbols. Image and A2L unchanged. |

## Thermal ([thermal.md](thermal.md))

| # | location | finding | confidence | proposal |
|---|---|---|---|---|
| H1 | `asw/tia.c` | The file also has the coolant temperature acquisition (`Acq_TCO_Mes`), its substitute model and DTCs. | high | **Fixed:** new `asw/tco_mes.c`, next to `tia.c` in the layout (the function is near); test `test_tco_mes.py`. The image changed (new layout); the A2L did not, and the full difftest, `make kwp` and `make ccp` pass. |
| H2 | `asw/maf/maf_dif.c` | It also has the torque loss of the cooling fan (`Calc_TQ_Loss_ECF`) and `Reset_Eng_State`. | high | **Fixed:** `Calc_TQ_Loss_ECF` in `asw/cfa.c`, `Reset_Eng_State` in `asw/maf/maf_pu.c`. The image changed (new layout); the A2L did not, and the full difftest, `make kwp` and `make ccp` pass. |
| H3 | `lv_err_pres_mwss` | The thermostat diagnosis (bits 4–9) and the oil stuck check (bit 13) use this word. It has the name of a wheel speed sensor bit (see C1). | high (the uses) | **Fixed:** `flags_fd18`; new `lsh_down_obd2_err`, `tam_min_diagcp_act`, `tam_chg`. The words have neutral names by address now; a bit with an A2L name keeps it (an `EQU` member), the others have `BIT` names in `zone_syms.inc`, and the code uses `FLAG`/`PUTFLAG`/`GETFLAG` and the `BIT` symbols. Image and A2L unchanged. See also H4. |
| H4 | `th_thermostat.c` `passed()`, thermal.md | The result flag `lv_err_th_det` (bit 5) was described as "passed" and bit 7 as "failed". The code sets bit 5 when the coolant model gets to the opening temperature before the measured coolant: that is the fault (the A2L name is correct). Bit 7 (`lv_th_diag_inh`) is set only when the drive was outside the conditions. | high | **Fixed:** the helper is `judged(fault)`; the header and thermal.md corrected. |

## Vehicle inputs ([vehicle-inputs.md](vehicle-inputs.md))

| # | location | finding | confidence | proposal |
|---|---|---|---|---|
| W1 | `asw/vs/` | `vs_max.c` has the stuck-in-range diagnosis of the temperature sensors (DTC records `0D194h`, `0D1A2h`). `vs_seq.c` has a task sequence and the engine speed limit in limp-home. The vehicle speed itself is in `asw/tps/tps_vs.c`. | high | **Partly fixed:** `vs_max.c` is `asw/stuck/stuck_temp.c` now, its declarations in `stuck/stuck.h` (test `test_stuck_temp.py`). `vs_seq.c` stays in `vs/`: it has the vehicle speed's rough-road value (`Calc_VS_RR`) besides its task sequence. |
| W2 | `asw/di.c` | It is the relative flow of the canister purge (`CanPurge_Calc_RelFlow`) and its interruption state machine. | high | **Fixed:** `asw/cp/cp_flow.c`; the tests `test_cp_flow.py` and `test_cp_flow_rel.py` (was `test_di.py`). |

