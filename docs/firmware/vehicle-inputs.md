# Vehicle inputs: speed, gear, VIN and other signals

This article describes the inputs from the vehicle: the vehicle speed, the gear,
the wheel speeds, the VIN and the ambient temperature model.

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.

## Vehicle speed

The ECU has two vehicle speed inputs (`asw/sys/sys_ccpwm.a66`):

| input | pin | capture | timer |
|---|---|---|---|
| 1 | P7.6 | CC30 | T8 |
| 2 | P2.13 | CC13 | T1 |

Each `vs1_div` / `vs2_div` edge, the interrupt adds the edges to the pulse counter
and puts the period (32 bits) into a 16-entry ring (`0FB08h`, `0FB4Eh`).

`asw/tps/tps_vs.c` makes the vehicle speed `vs` from the ring:

| item | content |
|---|---|
| source | `conf_vs`: 0 one input, 1 or 2 the learned input, 3 learning |
| measuring structures | `vs1_state` (`0CDE0h`), `vs2_state` (`0CDECh`): state, speed, timeout, ring indexes |
| diagnosis | plausibility DTCs, and the ratio between engine speed and vehicle speed |

The vehicle speed goes to OBD PID `0Dh` and to CAN frame `316h`.
The distance since the DTC clear comes from the pulse count (`comm_obd.c`).

## Gear (`asw/gr.c`)

With a manual gearbox, the ECU calculates the gear from the ratio of engine speed to vehicle speed:

1. `n_vs_ratio`, filtered by speed and gear,
2. the gear that this ratio gives (`gr_sub`),
3. `gr_mt` takes it after `c_gear_dly_n` calls with the same answer (faster from neutral).

`lv_ch` bit 6 shows that the drive train is engaged (clutch switch, speed rise after a shift, throttle, speed difference).

With an automatic gearbox, the gear comes from the TCU on CAN (`43Fh`, see [can-bus.md](can-bus.md)).
The transmission coding is in the NVM (`asw/tcu/tcu_s5aa.c`: TCU present, automatic).

## Wheel speeds

The ABS sends the four wheel speeds on CAN (`1F0h`): `wheel_fl_tcs` … `wheel_rr_tcs`.
If the frame does not come, `CAN1_SetDefault_WheelSpeeds` sets default values.

## VIN

The VIN has 17 bytes in page 0 at `3E1Dh` (the boot info area). It is erased (`FFh`) on a new ECU.

| function | file | content |
|---|---|---|
| `Check_VIN_Programmed` | `asw/sys/sys_vin.c` | examines if the VIN area is still erased |
| `KWP_SID3B_WriteBlock90` | `asw/sys/sys_vin.c` | KWP `3B 90`: writes the VIN (up to three writes, counted in `kwp_lid90_idx`) |
| `Write_VIN_Block` | `asw/sys/sys_programmed.a66` | the flash write to `3E1Dh` (through the bootloader) |
| VIN diagnosis | `asw/vin.c` | without a VIN (if the coding asks for it), the ECU reports DTC `44h` |

OBD mode 09 type `02` sends the VIN from the calibration, or from `3E1Dh` if `c_conf_kwp_io_vin` is not 0 (`Set_Conf_KWP_IO_VIN` copies it to `lv_maf_trim` bit 0). The calibration VIN is `c_kwp_io_vin_1`…`_17` (`90207h`–`90217h`). In `opengk01.dat`, the switch and the calibration VIN are all 0 (see [obd-services.md](obd-services.md)).

## Ambient temperature model (`asw/tam.c`)

`tam` is a model of the ambient temperature:
from the intake air temperature when the car moves long enough,
never above the intake air or coolant temperature at start, limited to `11h`–`B8h`.
The NVM keeps it (byte `643h`).

## Manifold pressure sensor (`asw/mwss/`)

| file | content |
|---|---|
| `mwss_sample.c` | plausibility: minimum, maximum and difference of the sensor voltage over `c_nr_mwss_sample` samples, moving and standing |
| `mwss_vdif.c` | the voltage difference diagnosis (DTC records `0D140h`, `0D14Eh`), the maximum difference in the NVM (`642h`) |

## Where to find the code

| subject | file |
|---|---|
| vehicle speed capture | `asw/sys/sys_ccpwm.a66`, `asw/sys/sys_ccpwm_rst.c` |
| vehicle speed, plausibility | `asw/tps/tps_vs.c` |
| gear | `asw/gr.c` |
| transmission coding | `asw/tcu/tcu_s5aa.c` |
| wheel speeds | `asw/comm/comm_can1.c`, `asw/tcu/tcu_default.c` |
| VIN | `asw/sys/sys_vin.c`, `asw/vin.c`, `asw/sys/sys_programmed.a66` |
| ambient temperature | `asw/tam.c` |
| manifold pressure sensor | `asw/mwss/*.c` |
