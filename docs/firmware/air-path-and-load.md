# Air path and load

This article describes how the ECU measures and models the air into the engine:
the MAF sensor, the manifold model, the load signals, the throttle position and the engine states.
Most of the fuel and ignition maps use these signals.

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.

## Overview

```
MAF sensor ──1 ms samples──> maf_kgh_mes ─┐
                                          ├─> maf_kgh ─> manifold model (map.c) ─> amp, map, air charge
manifold model ───────────> maf_mdl_mv ───┘                       │
                                                                  v
                         maf_mes_fil (filtered) ──> maf_word ──> maf_mmv (load for the maps)
throttle sensor ─> tps, tps_ad_mmv_is (idle adaptation)
intake air temperature ─> tia      altitude factor ─> maf_fac_alti_mmv
```

## MAF measurement

`CC26INT_handler` runs each 1 ms. It samples the hot-film MAF sensor (ADC).
Each fifth sample sets the scheduler tick (see [architecture.md](architecture.md)).

`asw/maf/maf_thr.c` makes the average of the samples and finds pulsation.
The linearisation table `id_maf_tab` converts the sensor voltage to air mass.

**Custom change:** this firmware extends the range to 2048 kg/h.
The table holds half of the original values. The averages divide by the sample count only.
Refer to [custom-airflow.md](custom-airflow.md).

## The air mass signals

`Calc_MAF_Variables` (`asw/maf/maf_variables.c`) runs in the scheduler. It makes these signals:

| signal | content |
|---|---|
| `maf_kgh_mes` | the measured air mass (kg/h) |
| `maf_mdl_mv` | the air mass from the manifold model |
| `maf_kgh` | `maf_kgh_mes` if `lv_maf_ctl` (`flags_fd40` bit 14) is set, else `maf_mdl_mv` (see finding L2) |
| `maf_mes_fil` | `maf_mes` filtered (`c_crlc_maf_mes_fil`). At start or with `lv_pl` bit 4, it is calculated from the volumetric efficiency line. |
| `maf_word` | the air mass that the load calculation uses. Its source is one of: the filtered measurement, the manifold model, or (after a throttle or MAF fault) the map `ip_maf_tps_diag` over `n_32`. |
| `maf_mmv` | `maf_word` filtered (`c_maf_mmv_dif_crlc`). A step larger than `c_maf_mmv_hys` goes through without the filter. |

In catalyst heating, `maf_word` comes from the model.
When the conditions change, it moves to the measurement in steps of `c_maf_mes_fil_cssm_lgrd` (`lv_maf_puls` bits 1 and 2).

## The manifold model

`asw/map.c` and the functions that `Calc_MAF_Variables` calls:

| function | content |
|---|---|
| `Acq_AMP_Mes` | the manifold pressure (`amp`, `map`) from the throttle and EGR flows against the cylinder flow |
| `Calc_AirCharge_Model` | the air charge and its prediction (`map_fg_pred`). The custom boost estimate is at its end (see [custom-boost-estimate.md](custom-boost-estimate.md)). |
| `Calc_Map_Drv1` | the predicted pressure as a ratio to the upstream pressure (`pq_estim`) and to the exhaust pressure. The MAF corrections `maf_fac_ofs`, `maf_fac_slop` come from these ratios. |
| `Calc_MAF_Model_Const` | the model constants from `tia` and the calibration (`c_ra_vol_im`, `ip_maf_mdl_con_1`, `ip_maf_egr_con_1`) |
| `Calc_AMP_Pred` | the prediction factor `pred_fac` over `n_32` |
| `ReducedArea_Adapt`, `Calc_AR_Red` | the adaptation of the throttle's reduced area |

The volumetric efficiency line is `eff_vol_slop` and `eff_vol_ofs` (`ip_eff_vol_*__amp_ad`).

## Altitude

`asw/alti.c` calculates the altitude correction factor `maf_fac_alti_mmv`.
The CAN frame `329h` byte 2 sends it, and `545h` sends the ambient pressure from it (see [can-bus.md](can-bus.md)).

## Throttle position

| function | file | content |
|---|---|---|
| `tps` and its derived values | `asw/tps/tps_sam.c` | the measured value against the idle adaptation, the substitute after a fault, the average and the gradient. Full load and pedal flags in `lv_err_tps_det`. |
| idle adaptation | `asw/tps/tps_mmv.c` | `tps_ad_mmv_is`: the learned closed position. The NVM keeps it (block `1B0h`). |
| diagnosis | `asw/tps/tps_vs.c` | range, gradient and noise of the throttle sensor |

`asw/tps/tps_vs.c` also contains the vehicle speed. That part is in `vehicle-inputs.md`.

## Engine states

`asw/maf/maf_pu.c` sets the engine state (`eng_state`, `lv_pl` bits 0–6):

| state | condition |
|---|---|
| start | `lv_pl` bit 4, until the speed and the cycles of the start are reached |
| part load | bit 0 |
| power-up | bit 1. The timer `t_pu` runs against `t_min_pu`. |
| power-up cut | bit 2 |
| idle | `lv_cdn_diag_maf_dif_ch_int` bit 14. `n_min_pl_cond` is the minimum speed to leave idle. |
| trailing throttle | (overrun) |

`t_is` counts the idle time at standstill.

## MAF trim

`asw/maf/maf_trim.c` has an end-of-line MAF trim.
The trim voltage is in page 0 at `3F2Ah`, with its complement at `3F2Ch`.
The NVM keeps the learned trim (block `632h`).

The same file has the output test state machine (`Calc_MAF_Trim_State`).
A tester uses it to switch the outputs one at a time (relay, lamps, purge, idle actuator, OCV, PWMs).

## Diagnosis

| DTC record | file | check |
|---|---|---|
| `0D0ECh` | `maf_tps.c` | MAF sensor range |
| `0D0DEh` | `plaus/plaus_tps.c` | MAF plausibility against the throttle, in closed loop |
| `0D0FAh` | `plaus/plaus_tps.c` | throttle plausibility against the MAF |
| `0D108h` | `maf_dif.c` | air mass difference in catalyst heating: set point against measurement and model |

## Where to find the code

| subject | file |
|---|---|
| MAF average, pulsation | `asw/maf/maf_thr.c` |
| air mass signals | `asw/maf/maf_variables.c` |
| manifold model | `asw/map.c` |
| altitude | `asw/alti.c` |
| engine states | `asw/maf/maf_pu.c` |
| MAF trim, output test | `asw/maf/maf_trim.c` |
| throttle | `asw/tps/tps_sam.c`, `asw/tps/tps_mmv.c`, `asw/tps/tps_vs.c` |
| diagnosis | `asw/maf/maf_tps.c`, `asw/maf/maf_dif.c`, `asw/plaus/plaus_tps.c` |
| intake air temperature | `asw/tia.c` |
