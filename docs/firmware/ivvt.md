# IVVT: the intake cam phaser

This article describes the control of the intake cam phase (IVVT, CVVT):
the state machine, the set point, the position measurement, the oil control valve (OCV) and the diagnosis.

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.

## Overview

The engine has one phaser, on the intake cam.
The code uses RAM structures for each cam (master `0CADAh`, slave `0CBCAh`) through the pointers `p_ivvt_cam_m` and `p_ivvt_cam_s`.
The structures can serve more cams, but this engine uses only the intake.

```
maps (n, load, temperatures) ─> set point (ivvt_clc.c) ─┐
                                                         ├─> controller (ivvt_pwm.c) ─> OCV PWM on P7.3
cam edge vs crank (ivvt_raw.c, ivvt_cam.c) ─> position ──┘
```

## The state machine

`IVVT_State_Transition` (`asw/ivvt/ivvt_transition.c`). `state_ivvt` has these values:

| state | meaning |
|---|---|
| 0 | off |
| 1 | active: the cam follows the set point |
| 2 | reduced: the oil is too cold for the engine speed (`IP_TOIL_RED` over `n_32`) |
| 3 | fault |
| 4 | adaptation: the cam is at its reference position and the ECU learns it |

`state_ivvt_tran` records the last transition (1–0Eh).

| from | to | condition |
|---|---|---|
| all | 3 | a trip fault (`lv_diag_trip_avl_ivvt` bit 1) |
| 1, 2, 4 | 0 | oil below `c_toil_min_ivvt` − hysteresis, or battery voltage outside `c_vb_min_ivvt`–`c_vb_max_ivvt` |
| 0 | 1 | IVVT released (`lv_ct` bit 13), the delay `ivvt_dly` elapsed, oil warm, voltage correct |
| 1 | 4 | the reference adaptation is not done (`lv_dc_rbm` bit 15 clear) |
| 1 | 2 | oil below the reduction map for the speed |
| 2 | 1 | oil above the reduction map |
| 2 | 4 | adaptation requested (`lv_cam_ad_di_ivvt` bit 0) |
| 4 | 1 | adaptation done, after transition `0Ch` |
| 4 | 2 | after transition `05h`, if the adaptation is finished or not requested |

## The set point

`asw/ivvt/ivvt_clc.c` makes the set point (in the IVVT structure at `0CBCEh`):

1. the base from the maps for idle, part load and full load, faded with the temperature factors,
2. the additive set point (`ivvt_cam_2.c`) and the after-start set point,
3. the start offset,
4. a ramp after a state change,
5. the limits.

If IVVT is inhibited (`ivvt_in_1_struct_ivvt_lv_inh_ivvt`), no set point is calculated.

## The position

`Acq_Cam_Raw` (`asw/ivvt/ivvt_raw.c`) reads the raw cam position.
The segment task batch calls it in segments 1 and 3 (`Queue_Segment_Tasks`, see [crank-cam-sync.md](crank-cam-sync.md)).

`asw/ivvt/ivvt_cam.c` corrects the raw position with the learned offset:

- in state 4, it learns the reference position (the map `ip_*` of reference positions) while the cam is steady,
- the result goes to the output position of the cam structure (+20h).

The NVM keeps the learned reference (`cam_nvmy.c`, block `582h`).

## The oil control valve

The OCV is on P7.3. Two methods drive it (`asw/sys/sys_ivvt.a66`, `CC16INT_handler`):

| method | use |
|---|---|
| PWM module channel 3 (`POUT3`, width `PW3`) | the usual drive (hold PWM) |
| software PWM with CC16 on T8 | for a defined number of pulses (`ivvt_epwm_*`), for example a fast step |

`asw/ivvt/ivvt_freq.c` sets the frequencies, the battery voltage correction and the duty.
`Ctl_IVVT_OCV_PWM` (`asw/ivvt/ivvt_pwm.c`) is the controller.
It keeps a 50-sample position history and a model position.

`asw/ivvt/ivvt_hold.c` adapts the hold duty (the duty that keeps the cam at a position)
and the hold PWM from the cam response time.

## Diagnosis

| DTC record | file | check |
|---|---|---|
| `0D610h` | `ivvt_meas.c` (`Diag_DTC_P0016`) | the valve driver, and the mechanical position against its reference |
| `0D5F4h` | `ivvt_inci.c` | mechanical reference adaptation |
| `0D602h` | `ivvt_inci.c` | tooth offset |
| `0D61Eh` | `ivvt_inci.c`, `ivvt_meas.c` | cam difference: the position error, integrated while the cam is held (states 2 and 4) |

Other functions:

- `ivvt_ocv.c` measures the cam response time to a position step, for each direction.
- `ivvt_short.c` is the short-trip forced diagnosis (`lv_diag_trip_avl_ivvt`).
- `cam/cam_dif.c` is the rate-based monitor (IUMPR) of the cam difference check.

## Where to find the code

| subject | file |
|---|---|
| state machine | `asw/ivvt/ivvt_transition.c` |
| set point | `asw/ivvt/ivvt_clc.c`, `asw/ivvt/ivvt_cam_2.c` |
| position, adaptation | `asw/ivvt/ivvt_raw.c`, `asw/ivvt/ivvt_cam.c`, `asw/cam/cam_nvmy.c` |
| controller, PWM | `asw/ivvt/ivvt_pwm.c`, `asw/ivvt/ivvt_freq.c`, `asw/ivvt/ivvt_hold.c`, `asw/sys/sys_ivvt.a66` |
| diagnosis | `asw/ivvt/ivvt_meas.c`, `asw/ivvt/ivvt_inci.c`, `asw/ivvt/ivvt_ocv.c`, `asw/ivvt/ivvt_short.c` |
| task groups | `asw/ivvt/ivvt_cam_3.c` |
| RAM structures | `asw/ivvt/ivvt_ptrs.c`, `asw/ivvt/ivvt_ram.c` |
| solenoid temperature model | `asw/ivvt/ivvt_tmag.c` |
