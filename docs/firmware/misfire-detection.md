# Misfire detection

This article describes how the ECU finds misfires from the crank speed,
how it counts them, and what it does when the misfire rate is too high.

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.

## Principle

A cylinder that does not burn gives no acceleration to the crankshaft.
Thus, the segment of that cylinder (180° crank, see [crank-cam-sync.md](crank-cam-sync.md)) takes more time.
The ECU calculates the "engine roughness" from the segment times and compares it with a threshold.

## Roughness (`asw/seg/seg_er_2.c`, `asw/seg/seg_er.c`)

For each segment:

1. **Correction.** The segment time is corrected for each segment.
   These corrections are learned (the threshold adaptation, `fac_thd_ad_er`), because the teeth of the wheel are not exactly equal.
2. **Derivatives.** `drv0` (from the difference of two segment times), `drv1`, `drv2` (filtered).
3. **Roughness.** `er_av` against its threshold. The threshold comes from maps by speed and air mass,
   with factors for AT/MT, the adaptation and the cylinder.
4. **Counters.** A roughness above the threshold counts as a misfire of that cylinder.

**Fade-out.** The detection stops in these conditions:

- the segment time is not valid,
- an air mass step,
- a large spread of the ignition angle between the cylinders,
- the cold start,
- the air mass below a minimum,
- throttle and A/C transients (`seg_er.c`, with a delay).

`asw/iga/iga_er.c` calculates the standard deviation of the roughness for each segment.
The ignition roughness adaptation uses it (see [ignition-and-knock.md](ignition-and-knock.md)).
`asw/sys/sys_er.c` has the preconditions of the roughness adaptation.

## Misfire rate (`asw/mis/mis_counters.c`)

The ECU counts the misfires of each cylinder in two windows:

| window | length | purpose | flag |
|---|---|---|---|
| A | 400 TDC | catalyst damage | `lv_er_carb_b4` bit 4 |
| B | 2000 TDC | emissions | `lv_er_carb_b4` bit 5 (bit 3: evaluated one time) |

The A counts are weighted (`0CA7Ah`). The B counts are at `0CA84h`.
Each window has its threshold.

Results:

- DTCs for each cylinder (`47h`–`4Ah`, records `0D4B2h` + `0Eh` × cylinder) and a multiple-misfire DTC,
- the injector of the worst cylinder can be switched off (`lv_er_carb_b4` bit 12),
- the catalyst-damage flag (`lv_er_carb_b4` bit 8) is kept in the NVM (block `578h`, `asw/mis/mis_b4.c`).

OBD mode 06 test IDs `A1h`–`A5h` show the misfire counts (see [obd-services.md](obd-services.md)).

## Other checks

| check | file | content |
|---|---|---|
| crankshaft oscillation | `asw/osc.c` | `drv0_er_sum_osc` against a threshold for each segment (`lv_carb_err` bits 9, 10) |
| ignition coils | `asw/igc.c` | the coil current; with a coil fault, the cylinder is taken out (see [ignition-and-knock.md](ignition-and-knock.md)) |
| injector outputs | `asw/sys/sys_combustion.c` | `Diag_IV_Combustion`: the output stages; the misfire inhibit bits from `dtc_cond_s1`–`s3` |

Without misfire detection (`lv_conf_mis`, `flags_fd8e` bit 2, clear), the coil diagnosis takes over the cylinder cut-off.

## Where to find the code

| subject | file |
|---|---|
| roughness, threshold, counters | `asw/seg/seg_er.c`, `asw/seg/seg_er_2.c` |
| misfire rate, DTCs | `asw/mis/mis_counters.c` |
| catalyst-damage flag (NVM) | `asw/mis/mis_b4.c` |
| roughness deviation, adaptation | `asw/iga/iga_er.c`, `asw/sys/sys_er.c` |
| crank oscillation | `asw/osc.c` |
| injector output diagnosis | `asw/sys/sys_combustion.c` |
