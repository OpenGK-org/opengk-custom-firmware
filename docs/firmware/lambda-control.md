# Lambda control

This article describes the lambda (O2) control:
the front sensor signal, the closed loop, the adaptation, the sensor heaters and the sensor diagnosis.
The catalyst monitor with the rear sensor is in `catalyst-monitor.md`.

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.

## Overview

The engine has one bank. The data of the bank is a RAM structure at `0C74Ch`.
The pointer `p_lam_bank1` points to it, and most lambda functions read their fields by offset.

| sensor | type | use |
|---|---|---|
| front (upstream) | switching (narrow-band) sensor | the closed loop |
| rear (downstream) | switching sensor | the catalyst monitor and the plausibility checks |

`conf_lam` gives the sensor configuration. OBD mode 01 PID `13h` shows the sensors (see [obd-services.md](obd-services.md)).

## The front sensor signal (`asw/lam/lam_ls.c`)

1. The sensor voltage comes from the ADC.
2. The function calculates the amplitude: the last six steps, their sum and mean, and the largest step.
3. It tracks the upper and lower envelopes of the signal (fast outwards, slow inwards) and their hysteresis.
4. The envelopes give the rich and lean thresholds.
5. The signal against the thresholds gives the lean/rich switching, with a lock time.

The sensor is ready when `state_lam_ctl2` bits 8 and 11 are set.

## The closed loop (`asw/lam/lam_close.c`, `asw/lam/lam_close_2.c`)

**Release.** `lam_close_2.c` releases the closed loop after a delay (the structure +24h, in cycles).
`state_lam_ctl` bit 0 is "closed loop", bit 6 is "closed one time", bit 10 is "delay over".
If the wall film is above its maximum, the closed loop stops for the time `t_lam_stop` (`lv_lam_stop_intr`, `flags_fd40` bit 9).

**Control.** `lam_close.c` is a P-jump / I-ramp controller:

| part | content |
|---|---|
| P jump | a step at each lean/rich switch, after the P-jump delay (structure +28h … +2Eh) |
| I ramp | a slope between the switches (`phase` +34h: 0 I, 1 P) |
| limits | lambda minimum and maximum (+12h, +14h) |
| output | `ti_lam` (+40h), its mean (+42h) and its filtered mean (+44h) |

`ti_lam` corrects the injection time in `ti_hom.c` (see [fuel-injection.md](fuel-injection.md)).

**Delays.** `asw/lam/lam_dly.c` adapts the control delays. It releases the adaptation if the
engine speed, the air mass and lambda are steady (`state_lam_ctl2` bit 1).

## Adaptation

`lam_close.c` learns two values from the mean of `ti_lam`:

| value | structure | effect |
|---|---|---|
| additive | +18h | an offset of the injection time (usually, its effect is largest at idle) |
| factor | +16h | a factor of the injection time (usually, its effect is largest at high load) |

The NVM keeps them in block `1B4h`–`1BFh` (`asw/bank/bank_s1b4.c`), with the catalyst diagnosis byte,
the lambda delay, the fuel system counters and the cold-start counter. The restore accepts them only within their calibrated limits.

OBD mode 01 PIDs `06h` and `07h` show the short and long term fuel trim. We did not examine which of these values they use.

Other lambda functions:

| function | file | content |
|---|---|---|
| coolant enrichment | `asw/lamb/lamb_afl.c` | lambda enrichment by coolant temperature; lambda efficiencies |
| roughness adaptation | `asw/lamb/lamb_er.c` | lambda correction from the engine roughness |

## Sensor heaters

| heater | state machine | PWM |
|---|---|---|
| front | `asw/lsh/lsh_dur.c`: 1 warming, 2 hot, 3 at its rise time, 4 controlled (speed and exhaust map), 5 battery too high | `asw/lo/lo_lsh_2.c`, `asw/lo/lo_lsh_up_pwm.c` |
| rear | `asw/lsh/lsh_di.c`: 1 waits for the catalyst temperature, 2 preheat, 3 ramp to the map duty, 4 controlled on the sensor resistance, 5 battery too high | `asw/lo/lo_lsh.c` |

The heater outputs are software PWM on CC19 (P8.0, P8.1, `asw/sys/sys_ccpwm.a66`).
Software timers queue the heater tasks (`Queue_LSH_Down`, `Queue_LSH_Up_PWM`; see [architecture.md](architecture.md)).

## Diagnosis

| file | content |
|---|---|
| `asw/vls/vls_struct.c` | front and rear sensor DTCs: short to ground or battery, open circuit (internal resistance), response in power-up cut and if stuck |
| `asw/lam/lam_resp_diag.c` | front sensor response: the lean/rich periods against the expected times by air mass, the cycle times against maps by speed and load |
| `asw/comm/comm_lsh.c`, `comm_lsh_2.c` | the heater rate-based monitors (IUMPR) |
| `asw/plaus/plaus_vls.c` | the front sensor voltage plausibility monitor (IUMPR) |

## Where to find the code

| subject | file |
|---|---|
| front sensor signal | `asw/lam/lam_ls.c` |
| closed loop, adaptation | `asw/lam/lam_close.c`, `asw/lam/lam_close_2.c`, `asw/lam/lam_dly.c` |
| NVM of the adaptation | `asw/bank/bank_s1b4.c` |
| enrichment, roughness | `asw/lamb/lamb_afl.c`, `asw/lamb/lamb_er.c` |
| heaters | `asw/lsh/*.c`, `asw/lo/*.c` |
| diagnosis | `asw/vls/vls_struct.c`, `asw/lam/lam_resp_diag.c`, `asw/plaus/plaus_vls.c` |
