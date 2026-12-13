# Calibration, maps and the runtime library

This article tells you how the application reads its calibration:
scalars, curves (2D) and maps (3D).
It describes the axis search, the interpolation and the label prefixes.
It also compares the map layout in the firmware with the map layout in the A2L.
Most of the other articles use the information in this article.

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.

## The location of the calibration and the access to it

The calibration is the 64 KB at `0x90000`–`0x9FFFF`.
The data is in `cal/opengk01.dat`. The labels are in `cal/cal.inc`.
The application keeps the four data page pointers at fixed values:

| DPP | page | linear | contents |
|---|---|---|---|
| DPP0 | 24h | `0x90000`–`0x93FFF` | calibration, first 16 KB |
| DPP1 | 28h | `0xA0000`–`0xA3FFF` | the constant tables of the application (`inc/tables.inc`) |
| DPP2 | 25h | `0x94000`–`0x97FFF` | calibration, second 16 KB |
| DPP3 | 03h | `0xC000`–`0xFFFF` | RAM and SFRs |

C code uses the macros in `build/gen/include/cal.h`. The build makes this file from `cal.inc`.

| data | macro | note |
|---|---|---|
| a scalar below `0x98000` | `CAL_U8(c_x)`, `CAL_U16(c_x)`, `CAL_S8`, `CAL_S16` | a 16-bit access through DPP0 or DPP2. This access is fast. |
| a scalar at all addresses | `CAL_HU8(c_x)` … `CAL_HS16` | an `EXTS` access. It does not use the DPPs. |
| a curve, a map or an axis | `CAL_AT(ip_x)` | gives the page offset and the page. `Get_IP_*` uses these two values. |

The 297 labels from `0x98000` (pages 26h and 27h) have no `__near` form.
No DPP points to these pages.
Thus, `CAL_U8` gives a compiler error for these labels. This is correct.

## Label prefixes

| prefix | item | quantity |
|---|---|---|
| `c_` | scalar | approximately 1500 |
| `ip_` | curve or map, **interpolated** | approximately 470 |
| `id_` | curve or map, usually read **at a breakpoint** (no interpolation; `Read_Word_Far`, `Get_Word_*`) | approximately 100 |
| `ldp_` | an axis for one table | approximately 430 |
| `ldpm_` | an axis for more than one table | approximately 260 |
| `lc_`, `sst_`, `sstm_` | other OEM groups (see `cal.inc`) | |
| `g_9xxxx` | not identified. The name is the address. | approximately 70 |

The name of a table usually shows its inputs.
Example: `ip_er_std_thd__maf__n_32` is the "ER standard deviation threshold" for MAF and N_32.

In `cal.inc`, each label has an `;@a2l` line above it.
This line gives the type, the conversion, the axes and the description.
`tools/gen_a2l.py` makes the A2L from these lines.

In `cal.inc`, some labels have the mark "[OpenGK inferred axis]" and end in `*_pts`.
Each of these labels points to the first breakpoint of an axis.
No code uses these labels.

## The axis format

```
byte axis:  n (byte), then n ascending breakpoints (bytes)        1 + n bytes
word axis:  n (word), then n ascending breakpoints (words)        2 + 2n bytes
```

The axis contains its number of breakpoints. This number has the same width as the breakpoints.
The A2L uses the same format (`NO_AXIS_PTS_X 1 UWORD` in `RL_AXIS_UWORD`).

**A byte axis uses only the low byte of the input.**
Thus, if the input is more than 255, the result is *not* the last breakpoint.
The input wraps.
The caller must scale or limit the input before the lookup.

`tools/check_byte_axes.py` lists the C calls that give a wider value to a byte axis.
Use it after you add a lookup in custom code.
In the stock firmware, it lists five calls. They do not cause a problem with this calibration:

