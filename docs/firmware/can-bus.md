# CAN: the two controllers and their messages

This article describes the two CAN controllers of the ECU and the messages on them.
It also tells you how to add a message that the ECU sends or receives.

The diagnostic transport on CAN (ISO 15765) is in [kwp-transports.md](kwp-transports.md).
The CCP protocol is in `ccp.md`.

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.

## The two controllers

| | CAN1 | CAN2 |
|---|---|---|
| registers | `0EF00h` | `0EE00h` |
| use | the powertrain messages: TCU, TCS, ABS | CCP and KWP diagnostics |
| bit timing | `BTR = 3601h`: 500 kbit/s (calculated for 24 MHz) | `BTR = 3601h`: 500 kbit/s (calculated for 24 MHz) |
| software | one module, `asw/comm/comm_can1.c` and `asw/can1.a66` | a stack of four layers, `asw/comm/comm_can2_*.c`, `comm_build.c` |
| message objects | 15, from the template `can1_obj_template` | 15, from the 8 descriptors in `can2_drv_desc` |
| rate | `CAN1_Periodic_Task`, each 10 ms | event-driven (interrupt → event bit 12 → `Can2_Isr_Task`) |

**The two controllers are on the same bus.**
The 5WY19 board has one CAN transceiver (PCA82C250, connector pins a7 CAN High and a6 CAN Low).
Its RXD goes to P4.7 and its TXD comes from P4.6 (through a 74HC08 gate with its other input at 5 V).
The firmware writes the same value (`0100h`) to `C1PCIR` and `C2PCIR`: the field IPC (bits 8–10) is `001b`, RXD on P4.7 and TXD on P4.6.
The C167CS User's Manual (section 19.7, "Bus Sharing") describes this: when both modules use the same pins, the receive line is shared and the transmit lines are ANDed. Thus, up to 30 message objects operate on one bus.
Thus, the powertrain messages, CCP and the KWP diagnostics share one bus at 500 kbit/s.
An identifier must be unique across both controllers, and a frame that one controller sends, the other controller can also receive.

Both controllers use the acceptance masks `FFFFh`. Thus, a message object receives only its exact identifier.

## CAN1: the powertrain bus

### The messages

`CAN1_Init` copies the 15 message objects from `can1_obj_template` (`0xA10B4`, 16 bytes each) into the controller.

| object | identifier | direction | DLC | partner | content |
|---|---|---|---|---|---|
| 0 | `43Fh` | receive | 8 | TCU | gear, torque request, gearbox oil temperature, turbine speed |
| 1 | `1F0h` | receive | 8 | ABS | wheel speeds |
| 2 | `153h` | receive | 8 | TCS | torque requests (ASR, MSR) |
| 3–9 | — | not used | | | available |
| 10 | `2A0h` | send | 8 | | intake air temperature, OBD (IUMPR) counters |
| 11 | `545h` | send | 4 | | ambient pressure, fuel consumption, battery voltage |
| 12 | `329h` | send | 7 | | multiplexed status, coolant temperature, throttle |
| 13 | `316h` | send | 8 | | engine torque, engine speed, vehicle speed |
| 14 | — | not used | | | the last object has its own mask in the C167; do not use it for a simple message |

`CAN1_Periodic_Task` (task `30h`, 10 ms level) reads and sends all frames. Thus, each frame goes out each 10 ms.

The ECU finds the variant from the bus.
If a TCS frame or a TCU frame comes after the start, the task sets `conf_tcs_seen` (TCS, `flags_fd8e` bit 3) or `lv_conf_tcu_can` (TCU, bit 10).
The task reads these partners only if their bit is set.

The ECU does not send frames in these conditions:

- during the start delay (until `ctr_wdt_service` gets to `0Bh`),
- after KWP `28h` DisableNormalMessageTransmission (`kwp_prog_flags` bit 8; `29h` clears it).

### Received frames

The byte numbers start at 0. `RX(n)` in `comm_can1.c` is data byte n.

**TCU, `43Fh`** (`rx_tcu`):

