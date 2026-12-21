# Temperatures, cooling fan, A/C and fuel pump

This article describes the temperature signals (coolant, oil, intake air),
the thermostat diagnosis, the cooling fan, the A/C compressor and the fuel pump.

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.

## Coolant temperature (`Acq_TCO_Mes` in `asw/tco_mes.c`)

| item | content |
|---|---|
| `tco_mes` | the measured value from the ADC sum (`v_tco_fil`) |
| range DTC | too high, or too low against the intake air temperature |
| `tco` | the value that the functions use. It follows `tco_mes`, unless a fault or a too large step holds it. |
| gradient DTC | a step that is not plausible |
| substitute model | `tco_sub_word`: integrated from the warm-up step of the air mass. With a fault, `tco` takes the model value. |
| rationality DTCs | the spread of the measurement against the spread of the model |

The substitute model has a state machine for intermittent faults:
0 idle, 1 and 2 debouncing, 3 confirmed, 4 waiting at a part-load cut, 5 cooling towards the start temperature.

The intake air temperature (`Acq_TIA_Mes`, `asw/tia.c`) has range, gradient and plausibility checks
(against the coolant after a cold soak).

`tco` goes to CAN frame `329h` byte 1 (see [can-bus.md](can-bus.md)).

## Thermostat diagnosis (`asw/th/th_thermostat.c`)

After a cold start (`lv_th_diag_act`, `flags_fd18` bit 4), the ECU watches the warm-up:
the times at part load, at low and high speed and at idle, and the coolant rise.
When the coolant gets to the opening temperature, the ECU judges the result:

| flag (bit of `flags_fd18`) | meaning |
|---|---|
| `lv_th_diag_end` (6) | done |
| `lv_err_th_det` (5) | the fault: the coolant model got to the opening temperature before the measured coolant |
| `lv_th_diag_inh` (7) | not valid: the drive was outside the conditions |
| `lv_tco_de_max_th_diag` (9) | the coolant rose too slowly for a valid result |

`asw/tco.c` has the preconditions (the warm-up time, the minimum coolant temperature for the closed loop).
`Diag_DTC_P0128` (`asw/comm/comm_ret.c`) sets the thermostat DTC.
The rate-based monitors are in `asw/th/th_det.c`, `asw/stuck/stuck_tco.c` and `asw/rng.c`.

## Oil temperature (`asw/toil/toil_fca.c`, `asw/toil/toil_s62e.c`)

| item | content |
|---|---|
| `toil_mes` | from the sensor voltage (`v_toil` over the sensor map) |
| `toil` | ramped onto `toil_mes`, or the model value if the sensor has a fault |
| DTCs | range (`0D5AEh`), stuck (`0D5BCh`), plausibility against the model and the coolant (`0D5D8h` low, `0D5CAh` high), summary (`0D5E6h`) |
| `toil_stop` | the oil temperature at engine stop, kept in the NVM (block `62Eh`) |

The IVVT uses `toil` (see [ivvt.md](ivvt.md)).

## Cooling fan (`asw/cfa.c`)

| item | content |
|---|---|
| fan stage | from coolant temperature maps, one for each A/C state (`state_cfa_new`, `state_cfa_1`), with hysteresis and a hold of the low stage |
| vehicle speed state | `vs_state_cfa`, with hysteresis |
| stage change delay | `t_cfa_rtd` |
| after-run | through the power latch (`lv_cdn_diag_maf_dif_ch_int` bits 2–4, `pwl_dly_ctr`) |
| outputs | relays (`state_out_fault` / diag bits 8–10) |

`Calc_TQ_Loss_ECF` (`asw/cfa.c`) gives the torque loss of the fan to the torque structure.

## A/C compressor

| function | file | content |
|---|---|---|
| A/C pressure | `asw/acp.c` | the sensor value `acp`, a state with three stages (`state_acp`, 3 also on a sensor fault), DTC `0D656h` |
| compressor torque loss | `asw/acc.c` | `tq_loss_acc` with fades at switch-on and switch-off |
| A/C request and release | `asw/accin/` | the input, delays (`AcComp_*` timers, see [architecture.md](architecture.md)) |
| coolant release | `asw/aj/aj_cyl.c` | `lv_act_aj` bit 15 |

### The A/C coding (`lv_conf_acc`)

`Restore_Conf_AC` (`asw/tooth/tooth_ac.c`) reads the coding byte at NVM `640h` after each reset:
`lv_conf_acc` is set ("fitted") if the byte is not `00h` or if the software is new (`lv_ecu_stat` bit 2).
The byte becomes `01h` then and is saved again (`NVM_Save_s640`).
`AcComp_AccIn_Ctl` also sets the coding when an A/C request input comes (`lv_im_acin` or `lv_im_accin`).
No code writes `00h`, and no code clears `lv_conf_acc`.
Thus, after a software update, the ECU of a car without A/C keeps the coding "fitted"; only an NVM byte of `00h` written from outside gives "not fitted".

Without an A/C, the request inputs stay inactive, so the compressor is never requested and its torque loss stays 0.
The coding then has these effects only:

| effect | where | without an A/C |
|---|---|---|
| A/C relay pulse at each start: if the ambient temperature is above `c_tam_min_acc_st`, the battery above `c_vb_min_acc_st` and the coolant within `c_hys_tam_acc_st` of the ambient temperature, the relay output is on for `c_t_accout_st_act` (20 × 10 ms = 200 ms, `tmr_accout_st_act`) | `AcComp_StartCond` (`tooth_ac_2.c`), called by the start path in `maf_pu.c` | the output switches with no load |
| the A/C relay output diagnosis (DTC `P1545`) | `diag_dur.c` | runs; if the output stage reports an open load for a pin with no relay, `P1545` is set (not tested: it depends on the driver hardware) |
| `30 13` (the relay test) and its state read | `comm_io_ctl.c`, `comm_lid.c` | permitted (else NRC `31h`) |

## Fuel pump (`asw/sw/sw_pump.c`, `asw/sw/sw_pump_2.c`)

The fuel pump relay is on CC5 / P2.5 (on) and CC12 / P2.12 (off).
At ignition on, the pump runs for `c_t_efp` (prime, `tmr_efp`).
Then it runs only while the engine turns (see `FuelPump_Out_6` in `asw/sched.c`).

## Where to find the code

| subject | file |
|---|---|
| coolant | `asw/tco_mes.c` |
| intake air | `asw/tia.c` |
| thermostat | `asw/th/th_thermostat.c`, `asw/tco.c` |
| oil | `asw/toil/toil_fca.c`, `asw/toil/toil_s62e.c` |
| fan | `asw/cfa.c` |
| A/C | `asw/acp.c`, `asw/acc.c`, `asw/accin/` |
| fuel pump | `asw/sw/sw_pump.c`, `asw/sw/sw_pump_2.c` |
