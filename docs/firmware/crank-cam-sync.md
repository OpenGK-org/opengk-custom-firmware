# Crank and cam: engine position and speed

This article describes how the ECU finds the engine position from the crank and cam signals.
It also describes the engine speed, the crank segments, the limp-home modes and the diagnosis.
The injection and ignition use this position. They are in `fuel-injection.md` and `ignition-and-knock.md`.

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.
> The interrupt code in this area is assembly with register banks. Thus, some details are not fully examined.

## The signals

| signal | pin | interrupt | content |
|---|---|---|---|
| crank | P2.15 (capture CC15), compare CC24 | `CC15INT_handler`, `CC24INT_handler` | a 60−2 tooth wheel: 58 teeth and a gap of 2 teeth for each revolution |
| cam | P2.14 (capture CC14) | `CC14INT_handler` | one cam edge pattern for each 720° |

The two interrupt chains are in `asw/sys/sys_crank.a66` and `asw/sys/sys_segment.a66`.
They use the register bank at `0FBEAh`. They keep their state in the registers from one interrupt to the next.

## The counters and the angle clock

| item | content |
|---|---|
| `crk_tooth_t` | the period of the last tooth (T1 ticks) |
| `tooth_nr_cam` | the tooth number in the cycle, 0–119 (120 tooth positions for 720°, the gap included) |
| `seg_nr_isr`, `seg_nr` | the segment, 0–3. A segment is 180° crank (one cylinder) |
| `seg_period_lo/hi` | the period of the last segment (32 bits, T1 ticks) |
| T6, CAPREL | the angle clock. The hardware reloads T6 from the tooth period. T6 then divides each tooth into smaller angle steps. |
| T0, T7 | the angle counters of CAPCOM1 and CAPCOM2. The injection and ignition compares use them. |

`T6INT_handler` keeps T0 and T7 together (`ctr_t0_ahead_t7`, `ctr_t0_behind_t7`).

## Synchronisation

`EngCrank_ArmTimingCapture` (`asw/sys/sys_capture.c`) starts the capture at engine start.
Then `CC24INT_handler` does these steps:

1. **Tooth periods.** It measures each tooth period.
   A period outside `16h`–`186Ah` T1 ticks stops the engine.
2. **The gap.** It compares each period with the period before it (ratio in Q8):
   - `80h`–`200h` (0.5–2.0): a usual tooth,
   - `280h`–`380h` (2.5–3.5): the gap.

   It must find the gap after `crk_vld_tooth_n` valid teeth.
3. **The cam.** The cam edge gives the half of the cycle.
   At the cam edge, `tooth_nr_cam` gets the tooth number of that edge (`cam_rise_av_z` or `cam_fall_av_z`, the learned edge positions).
4. **The segments.** At each segment edge, the chain measures the segment period in T1 (`seg_period_*`) and in T5 (`Meas_Seg_Period_T5`).
   It sets the next segment number and arms the next compare.

At each segment, the crank interrupt sets two events (see [architecture.md](architecture.md)):

- bit 14: `Task_TI_Reset`,
- bit 15: `Queue_Segment_Tasks`. This function puts the tasks of the segment in the rings (ignition, injection, knock, segment DAQ).

### Engine stop

All checks that fail use the same reset:
the capture and compare interrupts off, the timers stopped, `stop_eng` set, the periods set to all ones.
The checks are:

| check | where |
|---|---|
| tooth period outside `16h`–`186Ah` | `CC24INT_handler`, `CRINT_handler` |
| more than two pending compares (`crk_sync_err`) | `T6INT_handler` |
| no angle movement for too many T5 overflows (stall) | `T5INT_handler` |
| cam period or ratio not plausible (cam-only mode) | `CC14INT_handler` |

## Engine speed

`Calc_Seg_Timing` (`asw/crank.c`) runs one time for each segment:

| output | content |
|---|---|
| `n_eng` | the engine speed, from the segment period: `5 625 000 / seg_period` (scaled down if the period has more than 16 bits) |
| `n_32` | `n_eng / 32`, one byte (`FFh` above `1FE0h`). Many maps use `n_32` as their axis. |
| `t_seg_av` | the segment period, 16 bits (2/3 of the 32-bit capture; `FFFFh` if too long) |
| `n_grd` | the speed gradient (signed byte), from this segment pair against the pair before |

The A2L gives the units of these values.

`Calc_Seg_Timing` also reads a row of `seg_tab` (`0xA25EF`).
The table is a rotating list `1 2 3 0 1 2`. For segment s it gives:

- `seg_next` = (s + 1) mod 4,
- `cyl_knk` = (s + 2) mod 4,
- `seg_nr_prev` = (s + 3) mod 4, the previous segment.

`seg_next` selects the knock window and some segment tasks. `cyl_knk` is the cylinder of the knock and coil checks in this segment (see [ignition-and-knock.md](ignition-and-knock.md)).

## Limp-home modes

| mode | flag | condition | effect |
|---|---|---|---|
| cam only | `crk_lih_act` | no crank signal. After four plausible cam edges, if `crk_lih_inh` is clear, `CC14INT_handler` starts the engine on the cam. | `Trap_Crank_Restart` starts the chain at the cam-only start. The angle clock runs from the cam period. The engine speed is limited (`n_max_crk_lih`, `c_n_max_crk_lih`). Knock control is off. |
| cam fault | `cam_err_lih` | the cam edge diagnosis fails | knock control is off |

## Diagnosis

| function | file | DTC record | content |
|---|---|---|---|
| crank | `asw/crk.c` | `0D116h` | the debounce counter `abc_crk` increases on errors and decreases if the signal is correct. If the cam has a fault, the counter stays near the half. Tooth errors are in `lv_crk_tooth_err` bits 6–10. |
| cam edge | `asw/cam/cam_edge.c` | `0D124h` | the cam edge must come at its tooth position (`c_cam_1_edge_tooth_pos/neg` ± `c_cam_dyw_diag`). The function also learns the edge positions (`cam_rise_av`, `cam_fall_av`). |
| cam adaptation | `asw/cam/cam_nvmy.c` | | the learned cam reference and edge positions. The NVM keeps them (block `582h`–`5A8h`). |

The IVVT changes the cam phase. Thus, the cam position is also an input of the IVVT control (see `ivvt.md`).

## Where to find the code

| subject | file |
|---|---|
| crank and cam interrupts, gap detection, segments | `asw/sys/sys_crank.a66` |
| angle clock, stall, capture ring | `asw/sys/sys_segment.a66` |
| start and stop of the capture | `asw/sys/sys_capture.c` |
| engine speed, segment timing | `asw/crank.c` |
| crank diagnosis, limp-home request | `asw/crk.c` |
| cam edge diagnosis and learning | `asw/cam/cam_edge.c`, `asw/cam/cam_nvmy.c` |