| byte | bits | content |
|---|---|---|
| 0 | 0–2 | gear (`tar_gc`, `can_gear_tcu`) |
| 0 | 3, 4, 5 | flags to `lv_asr_req` bit 5, `abs_def` bits 6 and 7 |
| 0 | 6–7 | `swi_cc` |
| 1 | 0–3, 4–5 | `g_sel_disp`, `f_tcu` |
| 2 | 0–3 | `tcu_obd` (OBD status of the TCU; it controls DTC P0700) |
| 2 | 4 | flag to `abs_def` bit 3 |
| 3 | | torque request `tqi_tcu_can` → `tqi_gs_req` |
| 4 | | gearbox oil temperature `toil_gb` (`FFh` invalid) |
| 5–6 | | turbine speed: `n_tur_conv = (byte6 << 8 | byte5) >> 2` (`FFFFh` invalid) |

**TCS, `153h`** (`rx_tcs`):

| byte | content |
|---|---|
| 0 | bit 0: ASR request; bit 1: MSR request (if `lc_inh_msr` = 0); bit 7: to `abs_def` bit 5 |
| 1 | bit 0: to `abs_def` bit 12 |
| 2 | `wheel` |
| 3 | ASR torque request `tqi_tcs_can` → `tqi_asr_req` |
| 4 | MSR torque request `tqi_msr_can` → `tqi_msr_req` |
| 5 | slow ASR torque request `tqi_slw_tcs_can` → `tqi_asr_slw_req` |

**ABS, `1F0h`**: bytes 0–3 are the wheel speeds FL, FR, RL, RR (`wheel_fl_tcs` … `wheel_rr_tcs`).

A torque byte uses the standard torque `tq_stnd`: torque = byte × 320 × `tq_stnd` / 256.

If a frame does not come, a counter increases on each call.
At the limit (`c_max_timeout_tcu1`, `c_max_timeout_tcs1`, the byte at `0x90242` for ABS),
the ECU sets the default signals (`CAN1_SetDefault_*`) and a timeout DTC.

### Sent frames

**`316h`** (object 13, `tx_torque_frame`):

| byte | content |
|---|---|
| 0 | bit 0: ignition on; bit 1: crank error; bit 2: TCS torque request plausible; bit 3: `lv_pl` bit 2; bits 4–5: `state_tq_intv`; bit 6: output fault; bit 7: MAF error |
| 1 | indicated torque `tqi_av` |
| 2–3 | engine speed: `n_eng × 4`, little-endian (`FFFFh` if `n_eng` is more than `3FFFh`) |
| 4 | torque `tqi_av_ems` |
| 5 | friction torque (`tq_loss`) |
| 6 | vehicle speed `vs` (`FFh` if the vehicle speed is not valid) |
| 7 | `ratio_tqi_bas_max_stnd` |

**`329h`** (object 12, `tx_status_frame`, 7 bytes):

| byte | content |
|---|---|
| 0 | multiplexed byte. It changes each eighth call (each 80 ms), in the sequence `11h`, `40h`/`4Fh`, `80h` + OBD bits, `C0h` + `tq_stnd`. It goes to the next value only if the ignition is on. |
| 1 | coolant temperature `tco` (`FFh` if not valid) |
| 2 | altitude factor `maf_fac_alti_mmv` |
| 3 | flags: `lv_pl` bit 12, MAF diagnosis flag, `conf_mil_fmy_sam` (bits 2 and up) |
| 4 | 0 |
| 5 | throttle `tps_can`: `20h` closed … `F5h` maximum; `FFh` if not valid |
| 6 | `FFh` |

**`545h`** (object 11, `tx_ambient_frame`, 4 bytes):

| byte | content |
|---|---|
| 0 | bits 3–7: ambient pressure `amp_can`; bit 1: CAN bus-off or OBD fault; bit 2: `lv_conf_imob` (`flags_fd8e` bit 8) |
| 1–2 | fuel consumption (`fco_word_1_`) |
| 3 | battery voltage `vb` |

**`2A0h`** (object 10, `tx_obd_frame`):

| byte | content |
|---|---|
| 0–1 | 0 |
| 2 | intake air temperature `tia` (`FFh` if not valid) |
| 3 | `state_dc_rbm` (bits 0–6); bit 7: catalyst diagnosis inhibited |
| 4–5 | `ctr_igk_cyc_rbm` (IUMPR ignition cycle counter) |
| 6–7 | `ctr_cdn_obd_rbm` (IUMPR general denominator) |

### The DBC file

The build writes a CAN database, `build/out/opengk01.dbc`, next to the A2L. Each release includes it.
It has all the CAN1 frames with their signals, and the CAN2 frames (CCP, KWP) with no signals.
Use it with a CAN tool (for example SavvyCAN or cantools) to decode a bus log.