- `ti_cast.c` gives `vo`, the valve overlap. With this calibration, `vo` is not more than 173.
  If you change `c_cam_op_in`, `c_cam_op_ex` or `c_cam_ini_ex`, make sure that
  `(c_cam_op_in + c_cam_op_ex) / 2 + 200 - c_cam_ini_ex` stays below 256.
- `mis_counters.c` and `seg_er_2.c` (three calls) give the engine speed / 32. It wraps at 8192 rpm or more (an over-rev only).
- `teg_cold.c` gives `load`. Both callers give byte values.

## The lookup

There are two methods. Both use the same search and the same interpolation (`asw/rt/ip.h`).

**Search** (`ip_find`). The input is *x*. The axis has *n* breakpoints *b₀ … bₙ₋₁*.

- If `x ≤ b₀`: the index is 0 and the fraction is 0. The result is the first value.
- If `x ≥ bₙ₋₁`: the index is n−1 and the fraction is 0. The result is the last value.
- All other inputs: the index of the breakpoint at or below *x*, and
  `frac = (x − bᵢ) · 65536 / (bᵢ₊₁ − bᵢ)`.

**Interpolation** (`ip_lerp`): `y₀ ± |y₁ − y₀| · frac / 65536`.

- The result is **rounded half up**.
- The calculation is unsigned for the two directions.
- If the fraction is 0, the function does not read the adjacent value.
- A map interpolates along the row first (in two rows if necessary). Then it interpolates between the rows.
  It rounds after each step.

Thus, a result can be different by one count from a tool that uses floating point and rounds one time.

### Method 1: the split lookup (first the axes, then the table)

Most code uses this method (340 axis calls, 312 table reads).
The axis search keeps its result in RAM. The table read uses the result from RAM.
Example from `asw/iga/iga_er.c`:

```c
Get_IP_Word_Y_Axis(CAL_AT(ldp_maf_ip_er_std_thd), maf_word);   /* rows    -> ip_idx,   ip_frac   */
Get_IP_Byte_X_Axis(CAL_AT(ldp_n_32_ip_er_std_thd), n_32);      /* columns -> ip_idx_x, ip_frac_x, ip_n_x */
v = Get_IP_Word_3D_Table(CAL_AT(ip_er_std_thd__maf__n_32));
```

A curve needs only the Y axis and `Get_IP_*_2D_Table`.
In each function name, `_Byte_` or `_Word_` gives the width of the axis or the table.

**All code uses the same RAM** for the results (`ip_idx`, `ip_frac`, `ip_idx_x`, `ip_frac_x`, `ip_n_x`).
This is safe for these reasons:

- All lookups run in the scheduler loop.
- In the scheduler loop, one task cannot interrupt a different task.
- No interrupt handler does a lookup.

**Do not add a lookup to an ISR.**
It can change the RAM while a task is between its axis search and its table read.

You can use one axis result more than one time.
Do the search one time. Then read all the tables that use that axis (`ldpm_` axes are for this).

### Method 2: the descriptor lookup (one call)

There are 173 calls of this type.
A small descriptor in page 28h gives the table and its axes:

```
curve: data offset, data page, axis offset, axis page                         (struct ip2d)
map:   data offset, data page, axis 1 offset, page, axis 2 offset, page       (struct ip3d)
```

```c
v = Get_IP_Word_2D_Table_DWord_YByte(IP2D(ip2d_tia_t_is__near), tia_st);              /* asw/tia.c */
v = Get_IP_Word_3D_Table_DWord_XByte_YByte(IP3D(ip3d_cam_meas_max__near), n_32, toil);  /* asw/ivvt/ivvt_meas.c */
```

The descriptors are in `asw/sys/data_0xa0500.a66` (`DW POF x, PAG x`).
`inc/tables.inc` has the descriptors that C code uses by name.
This method keeps no results in RAM. Thus, the problem of the split lookup does not apply.

**Be careful with X and Y in the names of the 3D functions.**
R13 is the input for axis 1 (the rows).
R14 is the input for axis 2 (along a row).
In `…_XByte_YWord`, **X is axis 2**, with byte breakpoints.
Y is axis 1, with word breakpoints.
The OEM used these names. `asw/rt/rt_ip3d.c` keeps them.

