# Estimated boost for logging (custom)

This firmware calculates an estimate of the manifold pressure and of the boost pressure.
These values are for logging only. No engine control function uses them.

The A2L has three measurements:

| measurement | unit | meaning |
|---|---|---|
| `map_est` | hPa, absolute | the manifold pressure, calculated from the measured airflow and the air charge model |
| `boost_est` | hPa, gauge | the pressure above the ambient pressure; 0 when the manifold pressure is less than the ambient pressure |
| `boost_est_available` | 0 / 1 | 1: the inputs are correct for the calculation; 0: there is no estimate |

Example: `map_est` = 2000 hPa and an ambient pressure of 1000 hPa give `boost_est` = 1000 hPa (1 bar).

When you examine the estimate, also log `amp`, `maf_kgh_mes`, `eff_vol_slop` and `eff_vol_ofs`.

`OGK_EstimateBoost` (`custom/boost_estimate.c`) calculates the values each time that `Calc_AirCharge_Model` (`asw/map.c`) runs.
The values do not change `map`, `amp`, the load, the fuel, the ignition or the pressure adaptation.
A reset of the pressure model (`asw/ar/ar_amp.c`) sets the three values to 0.

## Calculation

The air charge model calculates the cylinder flow from the manifold pressure:

```text
flow_raw = max(0, min(65535, map_raw * slope_raw >> 11) - offset_raw)
```

When the engine operates in a steady condition, the measured airflow is approximately the cylinder flow.
The estimate uses this formula in the opposite direction, and rounds to the nearest pressure count:

```text
map_est_raw   = ((maf_kgh_mes_raw + eff_vol_ofs_raw) * 2048 + eff_vol_slop_raw / 2) / eff_vol_slop_raw
boost_est_raw = max(map_est_raw - amp_raw, 0)
```

The divisions truncate. The numerator is a 32-bit value.
The two pressures use the same unit as `map`: 5434 / 65535 hPa per count.
Thus the largest `map_est` is 5434 hPa absolute.

The values are in RAM at `0D7F0h`–`0D7F4h` (`map_est`, `boost_est`, `boost_est_available`).
This area is the unused end of the application RAM, after the CCP data.
The start-up RAM initialisation (to `0D7FFh`) clears it.

## When there is no estimate

The function sets the three values to 0 and `boost_est_available` stays 0 if one of these conditions is true:

- the engine speed (`n_eng`) is 0;
- a MAF or intake air temperature fault flag is set (`lv_maf_err`, `lv_maf_plaus_err`, `lv_err_maf_det`, `lv_err_maf_plaus_det`, `lv_tia_err`, `lv_tia_plaus_err`);
- the slope (`eff_vol_slop`) or the ambient pressure (`amp`) is 0;
- the measured airflow is 0 or at its largest value (`FFFFh`);
- the airflow plus the offset is `FFFFh` or more.
  The model limits its product to 65535 before it subtracts the offset.
  Thus a limited product has no unique inverse, also when the offset makes the final flow smaller;
- the result is too large for a 16-bit word.

Always log `boost_est_available`.
It shows the difference between "no estimate" and a correct estimate of 0 boost.

## Accuracy

`boost_est_available` = 1 means only that the inputs passed the checks above.
It does **not** mean that the pressure is accurate, and it does not mean that the estimate is correct during transients.

These effects can make the measured airflow different from the cylinder flow:

- throttle movement;
- the filling of the manifold and of the charge pipes;
- exhaust gas recirculation;
- the heating of the air in the compressor, and recirculation.

Also, the volumetric efficiency and temperature calibration of the stock model is possibly not accurate under boost.
The calculation does not correct these effects.

Validate the estimate before you use it for tuning decisions.
This function does not control the boost, and it does not replace a MAP sensor.

## Where to find the code

| subject | file |
|---|---|
| the calculation | `custom/boost_estimate.c`, `custom/custom.h` |
| the call | `asw/map.c` (`Calc_AirCharge_Model`) |
| the reset | `asw/ar/ar_amp.c` |
| the RAM and the A2L measurements | `inc/zone_syms.inc` (`map_est`, `boost_est`, `boost_est_available`) |
