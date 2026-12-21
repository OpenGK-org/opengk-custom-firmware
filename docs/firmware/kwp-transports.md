# KWP transports: K-Line and CAN

This article tells you how a KWP2000 request gets from the wire into the request buffer.
It also tells you how the response goes back.
There are two transports:

- **K-Line**, ISO 14230 (KWP2000 on K-Line), on the serial port ASC0.
- **CAN**, ISO 15765 (diagnostics on CAN), on the CAN2 controller.

After the transport has a full request, the two paths are almost the same.
[kwp-dispatcher.md](kwp-dispatcher.md) describes this common part.

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.

## Summary of the differences

| item | K-Line (ISO 14230) | CAN (ISO 15765) |
|---|---|---|
| hardware | ASC0 (serial port), one wire, the ECU reads its own echo | CAN2 controller |
| start of communication | fast-init wake-up pattern, then `81h` StartCommunication | no initialisation |
| addresses | in the header: ECU `11h`, functional `10h`, broadcast `FFh` | in the CAN identifier: `7E0h` physical, `7DFh` functional, `7E8h` response |
| frames | one message is one frame: header, SID, data, checksum | 8-byte CAN frames: single frame, or first frame + consecutive frames |
| maximum length | 255 bytes (length byte) | 255 bytes (the request buffer) |
| integrity | sum checksum (one byte) | the CAN CRC |
| flow control | none | the ECU sends block size 8, STmin 2 ms |
| timing | P2min 25 ms, P2max 50 ms, P3min 55 ms, P3max 5000 ms | P2min 0 (`kwp_timing_thr_a` = 0), P3max (session time-out) |
| baud rate | 10400 by default; `10h` can change it (see below) | fixed by the CAN set-up |
| bootloader code | `boot_kline_sm.c`, `boot_kwp_tick.c`, `boot_kline_drv.c`, `boot_kline_io.c` | `boot_commobj.c`, `boot_kwp_glue.c`, `boot_kwp_entry.c` |
| application task | `KWP_Session_Tick_Task` | `KWP_Process_Req_Task` |
| service tables | `0x610` (bootloader), `kwp_kline_svc_table` | `0x604` (bootloader), `kwp_can_svc_table` |

The two transports use the same request buffer (`0E559h`, 255 bytes, the SID at `0E558h`).
They also use the same timer, `kwp_timing_counter`.
This timer counts milliseconds: `CC26INT_handler` increments it each 1 ms.

## K-Line

### The byte path

1. ASC0 receives a byte. The serial interrupt (`sys_s0_rst.c` or `custom/kwp_fast_rx.a66`)
   acknowledges it and sets an interrupt-deferred event
   (see [architecture.md](architecture.md), bits 11–8).
2. The scheduler loop runs the event function, for example `BL_Kline_OnRxIrq`.
   This function calls the callback of the K-Line channel.
3. The callback calls the protocol state machine, `BL_Kline_KwpProtocol_SM`
   (`bsw/boot_kline_sm.c`, page 0 `236h`). The state machine processes **one byte** for each call.
4. After the checksum, the task `KWP_Session_Tick_Task` (10 ms) calls `KWP_Session_Tick`.
   This function examines the frame, calls the dispatcher (table `0x610`) and starts the response.
5. The state machine sends the response one byte at a time.
   It sends the next byte only after it receives the echo of the last byte.

### Start of communication

The ECU waits at **240 baud** (`0F0h`, `BL_Kline_InitBaud_Default`).
At this rate, the ISO 14230 fast-init wake-up pattern (25 ms low) reads as one byte, `E0h`.

If the state machine receives `E0h` while no session is open (state 0), it does these steps:

1. It sets the UART to **10400 baud** (`28A0h`).
2. It sets the default timing: P2min 25 ms (`kwp_timing_thr_a = 19h`), P3min 55 ms (`kwp_timing_thr_b = 37h`), P3max 5000 ms.
3. It sets the security levels from the fuse bytes and the session index to 0.
4. It goes to state 1 and waits for a request.

The first request must be `81h` StartCommunication.
If the first request is a different SID, `KWP_Session_Tick` sets the session back to the default.
The response to `81h` is `C1 EF 8F` (the key bytes).

### The frame

```
format  [target]  [source]  [length]  SID  data ...  checksum
 1 byte   1 byte    1 byte    1 byte   1 byte          1 byte
```

| byte | content |
|---|---|
| format | bits 7–6: address mode (`00` none, `40h` CARB, `80h` physical, `C0h` functional). Bits 5–0: the length, or 0 if a length byte follows. |
| target, source | only if the address mode is not `00` |
| length | only if bits 5–0 of the format byte are 0 |
| checksum | the sum of all bytes before it, modulo 256 |

