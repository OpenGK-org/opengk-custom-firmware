# Idle speed control

This article describes how the ECU holds the idle speed:
the set point, the torque-based controller, the idle actuator and the adaptation.

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.

## Overview

```
n_sp_is (is_cat.c) ──> speed difference n_dif ──> idle speed controller (tq_isc.c) ──> torque
                                                                                         │
                     torque structure (see torque-structure.md) <────────────────────────┘
                                  │
                                  ├── air: MAF set point ─> idle actuator opening (sys_isa.c) ─> PW1
                                  └── ignition: fast correction
```

## The set point (`asw/is/is_cat.c`)

`n_sp_is` is the idle speed set point:

1. the base maps by coolant and start temperature (manual or automatic gearbox, drive, A/C: `n_sp_is_base_0..5`),
2. the additions for catalyst heating and the creep reduction (`lv_n_sp_is_sel`),
3. the highest of these and the minimums for the battery, the vehicle speed and the cooling fan,
   plus an addition in IVVT limp-home,
4. a ramp (`n_sp_is_ramp`) and a correction (`n_sp_is_cor`).

`n_dif` is the difference between the engine speed and the set point, with a filter.

`asw/is/is_s5b2.c` gives the maximum set point.

## The controller (`asw/tq/tq_isc.c`)

The idle speed controller is torque-based. It has these parts:

| part | states | content |
|---|---|---|
| P-D term | `state_p_d_isc`: off, active, ramping out | a slow part and a fast part |
| I term | `state_i_isc`: off, integrating, ramping to the passive value, ramping to a limit | |
| reserve | | `tq_add_is_bol`: a torque reserve, predicted from the speed gradient |

`state_req_isc` and `lv_dc_rbm` bit 10 activate the controller. `lv_dc_rbm` bits 7–14 are its flags.

## Idle torque adaptation

`asw/tq/tq_dif.c` integrates the remaining idle torque difference (`tq_dif_i_is`, 32 bits).
There are separate integrators with and without A/C, and with and without the torque converter.
The NVM keeps the three values and the three integrators (block `5B2h`–`5C3h`, `is_s5b2.c`).

## The idle actuator (`asw/sys/sys_isa.c`)

The air for idle goes through an idle actuator (ISA). The PWM module channel 1 drives it (`PW1`).

The opening set point comes from one of these sources:

- the start opening, then a transition to the model (`lv_iga_tra_knk` bits 9–11 give the transition state),
- the model of the air path (from the MAF set point, `Task_AirPath_ISA`),
- a manual value or an external adjustment,
- emergency or warm-up values,
- a map for a throttle sensor fault.

The duty comes from a map over the opening and the battery voltage.
The output test (`state_out_req` bit 7) can hold the duty.

`asw/isapwm.c` sets the actuator values in catalyst heating with a coil fault (`isapwm_lih`).

## Idle injection correction

`asw/is/is_ti.c` calculates `ti_is`, an injection time correction at idle.

## Diagnosis

| DTC record | file | check |
|---|---|---|
| `0D450h` | `asw/isapwm.c` | idle speed too high |
| `0D442h` | `asw/isapwm.c` | idle speed too low |
| | `Diag_DTC_ISA` | the idle actuator |

`Calc_IS_AD_Inh` (`asw/isapwm.c`) stops the idle adaptation (`lv_is_ad_inh_obd`, `flags_fd40` bit 0)
if a coil, cam, lambda limit, CAN bus-off or purge valve fault is set.
These faults can make the adaptation incorrect.

## Where to find the code

| subject | file |
|---|---|
| set point | `asw/is/is_cat.c`, `asw/is/is_s5b2.c` |
| controller | `asw/tq/tq_isc.c` |
| adaptation | `asw/tq/tq_dif.c`, `asw/is/is_s5b2.c` |
| idle actuator | `asw/sys/sys_isa.c`, `asw/isapwm.c` |
| air path set point | `asw/ivs.c`, `asw/ar/ar_amp_2.c` |
| PWM set-up | `asw/sys/sys_adjust.c` (`Outputs_Start`) |
| injection correction | `asw/is/is_ti.c` |