### Lookups without interpolation

- `Get_Word_Y_Axis` and `Get_Byte_*_Axis` (`sys_axis.c`) search without a fraction.
- `Read_Table_Indexed`, `Read_Word_Far` and `Read_Byte_Far` (`sys_far.c`) read the table at that index.
- `Get_Word_2D_Table_DWord_*` and `Get_*_3D_Table_DWord_*` (`sys_dword.c`, `sys_tab3d.c`)
  are the descriptor versions.

The code reads most `id_` tables with these functions.
The result is the value of the breakpoint at or below the input (a step function).

## Maps in memory and in the A2L

The firmware keeps a map **row after row**.
There is one row for each breakpoint of the row axis.
Each row has one value for each breakpoint of the column axis.
In the split lookup, the **Y** axis call searches the row axis.
The **X** axis call searches the column axis.

The A2L uses `COLUMN_DIR`. **Its X axis is the row axis of the firmware.**
Example, `ip_er_std_thd__maf__n_32`:

| | firmware | A2L |
|---|---|---|
| MAF (8 breakpoints) | row axis, `Get_IP_Word_Y_Axis` | X (`x=ldp_maf_ip_er_std_thd`) |
| N_32 (8 breakpoints) | along a row, `Get_IP_Byte_X_Axis` | Y (`y=ldp_n_32_ip_er_std_thd`) |

A tuning tool shows MAF horizontally and N_32 vertically.
In the flash, the bytes go along N_32.
These two layouts agree. Thus, the A2L shows the maps correctly.

This is important if you read the bytes directly or add a map manually.
In the `;@a2l MAP` line, `x=` is the axis that you search with the **Y** axis call.

## Arithmetic functions

`inc/rt.h` declares the other functions of the runtime library
(`asw/rt/rt_sat.c`, `asw/sys/sys_mul.c`, `sys_div.c`).
These functions are in the fixed segment at `0xFE200`:

- add and subtract with saturation: `Sat_Add_U16`, `Sat_Add_S16`, `Sat_Add_U8`, `Sat_Sub_*` …
- fixed-point multiply with saturation: `Mul_Q15_Sat`, `Mul_S16_Q9_Sat`, `Mul_Q8_U8` …
  (Qn gives the position of the binary point of the second factor)
- multiply and divide with rounding: `MulDiv_U16`, `MulDiv_U16_Round_Sat`, `Div_U32_U16_Round` …
- limits and ramps: `Clamp_U16`, `Min_S16`, `Ramp_Toward_U16` (one step to a target)
- `Interp_U16` and `Interp_S16`: the same interpolation and rounding as the maps, for your own values

The "8-bit" functions return a word. Only the low byte of this word has a defined value.
The definition of each function gives its rounding and its limits.
Use these functions. Do not write new versions.
They use the same rounding as the OEM code.

## How to add a map

1. Find free space in the calibration.
   The erased area at the end (from `0x996CE`) is available.
   No DPP points to this area. Thus, use `CAL_AT` or `CAL_H*`.
2. Add the axes and the table to `cal/cal.inc` with `;@a2l AXIS …` and `;@a2l MAP …` lines.
   Copy a pair that is already in the file. Be careful with `x=` (see above).
   Add their bytes to `cal/opengk01.dat`.
3. Do the lookup with the split method. Search the Y axis first:
   ```c
   Get_IP_Word_Y_Axis(CAL_AT(ldp_my_rows), row_input);
   Get_IP_Byte_X_Axis(CAL_AT(ldp_my_cols), col_input);
   v = Get_IP_Word_3D_Table(CAL_AT(ip_my_map__rows__cols));
   ```
4. The calibration checksum zones end at `0x996CD` (README, *How the build works*).
   The calibration CRC does not include a table above this address.
   Make the zone larger, or accept this condition.