The state machine (`BL_Kline_KwpProtocol_SM`) has one state for each part:

| state | waits for | time limit |
|---|---|---|
| 0 | the wake-up byte `E0h` | — |
| 1 | the format byte | between P3min and P3max after the last response |
| 2, 3 | target, source address | 21 ms after the last byte (`15h`) |
| 4 | the length byte | 21 ms |
| 5 | the SID | 21 ms |
| 6 | the data bytes (`BL_Kline_ProtoState6`, assembly) | 21 ms |
| 7 | the checksum | 21 ms |
| 8 | the P2min turnaround: activity on the line delays the response (see [the response](#why-300000-baud-the-ecu-listens-for-a-busy-line)) | — |
| 9–15 | the echo of each response byte | — |

If a byte comes too late, `KWP_Set_TimingCounter_22` stops the frame.

`KWP_Session_Tick` then examines the complete frame:

1. **The checksum.** If the calculated sum is not the same as the received checksum byte,
   the request is ignored. There is no response.
2. **The address.** The ECU accepts these frames only:
   - no address bytes (format `00`),
   - physical (`80h`) to `11h`,
   - functional (`C0h`) to `10h`,
   - CARB or functional (`40h`, `C0h`) to `FFh`.

   The ECU ignores all other frames. There is no response.
3. **The length.** If the request is longer than the buffer, the response is NRC `10h`.

### The response

The response header uses the request addresses in the opposite direction:
the target is the source of the request, and the source is `11h` (this ECU).
`BL_KWP_Build_NegResponse` and `KWP_Build_PosResponse` (`bsw/boot_kwp_resp.c`) set the header.
The address mode in the response is always physical (`80h`) if the request had addresses.

The ECU then waits for **P2min** (25 ms) before it sends the first byte.
During this wait, the UART is set to 300000 baud.
Just before the first byte, `BL_Prog_DeferredResponse_SM` sets the UART back to the session rate.

#### Why 300000 baud: the ECU listens for a busy line

The receiver stays on during the wait, and the 300000-baud setting makes it a fast and sensitive detector of activity on the K-line.
With a 24 MHz CPU, the nearest rate that ASC0 can make is 250000 baud (`S0BG = 2`): one bit is 4 µs, one frame 40 µs.
ASC0 starts a frame at a falling edge and accepts the start bit if it is still low at the middle of the bit (the 7th–9th of 16 samples, C167CS manual, ASC0).
Thus:

| | at the session rate (10417 baud) | at 300000 (250000) baud |
|---|---|---|
| shortest low pulse that starts a frame | about 48 µs | about 2 µs |
| time from the edge to the receive interrupt | about 0.9 ms (a full frame) | about 40 µs |

Each received frame or receive error calls the state machine.
In state 8, a frame that comes in the last 15 ms of P2min (timer + 15 > `kwp_timing_thr_a`, thus after 10 ms with the default 25 ms) stops the wait:
the state machine switches the receiver off, restarts the timer and sets `bl_prog_comm_flags` bit 5.
`BL_Prog_DeferredResponse_SM` then sets 300000 baud again, switches the receiver on again and waits for P2min + 10 ms (bit 4) before the first byte.
Activity in the first 10 ms is ignored.

Thus the ECU does not start its response while another station transmits:
for example another ECU that answers a functional request, or a tester that sends again.
The session rate could not do this as well: it ignores short pulses, and it sees a byte only after the full frame.

Tested in the simulator (board `5wy19`, `1A 80` at 10400 baud, a low pulse of 5–500 µs on RXD0 after the request):

| pulse after the end of the request | first response byte after the end of the request |
|---|---|
| none, or at 2, 6 or 10 ms | 28 ms |
| at 14 or 18 ms | 58 ms |
| at 22 or 26 ms | 68 ms |

The simulator frames each pulse at the current rate, whatever its length.
Thus it shows the delay, but not the difference in sensitivity between the two rates
(an image without the 300000-baud switch gave the same times).
The sensitivity comes from the C167CS manual.

The ECU sends each byte and waits for its echo.
If the echo is not the same as the sent byte, or the UART shows an error,
the ECU stops the response and waits for a new request (`BL_Kline_Comm_Rearm`).

### Timing

| parameter | value | variable | effect |
|---|---|---|---|
| P2min | 25 ms | `kwp_timing_thr_a` (`19h`) | the ECU waits this time before its response |
| P2max | 50 ms | (`32h` in `KWP_Session_Tick`) | a response that is not ready after this time is cancelled |
| P3min | 55 ms | `kwp_timing_thr_b` (`37h`) | a new request before this time is not accepted |
| P3max | 5000 ms | `kwp_session_p3_timeout` | after this time without a request, the session stops |

`83h` AccessTimingParameters can change these values.
If `83h` gave the timing (`kwp_comms_flags` bit 12), `KWP_Session_Tick` gives the programming session (`85h`) a longer P2 limit (300 ms, `12Ch`).

### Baud rate change

`10h` StartDiagnosticSession on K-Line can also select a baud rate (`KWP_BL_SID_10_StartDiagSession_progB`):

| request | rate |
|---|---|
| `10 xx` | 10400 (the default) |
| `10 xx 01` … `10 xx 05` | a rate from the table in page 0 at `408h`. `05` is 125000 (custom firmware). |
| `10 xx 06 hh mm ll` | any rate up to 1 030 000 (24 bits, big-endian). The UART must get this rate with an error of 2% or less. |

The ECU sends the response at the old rate.
It changes the rate after the response (`kwp_comms_flags` bit 13).

The custom firmware adds a fast receive path for high rates
(`custom/kwp_fast_rx.a66`, `custom/kwp_program_rx.a66`).
The README section *K-Line performance* describes it.

## CAN

### The channels

The CAN transport uses three channels. Each channel is a record in the transport descriptor
(application: `0xA286E`; bootloader: page 0 `3E4h`):

| channel | CAN identifier | direction | use |
|---|---|---|---|
| 0 | `7E8h` | send | all responses |
| 1 | `7E0h` | receive | physical requests: single frames and multi-frame messages |
| 2 | `7DFh` | receive | functional requests: **single frames only** |

Channel 2 has no partner channel for flow control.
Thus, it does not accept a first frame. This is the ISO 15765-4 rule for functional requests.

`comm_build.c` connects the CAN2 message objects to the channels:
`Can2_Diag_Rx_Phys` (7E0h), `Can2_Diag_Rx_Func` (7DFh) and `Can2_Diag_Tx_Confirm` (7E8h sent).
[can-bus.md](can-bus.md) describes the CAN2 driver and the message objects.

### The frames

`bsw/boot_commobj.c` makes and reads the frames:

| frame | first byte | content |
|---|---|---|
| single frame | `0L` | L = length (1–7), then the data |
| first frame | `1L LL` | 12-bit length, then 6 data bytes. The frame must have 8 bytes. |
| consecutive frame | `2N` | N = sequence number (0–F), then up to 7 data bytes |
| flow control | `3S BS ST` | S = status (0 continue, 2 overflow), BS = block size, ST = STmin |

The ECU **pads each frame to 8 bytes with `00h`**.

If the ECU receives a first frame, it sends a flow control with **block size 8 and STmin 2 ms**.
These values come from the channel-1 record (+3 and +2) of the application.
The bootloader's channel-1 record (page 0 `3E4h`) has `0` and `0`: in the bootloader, the flow control is `30 00 00` (no block limit, no STmin).

If the ECU sends a long response, it uses the flow control of the tester:

- An STmin from `F1h` to `F9h` (100–900 µs) becomes 1 ms.
- An STmin above `7Fh` (not permitted) becomes 127 ms.

### The time-outs

Each mailbox has a timer word (+0).
`CommObj_Tp_Dispatch` decreases it each 5 ms (the scheduler's 5 ms step; in the bootloader, each fifth 1 ms step).
When it reaches 0, the transport stops the message and calls the record's error callback (+18h) with the reason in the mailbox +0Ch.
Two words of each channel record give the start values, in 5 ms steps:

| record | +4: a frame was given to CAN2, the send confirmation is late | +6: the ECU waits for the tester's next frame |
|---|---|---|
| channel 0 (send, `7E8h`) | 6 (30 ms): **N_As** | 16 (80 ms): **N_Bs**, the flow control after a first frame or after a block |
| channel 1 (receive, `7E0h`) | 6 (30 ms): **N_Ar**, our flow control | 31 (155 ms): **N_Cr**, the next consecutive frame |
| channel 2 (receive, `7DFh`) | 1 | 1 (single frames only: not used) |

The application (`0A286Eh`) and the bootloader (page 0 `3E4h`) have the same values.
The first decrease comes 0–5 ms after the load, so a time-out of n steps ends after (n − 1) × 5 to n × 5 ms.
Thus N_As/N_Ar end after 25–30 ms, N_Bs after 75–80 ms and N_Cr after 150–155 ms.
These are the time-outs of **ISO 15765-4** (2005, table 6: N_As, N_Ar 25 ms, N_Bs 75 ms, N_Cr 150 ms), each with one step more.
They are not the 1000 ms defaults of ISO 15765-2.
A tester that pauses longer than 75 ms before its flow control, or longer than 150 ms between two consecutive frames, loses the message.

Tested in the simulator (board `5wy19`, application, CAN2 at 500 kbit/s):

| test | accepted | lost |
|---|---|---|
| `1A 80` (a 115-byte response): the tester's flow control after the first frame | at 75 ms | at 80 ms (no consecutive frames) |
| a 10-byte request: the consecutive frame after the ECU's flow control | at 150 ms | at 155 ms (no response) |

`make kwpcan` (`tools/kwp_can.py`) repeats these tests, with the frame layout and the functional requests.

A flow control "wait" (`31`) reloads the waiting mailbox with the +6 of the receive record (channel 1, 155 ms), not of the send record.

### The callbacks

Each channel record has three far callbacks:

| record offset | event | channel 0 (send) | channel 1 (physical) | channel 2 (functional) |
|---|---|---|---|---|
| +10h | message complete | `KWP_Ch0_Resp_Flush` | `KWP_Ch1_Rx_Phys_Done` | `KWP_Ch2_Rx_Func_Done` |
| +14h | first frame received | (none) | `KWP_Ch1_Rx_FirstFrame` | (none) |
| +18h | error or time-out | `KWP_Ch0_Reset_Rx` | `KWP_Ch1_Reset_Rx` | `KWP_Ch2_Reset_Rx` |

The application callbacks are in `asw/comm/comm_callfar.a66`.
Each one calls a bootloader function through page 0:

- **Message complete (channel 1):** `KWP_OnRequestReceived`. It keeps the SID, sets "new request"
  (`kwp_prog_flags` bit 13) and sets the timer to zero.
- **Message complete (channel 2):** a `3E 80` (TesterPresent, no response) only sets the timer to zero.
  All other requests go to `KWP_OnRequestReceived` with `kwp_prog_flags` bit 7 set.
  This bit stops the negative responses 11h and 12h, as ISO 15765-4 requires for functional requests.
- **First frame received:** `KWP_OnRxFirstFrame`. It marks a multi-frame reception in progress (`kwp_prog_flags` bit 14).
- **Message complete (channel 0):** `KWP_Response_Flush`. The response is sent.
  If a session change waits (`kwp_comms_flags` bit 13), it calls the dispatcher again (see [kwp-dispatcher.md](kwp-dispatcher.md)).
- **Error:** `KWP_Comm_ResetRxChannels`. It stops the request and makes the channels ready again.

### The request path

1. The CAN2 interrupt sets the event bit 12. The scheduler loop runs `Can2_Isr_Task`.
2. This task calls `CommObj_Tp_OnRxFrame` for the channel. This function adds the frame to the message.
3. If the message is complete, the transport calls the "message complete" callback.
4. The task `KWP_Process_Req_Task` (10 ms) calls `KWP_Process_Request`.
   This function calls the dispatcher (table `0x604`) and makes the response.
5. It waits for P2min (`kwp_timing_thr_a`), then gives the response to the transport (`CommObj_Tp_Send`).
6. The scheduler calls the transport (`CommObj_Tp_Dispatch`, through `bl_api_tp_dispatch`) each 5 ms.
   The transport sends the frames and counts its time-outs.

## Where to find the code

| subject | file |
|---|---|
| K-Line UART driver, baud rate, channel status | `bsw/boot_kline_drv.c`, `bsw/boot_kline_io.c` |
| K-Line protocol state machine | `bsw/boot_kline_sm.c` (state 6: `BL_Kline_ProtoState6` in `bsw/bootloader.a66`) |
| K-Line frame check, response, timing | `bsw/boot_kwp_tick.c`, `bsw/boot_kwp_resp.c`, `bsw/boot_kwp_timing.c` |
| K-Line fast receive (custom) | `custom/kwp_fast_rx.a66`, `custom/kwp_program_rx.a66` |
| ISO 15765 transport | `bsw/boot_commobj.c` |
| CAN request processing | `bsw/boot_kwp_glue.c`, `bsw/boot_kwp_entry.c` |
| application callbacks | `asw/comm/comm_callfar.a66`, `asw/comm/comm_kline.a66` |
| CAN2 message routing | `asw/comm/comm_build.c` |