`tools/gen_dbc.py` makes the file:

- The frame layouts are in the table `FRAMES` in `tools/gen_dbc.py`.
- If a signal is a copy of a RAM variable, the table gives the name of the variable.
  The factor, the offset and the unit then come from the `;@a2l MEASUREMENT` conversion of that variable. Thus, the DBC and the A2L agree.
- The build compares the table with the image: the identifier, the DLC and the direction of each CAN1 object in `can1_obj_template`, and the identifiers in `can2_msg_tab`.
  If they are different, the build stops with `DBC FAILED`.

The DBC uses the byte numbers of this article and the Intel byte order. The torque bytes are a percentage of the standard torque (320 × `tq_stnd`).
Byte 0 of `329h` is a multiplexed signal: bits 6–7 (`StatusMuxId`) select the content of bits 0–5.

### The helper functions (`asw/can1.a66`)

| function | does |
|---|---|
| `CAN1_Rx_ReadObject(k)` | If object k has a new frame (NEWDAT), it clears NEWDAT and copies the configuration byte and the 8 data bytes into `can1_rx_cfg`, `can1_rx_d0` … `can1_rx_d7`. It returns k. If there is no new frame, it returns `FFh`. |
| `CAN1_Tx_SendObject(k)` | It copies the identifier from the template, the configuration byte from `can1_tx_dlc` and the data from `can1_tx_b0` … `can1_tx_b7` into object k. Then it requests the transmission. |

`can1_tx_dlc` is the configuration byte of the C167 message object, not only the DLC:
`DLC << 4 | 8` (bit 3 = transmit). For example, `88h` is 8 bytes, transmit.

### How to add a frame that the ECU sends (CAN1)

1. **Select a free object** from 3 to 9.
2. **Change its template entry** in `can1_obj_template` (`asw/sys/data_0xa0500.a66`).
   An entry has 16 bytes:

   | bytes | value |
   |---|---|
   | 0–1 | message control: `95h 55h` (valid object) |
   | 2–5 | arbitration: `ID >> 3`, `(ID & 7) << 5`, `00h`, `00h` |
   | 6 | configuration: `DLC << 4 | 8` |
   | 7–14 | data: the initial data bytes |
   | 15 | `00h` |

   Example for identifier `5A0h`, 8 bytes: `95h, 55h, B4h, 00h, 00h, 00h, 88h, …`.
3. **Write a function** that fills the frame and sends it:
   ```c
   static void tx_my_frame(void)
   {
       U8(can1_tx_dlc) = 0x88;          /* 8 bytes, transmit */
       TXB(0) = U8(tco);
       TXB(1) = U8(n_32);
       /* ... bytes 2-7 ... */
       CAN1_Tx_SendObject(5);           /* the object from step 1 */
   }
   ```
4. **Call it** in `CAN1_Periodic_Task`, after the other `tx_*_frame` calls, in the block `else if (!TX_OFF)`.
   The frame then goes out each 10 ms. For a slower rate, use a counter.
5. Add the frame and its signals to `FRAMES` in `tools/gen_dbc.py`. If you do not do this, the build stops (`DBC FAILED`).
6. Build the firmware. The image changes. This is correct.
   Use a CAN tool to make sure that the frame is on the bus.

### How to add a frame that the ECU receives (CAN1)

1. **Select a free object** from 3 to 9.
2. **Change its template entry** as above, but with the configuration `DLC << 4` (bit 3 = 0, receive).
   Example for identifier `5B0h`, 8 bytes: `95h, 55h, B6h, 00h, 00h, 00h, 80h, …`.
3. **Read it** in `CAN1_Periodic_Task`:
   ```c
   if (CAN1_Rx_ReadObject(6) == 6) {    /* a new frame in object 6 */
       U8(my_ctr_to) = 0;
       my_value = RX(0) | RX(1) << 8;
   } else if (++U8(my_ctr_to) >= MY_TIMEOUT) {
       /* no frame: use a default value */
   }
   ```
   You need a RAM byte for the counter. Use a free address and give it a name in `zone_syms.inc`.
4. The task runs each 10 ms. If the sender sends faster, the ECU reads only the latest frame.
5. Add the frame and its signals to `FRAMES` in `tools/gen_dbc.py`.

## CAN2: CCP and diagnostics

