# Fuel injection

This article describes how the ECU calculates the injection time and when it injects:
the base time from the air mass, the corrections, the start injection, the wall film,
the injection outputs and the fuel cut-off.
The lambda control and its adaptation are in `lambda-control.md`.

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.

## Overview

```
air mass (maf_word, see air-path-and-load.md)
   │
   v
tib  (base time, ti_cast.c) ──> × ti_fac_cor (warm-up, after-start, catalyst heating, idle/full load)
                                × lambda control and adaptation
                                − purge adaptation
                                + wall film (wf.c, ti_vo.c)
                                ──> ti_mv  (ti_hom.c, each segment)
                                       │ + battery dead time
                                       v
                       injector state machines (sys_ti.a66, CC0–CC3) at soi / eoi
```

## Base time and enrichments (`asw/ti/ti_cast.c`)

| item | content |
|---|---|
| `Calc_TI_Base_Map` | the start: the cranking map by speed and start temperature, its decay over the cycles, the crank-fault factor, the warm-restart and altitude factors. Minimum `c_ti_min`. |
| `ti_wup` | the warm-up enrichment (× 1000h), with the fuel evaporation share if it is enabled |
| `ti_cast` | the after-start enrichment |
| `tib` | the base time from the air mass, with the catalyst protection factors or the idle / part-load correction and the IVVT correction |

## The injection time of each segment (`asw/ti/ti_hom.c`)

`Calc_TI_Inj_SOI_EOI` (task `22h`, queued in each segment) makes:

| item | content |
|---|---|
| `ti_mv` | `tib` with the lambda adaptation, × `ti_fac_cor`, − the purge adaptations, + the wall film. At least `c_ti_min`, and after the start at least `ti_as_min`. |
| `soi`, `eoi` | the start and end angles of the injection |
| start enrichment | for each cylinder |
| dead time | from the battery voltage |
| output copies | `ti_mv` × 3/4 and × 4/3, in the units of the injection outputs |

At its end, it raises trap `67h` (`Trap_Inj_Update`). This trap runs on the register bank of the injectors and gives the new values to the injector state machines.

## The injection outputs (`asw/sys/sys_ti.a66`, `asw/sys/sys_cap.a66`)

Each injector has a capture/compare channel (CC0–CC3 on P2.0–P2.3) and a state machine (`inj_ic_cyl0` … `inj_ic_cyl3`):

| step | action |
|---|---|
| 0 | adds the last injection to the fuel consumption sum (`fco_ti_*`). Sets the compare at the start angle `soi`. |
| 2 | follows the injection pattern (`inj_pat_bit`, `inj_pat_act`): inject or skip |
| 4 | opens the injector, unless `msk_inj_cyl_ok` cuts the cylinder. The time is the base time + the wall-film term of the cylinder (`ti_wf_cyl0..3`). |
| 6, 8 | closes the injector and marks it in `msk_cyl_inj` |

`CC25INT_handler` (`sys_cap.a66`) runs one time for each cylinder at the end-of-injection angle.
It starts the state machine of the next cylinder and sets the wall-film term.
These handlers all use one register bank (`0FC16h`). Thus, one cannot interrupt another.

The fuel consumption sum (`fco_*`) goes to CAN frame `545h` (see [can-bus.md](can-bus.md)).

## Start injection (`asw/tipr/tipr_rest.c`)

`tipr` is the start injection time:
the warm-restart or cold-start factor, the coolant constant, the battery and altitude corrections.
`tipr_rest.c` also sets its injection window (`soi`, `eoi`) and the IVVT fuel correction.
The prime injection of the start (`msk_cyl_tipr`) is in `sys_cap.a66`.

`Calc_TI_AS` (in `asw/comm/comm_can1.c`) sets the after-start times of each cylinder from the calibration
(`c_ti_as_0` … `c_ti_as_3`, `c_soi_as`), unless the traction control holds them (finding F1).

## Wall film (`asw/wf.c`, `asw/ti/ti_vo.c`)

Fuel collects on the intake port walls. The ECU models two films:

- a fast film and a slow film, with masses from speed and base time (`mass_*_wf_z0..z3`, the last four segments),
- two first-order filters (32 bits) that give the correction `ti_add_wf`,
- different tables for rising and falling load (`lv_carb_err` bit 3), and a split in power-up.

`ti_vo.c` adds a correction for changes of the valve overlap (`ti_add_wf_vo`), because the IVVT changes the overlap.

## Fuel cut-off and limits

| function | file | content |
|---|---|---|
| fast fuel cut-off enable | `asw/fuel/fuel_flow.c` | part load, warm, closed throttle, no torque request, above a speed |
| sequential cut-off | `asw/cyl.c` | the number of cylinders that are cut (`nr_sel_cyl`) and the pattern (`nr_pat_sel_cyl`); the anti-jerk hold |
| engine speed limit | `asw/n_max.c` | a PI controller makes the torque limit `tqi_n_max` from the predicted speed. The torque structure then cuts. |
| purge fuel | `asw/fuel/fuel_flow.c` | the fuel flow of the canister purge and its adaptation (`ti_add_ad_cp_1`), see `evap-purge.md` |

## Where to find the code

| subject | file |
|---|---|
| base time, enrichments | `asw/ti/ti_cast.c` |
| segment time, angles, dead time | `asw/ti/ti_hom.c` |
| injector outputs | `asw/sys/sys_ti.a66`, `asw/sys/sys_cap.a66` |
| start injection | `asw/tipr/tipr_rest.c`, `asw/tipr/tipr_ti.c` |
| after-start times | `asw/comm/comm_can1.c` (`Calc_TI_AS`) |
| wall film | `asw/wf.c`, `asw/ti/ti_vo.c` |
| cut-off, speed limit | `asw/fuel/fuel_flow.c`, `asw/cyl.c`, `asw/n_max.c` |
