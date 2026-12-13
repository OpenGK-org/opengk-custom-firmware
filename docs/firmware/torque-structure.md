# The torque structure

This article describes how the ECU coordinates the torque requests and turns them into air, ignition and fuel.
All requests and interventions are torques. The ECU selects one torque set point,
then the air path (slow) and the ignition (fast) make it.

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. The torque structure has many functions.
> This article shows their sequence and purpose, not each formula.
> [findings.md](findings.md) has a list of the open questions.

## The four torque tasks

The scheduler runs four tasks in sequence at the 10 ms level (middle ring, codes `04h`–`07h`, see [architecture.md](architecture.md)):

| task | functions | content |
|---|---|---|
| `Task_TQ_Limits` (`04h`) | `Calc_TQI_Max`, `Calc_Fac_TQ_Req_TPS`, `Calc_Fac_TQ_Req`, `Calc_TQ_Loss` (each second call); `Calc_N_SP_IS_MAX`, `Calc_TQ_Add_IS_Pred`, `Calc_TQ_ADD_CP` | the torque limits, the request factors of the pedal, the losses, the idle and purge reserves |
| `Task_TQ_Clu` (`05h`) | `Calc_TQ_St`, `Calc_N_PRED_MAX_LIM`, `Calc_TQ_Loss_Sum`, `Calc_TQ_Req_Clu`, `Calc_TQ_Req_Tra` | the start torque, the speed limit prediction, the sum of the losses, the clutch torque request, the transmission request |
| `Task_TQI_Coord` (`06h`) | `Calc_TQI_Ref_Bas`, `Calc_TQ_Add_Coord`, `Calc_TQI_GS_FAST_DEC`, `Calc_TQI_ASR_FAST`, `Calc_TQI_MSR`, `Calc_TQI_Req_MinMax` | the reference torque, the reserves, the gear-shift, ASR and MSR interventions, the minimum/maximum selection |
| `Task_TQ_Control` (`07h`) | `Calc_TQ_DIF_P_D_IS`, `Calc_Act_AJ`, `Calc_AntiJerk_Filt`, `Calc_TQI_Sp`, `Calc_Eff_Lamb`, `Calc_maf_sp`, `Calc_EFF_IGA`, `Calc_TQE`, `Calc_TQI_AV_EMS` | the idle controller, the anti-jerk, the torque set point, the efficiencies, the air mass set point, the actual torque |

## From pedal to set point

```
pedal / throttle ──> driver request (driv.c, tq_req.c)
                        + losses (tqfr.c: friction, A/C, purge reserve)
                        + reserves (tqi_tq.c: catalyst heating, transmission; tq_isc.c: idle)
                        ──> clutch torque request
external requests:  TCU (gear shift, tqi_gs_req)   TCS (ASR tqi_asr_req, MSR tqi_msr_req)
                        ──> min/max selection (tqi_msr.c)
limits:             speed limiter (n_max.c, tqi_n_max), torque limits (driv.c)
                        ──> indicated torque set point (tqi_tqe.c)
```

| file | content |
|---|---|
| `asw/driv.c` | the request factors from the pedal or throttle, the minimum from the air mass, the indicated torque limits. (It also has the IVVT solenoid temperature model.) |
| `asw/tq/tq_req.c` | the clutch torque request and the request factor |
| `asw/tq/tq_gs.c` | the minimum clutch torque, the driver request, the gear-shift reduction |
| `asw/tqfr.c` | the torque losses, the start friction torque, the purge reserve. The maps are offset by 8000h. |
| `asw/tqi/tqi_tq.c` | the reserves: catalyst heating and transmission (`lv_act_cle_slv_ivvt` bits 12–14) |
| `asw/tqi/tqi_msr.c` | the minimum/maximum selection; ASR fast torque; MSR (engine drag) torque; the trailing throttle minimum (`lv_asr_act` bits) |
| `asw/n_max.c` | the engine speed limiter: a PI controller on the predicted speed gives `tqi_n_max` |
| `asw/tqi/tqi_tqe.c` | the indicated torque set point, the decision for a torque intervention, the actual torque and the reference torques |

The CAN1 torque requests come from the TCU (`43Fh`) and the TCS (`153h`) (see [can-bus.md](can-bus.md)).
The ECU sends its torques back in `316h`.

## From set point to actuators

| path | speed | how |
|---|---|---|
| air | slow | `Calc_maf_sp` makes the air mass set point. The idle actuator and the throttle path follow it (see `idle-speed.md`). `red.c` gives charge reduction factors (A/T, driveability, A/C, temperature and pressure; 40h = 1.0). |
| ignition | fast | `Calc_EFF_IGA` gives the efficiency of the ignition angle. If the set point is lower than the torque of the air, the ignition is retarded (`iga_mpl.c`: torque intervention by ignition, `lv_iga_tra_knk` bit 4). |
| fuel | fast | cylinder cut-off (`cyl.c`) and fuel cut-off (see [fuel-injection.md](fuel-injection.md)) |

`Calc_TQE` and `Calc_TQI_AV_EMS` calculate the actual torque (`tqi_av`, `tqi_av_ems`) from the air, the ignition efficiency and the lambda efficiency (`Calc_Eff_Lamb`).

## Idle and anti-jerk

| function | file | content |
|---|---|---|
| idle speed controller | `asw/tq/tq_isc.c` | a P-D term and an I term. It adds torque to hold the idle speed. See `idle-speed.md`. |
| idle torque adaptation | `asw/tq/tq_dif.c` | integrators of the idle torque difference, with and without A/C, with and without the torque converter |
| anti-jerk | `asw/aj/aj_anti.c` | a reference speed from the clutch torque and the vehicle mass. The difference to the engine speed, band-pass filtered, gives the intervention `tq_dif_aj`. |

## Where to find the code

| subject | file |
|---|---|
| task bodies | `asw/hi/hi_iga.c` |
| requests, limits | `asw/driv.c`, `asw/tq/tq_req.c`, `asw/tq/tq_gs.c` |
| losses, reserves | `asw/tqfr.c`, `asw/tqi/tqi_tq.c` |
| interventions, selection | `asw/tqi/tqi_msr.c` |
| set point, actual torque | `asw/tqi/tqi_tqe.c` |
| speed limiter | `asw/n_max.c` |
| charge reduction | `asw/red.c` |
| idle, anti-jerk | `asw/tq/tq_isc.c`, `asw/tq/tq_dif.c`, `asw/aj/aj_anti.c` |