### The messages

CAN2 has a stack of four layers (from the bottom up):

1. **The driver** (`comm_can2_drv.c`, `comm_can2_tx.c`, `comm_can2_obj.c`): the message objects, the transmit queues, bus-off.
2. **The interaction layer** (`comm_can2_il.c`): 8 messages, each with a state and a notification function.
3. **The network management** (`comm_can2_nm.c`, `comm_can2_nm_2.c`): start, stop, bus-off recovery.
4. **The application events** (`Can2_App_Event`): the notifications to CCP and to the KWP transport.

The layers call each other with a request record (+0 the service, +2 a parameter, +3 the data).

The interaction layer has 8 messages (`can2_msg_tab`, 12 bytes each; each entry has a label, `can2_msg_cro` … `can2_msg_diag_resp`):

| message | identifier | direction | notification | use |
|---|---|---|---|---|
| 0 | `6A0h` | receive | `Can2_CCP_CRO_Received` | CCP command (CRO) |
| 1 | `7E0h` | receive | `Can2_Diag_Rx_Phys` | KWP, physical request |
| 2 | `7DFh` | receive | `Can2_Diag_Rx_Func` | KWP, functional request |
| 3 | `6A1h` | send | (none) | CCP response and events (DTO) |
| 4–6 | `6A2h`–`6A4h` | send | `Can2_CCP_DAQ_Sent` | CCP DAQ lists |
| 7 | `7E8h` | send | `Can2_Diag_Tx_Confirm` | KWP response |

### How to add a CAN2 message

The code calculates the number of messages from the tables:
`CAN2_N_DESC` and `CAN2_N_MSG` (`comm_can2_drv.c`) come from where `can2_drv_desc` and `can2_msg_tab` end.
The tables are written with labels and expressions, so a new entry is a copy of an entry:

```
can2_desc_dto:                                  ; the descriptor
        DW      (6A1H SHR 3) OR ((6A1H AND 7) SHL 13), 0, 0EE10H + 0 * 10H
        DW      POF can2_msg_dto + 4000H, can2_txq_0_ + 0 * 2
...
can2_msg_dto:                                   ; the message
        DB      003H,003H,001H,008H             ; its index, 3 transmit (0 receive), 1, length 8
        DW      0, 0                            ; the notification (SOF, SEG), here none
        DW      1, POF can2_desc_dto + 4000H
```

To add a message, do these steps:

1. Add a descriptor at the end of `can2_drv_desc` and a message at the end of `can2_msg_tab` (`asw/sys/data_0xa0500.a66`).
   Give the descriptor the identifier, a free message object (the controller has 15; this stack uses objects 1–8), and that object's number in the transmit queue head.
   Give the message the next index.
2. The tables move the data after them (`can2_obj_data` and the next tables). Change their addresses in `inc/tables.inc`. The build shows each address that is not correct.
3. Find free RAM for the message states: 8 bytes at `0C512h` hold one byte for each message.
   A ninth message stops the build (`can2_states_fit` in `comm_can2_drv.c`) until you move `can2_msg_state_0_` to free RAM.
   The object map and the transmit queues have a place for all 15 objects.
4. Add the message to `FRAMES` in `tools/gen_dbc.py`.

For messages to other control units, CAN1 is easier (see above).

## Where to find the code

| subject | file |
|---|---|
| CAN1: set-up, frames, timeouts, variant detection | `asw/comm/comm_can1.c` |
| CAN1: read and send one object | `asw/can1.a66` |
| CAN1 template | `asw/sys/data_0xa0500.a66`, `can1_obj_template` |
| CAN2 driver | `asw/comm/comm_can2_drv.c`, `comm_can2_tx.c`, `comm_can2_obj.c` |
| CAN2 interaction layer, `Can2_Init`, `Can2_Isr_Task` | `asw/comm/comm_can2_il.c` |
| CAN2 network management | `asw/comm/comm_can2_nm.c`, `comm_can2_nm_2.c` |
| CAN2 application side (CCP, KWP notifications) | `asw/comm/comm_build.c` |
| CAN2 interrupt | `XP1INT_handler` in `asw/sys/sys_ccpwm.a66` |
| the DBC file | `tools/gen_dbc.py` |
| bootloader CAN | `bsw/boot_can.c`, `bsw/boot_can2_obj.c`, `bsw/boot_can_dispatch.c` |
