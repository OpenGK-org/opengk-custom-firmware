# Catalyst: heating, temperature model and efficiency monitor

This article describes the catalyst functions:
the catalyst heating after a cold start, the exhaust temperature model, the protection,
and the OBD catalyst efficiency monitor with the rear O2 sensor.

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.

## Catalyst heating (`asw/ch.c`)

After a cold start, the ECU heats the catalyst with a later ignition and more air.

`CatHeat_Coord` runs at the start. If the ambient pressure (`amp_ad`) and the start air temperature (`tia_st`) are above their minimums:

| item | source |
|---|---|
| ignition heating time `t_iga` | `id_t_cat_iga__tco_st` (over the coolant temperature at start) |
| injection heating time `t_ti` | `id_t_cat_ti__tco_st` |

If `t_iga` is not 0, the heating is on: `lv_ch` bit 3 (and bit 4 if `t_ti` is not 0), `lv_lam_fd2c` bit 15.
`maf_int_ch` integrates the air mass during the heating.

Other functions use the heating:

- the idle speed set point adds a catalyst-heating increase (see [idle-speed.md](idle-speed.md)),
- the torque structure holds a catalyst-heating reserve (`tqi_tq.c`),
- the air path uses the model for `maf_word` (see [air-path-and-load.md](air-path-and-load.md)),
- the air mass difference diagnosis (`maf_dif.c`, DTC `0D108h`) examines the heating.

## Exhaust temperature model (`asw/teg/teg_cold.c`, `asw/teg/teg_min.c`)

| item | content |
|---|---|
| static temperature | from the load, lambda and the efficiency loss |
| catalyst inlet and outlet | the static temperature, filtered up and down |
| cold-start air mass | the integral of the air mass after a cold start. `lv_maf_puls` bits 13 and 14 show that it passed its minimum for the inlet and outlet model. |
| fuel-cut protection | `lv_maf_puls` bit 15: the catalyst is too hot for a fuel cut-off (with hysteresis) |
| exhaust protection | a minimum ignition angle (`teg_min.c`) |

Temperatures are words, limited to `7FF0h`.

`asw/cat/cat_ls.c` also calculates the catalyst post-start delay:
the integrated air mass after a cold start against the delay that the catalyst temperature permits.

OBD mode 01 PIDs `3Ch` and `3Eh` show the catalyst temperatures (see [obd-services.md](obd-services.md)).

## Efficiency monitor (`asw/cat/cat_eff.c`)

The monitor compares the rear sensor signal with the expected value.
A good catalyst stores oxygen, so its rear signal moves less than the front signal.

The monitor uses the bank structure (`p_lam_bank1`):

1. **Steady conditions.** The lambda, speed and air mass averages must stay in their windows,
   and the throttle must be steady (`state_cat_diag` bit 2). The check runs each second call.
2. **Windows.** For each window, it calculates the mean of the rear sensor (+132h, +13Eh) and its deviations
   (+136h maximum, +138h sum, +13Ah last; bit 3 a sign change).
3. **Ratio.** The deviation divided by the value of a map (+140h), summed over several windows (+144h over +142h).
4. **Result.** The result (+130h) against `c_cat_max_diag`. If it is too high, DTC `dd282` (`lv_inh_fsd_cp` bit 2).

The step counter (+131h): 0 off, 1 ready, 2–3 counting, 4 and more evaluate, `FFh` done.

**Related functions:**

| function | file |
|---|---|
| rear sensor signal, envelopes, readiness | `asw/vls/vls_down.c` |
| the response of the rear sensor to the front, fuel system and purge plausibility, rear sensor DTCs (`0D2BAh`, `0D23Ch`) | `asw/vls/vls_down_2.c` |
| the two lambda diagnosis groups (task `12h`, `13h`) | `asw/cat/cat_ls.c` |
| rate-based monitor (IUMPR) | `asw/cat/cat_rbm.c` |

The NVM keeps a catalyst diagnosis byte (block `1B8h`, see [lambda-control.md](lambda-control.md)).

## Where to find the code

| subject | file |
|---|---|
| catalyst heating | `asw/ch.c` |
| exhaust temperature model | `asw/teg/teg_cold.c`, `asw/teg/teg_min.c` |
| efficiency monitor | `asw/cat/cat_eff.c`, `asw/cat/cat_ls.c`, `asw/cat/cat_rbm.c` |
| rear sensor | `asw/vls/vls_down.c`, `asw/vls/vls_down_2.c` |
