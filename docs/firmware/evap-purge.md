# EVAP: canister purge and leak diagnosis

This article describes the evaporative emission system:

- **the canister purge:** the ECU opens the purge valve, and the fuel vapour from the canister goes into the intake. The ECU must then inject less fuel.
- **the leak diagnosis (DiagCP):** the ECU closes the system and examines the tank pressure for leaks.

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.

## Configuration

| flag | content |
|---|---|
| `conf_cp` | a purge valve is installed. Without it, the purge functions do nothing. |
| `conf_diagcp` | the leak diagnosis is installed (tank pressure sensor, shut-off valve) |

OBD mode 01 shows PIDs `2Eh` (commanded purge), `2Fh` and `32h` (EVAP pressure) only with these flags (see [obd-services.md](obd-services.md)).

## Canister purge

### Release (`asw/cp/cp_purge_3.c`)

`CanPurge_State_Ctl` releases the purge (`lv_cp_ena`, `flags_fd3a` bit 5) if all these conditions are true:

- the start is complete (`lv_ast` bit 2 clear, `lv_pl` bit 4 clear),
- the time after start `t_ast` is more than `t_ast_min`,
- the coolant is warm (`tco` ≥ `c_tco_min_cp`),
- no cut-off condition (`lv_cdn_diag_maf_dif_ch_int` bit 11).

If a condition fails, all purge states go back to 0.

### Phases

`EvapEmission_Duration_TCP` alternates purge phases and adaptation phases (`cp_t_state`):

| `cp_t_state` | phase | length |
|---|---|---|
| 1 | the first purge phase | `c_t_1_cp` |
| 2 | the next purge phases | `c_t_2_cp` |
| 3 | adaptation between the phases | `c_ti_t_ad_1` (+ the rest of a phase that ended early) |

A purge phase ends early at low load (`cl_mmv` < `c_cl_min_cp`).
In the adaptation phase the purge is closed, and the lambda adaptation can learn without the vapour.

### The relative flow (`asw/cp/cp_flow.c`)

`CanPurge_Calc_RelFlow` calculates the relative purge flow by `cp_state`:

| `cp_state` | flow |
|---|---|
| 1 | closing |
| 2 | to its minimum, or to the requested value |
| 3 | integrating, while the lambda disturbance permits |
| 4 | from the vapour concentration |
| 5 | closing at the rate of the air mass |
| 6 | waiting for the ramp |

It also calculates the lambda disturbance that the purge causes (`lam_dif_cp`, `ti_lam_cp_1`).
An interruption (`cp_norm_deac_state` 1 or 2) holds the purge and saves its values.
After the interruption, the purge continues in state 3 or 4.

### Limits and hold reasons (`CanPurge_Calc_Limits`)

The maximum fuel flow (`ip_fuel_flow_max_cp__n_32__maf`) and the maximum relative flow (`ip_rel_flow_max_cps__n_32__maf`)
come from maps over engine speed and air mass.
The purge is held (`flags_fd3a` bits 7–13; the lowest set bit is the reason):

| bit | flag | reason |
|---|---|---|
| 7 | `cp_hold_lam` | the lambda controller is near its limit (`ip_ti_lam_max_cp__tia`) |
| 8 | `cp_hold_stop` | injection inhibited, power-up cut, a close request, low manifold pressure (`prs_cps`), or a limit of 0 |
| 9 | `cp_hold_phase` | the adaptation phase, or the temperatures |
| 10 | `cp_hold_lam_state` | the state of the lambda controller |
| 11–13 | `cp_flow_test`, `cp_intr`, `cp_intr_max` | the flow test and the fuel cut-off ramp |

The sensor diagnosis also holds the purge (reason 8): `lam_lim_vls_diag` (`flags_fd40` bit 7) is set while the lambda controller is at its limit.

### Valve and flow (`asw/cps.c`)

| item | content |
|---|---|
| flow set point and PWM duty | each second call |
| dynamics | a second-order delay of the relative flow and of the purge air mass |
| adaptation | the duty offset of the solenoid (`CanPurgeSol_Adapt`, task `1Bh`) |

The purge valve is a software PWM on CC11 (P2.11, `asw/sys/sys_ccpwm.a66`).

### Fuel and torque

- `asw/fuel/fuel_flow.c` calculates the fuel flow of the purge and its adaptation (`fuel_flow_add_ad_cp`).
  `ti_add_ad_cp_1` removes this fuel from the injection time (see [fuel-injection.md](fuel-injection.md)).
- `asw/tqfr.c` holds a torque reserve for the purge.
- The purge tasks are `CanPurge_Ctl_Entry` (`19h`, 100 ms level) and `CanPurge_Calc_PWM_Prs` (`1Ah`, 10 ms level).

## Leak diagnosis (DiagCP)

The diagnosis uses a differential tank pressure sensor and a shut-off valve.
`DiagCP_State_Dispatch` (`asw/diagcp/diagcp_intr.c`) is a state machine:

| state | step |
|---|---|
| 1 | the pressure noise: its spread and slope over `c_t_1_dif_diagcp` |
| 2 | the purge valve closes |
| 3 | the shut-off valve delay |
| 4 | the pressure settles |
| 5 | the pressure offset |
| 6 | the base model: integrate the pressure; the mechanics check |
| 7, 8 | the evacuation: the purge valve opens with the shut-off valve closed. The manifold vacuum pulls the tank pressure down. The gradient gives the volume. If the time runs out or lambda shifts, a leak DTC. |
| 9 | the pressure slope after the evacuation |
| 10 | the model evaluation: the leak diameter and its DTCs, or the vapour check |
| 14, 15 | the vapour check: the purge flow against the lambda shift |
| 11, 12 | the end: the diagnosis is finished, then the purge closes |

An interruption state holds or stops the diagnosis if the conditions change.

### The pressure sensor (`asw/dtp/dtp_cp.c`)

- samples in a 16-entry ring (`0F7EEh`); the mean of the last 10,
- the pressure `dtp_sword` in a 4-entry ring, its mean `dtp_mv`,
- DTCs: range, shut-off valve, plausibility (pressure, speed and air mass spans), noise.

The 5 ms scheduler step fills the pressure ring if `conf_diagcp` is set (see [architecture.md](architecture.md)).

### Other functions

| function | file |
|---|---|
| configuration, preconditions, sample window | `asw/diagcp/diagcp_nok.c` |
| pressure model, leak scale, volume | `asw/diagcp/diagcp_cp_2.c` |
| evacuation slope | `asw/evac.c` |
| in-use counters of the diagnosis (NVM block `200h`) | `asw/evap/evap_s200.c` |
| rate-based monitors (IUMPR): small and large leak, noise, solenoid mechanics | `asw/leak.c`, `asw/noise.c`, `asw/mecha.c`, `asw/evap/evap_ratio.c` |

## Where to find the code

| subject | file |
|---|---|
| purge task, states | `asw/cp/cp_deac.c`, `asw/cp/cp_purge.c` |
| relative flow, interruption | `asw/cp/cp_flow.c` |
| release, phases, limits | `asw/cp/cp_purge_3.c` |
| valve, flow, adaptation | `asw/cps.c` |
| fuel of the purge | `asw/fuel/fuel_flow.c` |
| leak diagnosis | `asw/diagcp/*.c`, `asw/dtp/dtp_cp.c`, `asw/evac.c` |
| counters, monitors | `asw/evap/*.c`, `asw/leak.c`, `asw/noise.c`, `asw/mecha.c` |
