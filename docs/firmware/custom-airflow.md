# Extended airflow range (custom)

This firmware measures airflow up to 2048 kg/h (the stock firmware: 1024 kg/h).
Thus you can use a larger MAF sensor, for example on an engine with forced induction.

The larger range does not calibrate the sensor.
You must calibrate the MAF linearisation table for the sensor that is installed.

## MAF scaling

The linearisation table (`id_maf_tab`) contains half of the original raw values.
When a raw value is odd, the half is rounded down.

The unit of one count is 0.03125 kg/h (`cv_kg_per_h_2`, A2L formula `0.03125 * X`).
The value is an unsigned 16-bit word.
Thus the largest value is 65535 × 0.03125 = 2047.96875 kg/h.
The A2L generator calculates this limit from the data type. It does not contain a fixed limit.

Three calculations in `asw/maf/maf_thr.c` change with the table:

| calculation | stock | this firmware |
|---|---|---|
| the average of the samples, path 1 | divided by 2 × the sample count | divided by the sample count |
| the average of the samples, path 2 | divided by 2 × the sample count | divided by the sample count |
| the pulsation (`maf_puls`) | divided by `n_eng` × 8 | divided by `n_eng` × 4 |

The table values are half as large, so the pulsation divisor is also half as large.
Thus `maf_puls` has the same physical value as in the stock firmware, and its calibration (`ip_maf_puls_max__n`) stays correct.

## MAF diagnosis

The high-flow diagnosis (`c_maf_max_diag`, `C_MAF_MAX_DIAG`, in `asw/maf/maf_tps.c`) keeps its default value of 650 kg/h.
This value is less than the measurement range of 2048 kg/h.
Set it for your engine:

- If the normal airflow is always much less than 650 kg/h, keep the default.
- If not, log the airflow and find the maximum.
  Then set a threshold that is higher than the normal peaks, but in the calibrated range of the sensor.
  Example: for a logged maximum of 1100 kg/h, 1300 kg/h is possibly correct.
- Do not set the threshold to the largest value (2047.96875 kg/h).
  At this value, the high-flow check cannot operate.

**Note:** This threshold does not limit the airflow value.
It also does not make the fuel and load maps larger.
Examine the axes of those maps for the airflow of your engine.

## Where to find the code

| subject | file |
|---|---|
| the averages and the pulsation | `asw/maf/maf_thr.c` |
| the high-flow diagnosis | `asw/maf/maf_tps.c` |
| the table and the threshold | `cal/cal.inc` (`id_maf_tab`, `c_maf_max_diag`), `cal/opengk01.dat` |
| the A2L conversion | `inc/a2l.inc` (`cv_kg_per_h_2`) |
