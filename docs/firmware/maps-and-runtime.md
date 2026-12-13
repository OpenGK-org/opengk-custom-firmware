# Calibration, maps and the runtime library

How the application reads its calibration: scalars, curves (2D) and maps (3D).
It covers how an axis lookup and the interpolation work, what the label
prefixes mean, and how the firmware's map layout lines up with the A2L. Most of
the other articles assume this one.

> Reverse-engineered firmware: names and readings below are checked against the
> code, but some are still inferences. Doubts go to [findings.md](findings.md).

## Where calibration lives and how code reaches it

The calibration is the 64 KB at `0x90000`–`0x9FFFF` (`cal/opengk01.dat`,
labels in `cal/cal.inc`). The application keeps three data page pointers fixed:

| DPP | page | linear | holds |
|---|---|---|---|
| DPP0 | 24h | `0x90000`–`0x93FFF` | calibration, first 16 KB |
| DPP1 | 28h | `0xA0000`–`0xA3FFF` | the application's constant tables (`inc/tables.inc`) |
| DPP2 | 25h | `0x94000`–`0x97FFF` | calibration, second 16 KB |
| DPP3 | 03h | `0xC000`–`0xFFFF` | RAM and SFRs |

From C (`build/gen/include/cal.h`, generated from `cal.inc`):

| you need | use | note |
|---|---|---|
| a scalar below `0x98000` | `CAL_U8(c_x)`, `CAL_U16(c_x)`, `CAL_S8`, `CAL_S16` | a 16-bit access through DPP0/DPP2: fast |
| a scalar anywhere | `CAL_HU8(c_x)` … `CAL_HS16` | `EXTS` access, independent of the DPPs |
| a curve, map or axis | `CAL_AT(ip_x)` | expands to the page offset and page that `Get_IP_*` takes |

The 297 labels from `0x98000` up (pages 26h/27h) have no `__near` form, because no
DPP maps them. `CAL_U8` doesn't compile for them, which is intended.

## Label prefixes

| prefix | what | count |
|---|---|---|
| `c_` | scalar | ~1500 |
| `ip_` | curve or map, **interpolated** | ~470 |
| `id_` | curve or map, usually read **at a breakpoint** (no interpolation; `Read_Word_Far`, `Get_Word_*`) | ~100 |
| `ldp_` | an axis used by one table | ~430 |
| `ldpm_` | an axis shared by several tables | ~260 |
| `lc_`, `sst_`, `sstm_` | other OEM groups (see `cal.inc`) | |
| `g_9xxxx` | not identified yet; the name is the address | ~70 |

A table's name usually lists its inputs: `ip_er_std_thd__maf__n_32` is "ER
standard deviation threshold" over MAF and N_32. Each label has an `;@a2l`
line above it in `cal.inc` with its type, conversion, axes and description, and
`tools/gen_a2l.py` builds the A2L from those lines.

The `*_pts` labels marked "[OpenGK inferred axis]" in `cal.inc` point at an
axis's first breakpoint. No code uses them.

## Axis format

```
byte axis:  n (byte), then n ascending breakpoints (bytes)        1 + n bytes
word axis:  n (word), then n ascending breakpoints (words)        2 + 2n bytes
```

The breakpoint count is stored in the axis itself, in the axis's own width.
The A2L describes it the same way (`NO_AXIS_PTS_X 1 UWORD` in `RL_AXIS_UWORD`).
A **byte axis compares only the low byte of the input**, so an input above 255
is *not* clipped to the last breakpoint. It wraps. A caller has to scale or
saturate it first.

## The lookup

There are two styles. Both use the same search and interpolation (`asw/rt/ip.h`).

**Search** (`ip_find`): for input *x* on an axis of *n* breakpoints *b₀ … bₙ₋₁*

- `x ≤ b₀` gives index 0 and fraction 0, so the result is clamped to the first value;
- `x ≥ bₙ₋₁` gives index n−1 and fraction 0, so the result is clamped to the last value;
- otherwise the breakpoint at or below *x*, and
  `frac = (x − bᵢ) · 65536 / (bᵢ₊₁ − bᵢ)`.

**Interpolation** (`ip_lerp`): `y₀ ± |y₁ − y₀| · frac / 65536`, **rounded half
up**, in unsigned arithmetic either way. A fraction of 0 doesn't read the
neighbour. A map interpolates along the row first (in both rows when
needed), then between the rows, rounding at each step. Results can therefore
differ by one count from a tool that interpolates in floating point and
rounds once.

### Style 1: the split lookup (axes, then table)

This is the common style (340 axis calls, 312 table reads). The axis searches leave
their result in RAM, and the table read picks it up from there:

```c
Get_IP_Word_Y_Axis(CAL_AT(ldp_maf_ip_er_std_thd), maf_word);   /* rows    -> ip_idx,   ip_frac   */
Get_IP_Byte_X_Axis(CAL_AT(ldp_n_32_ip_er_std_thd), n_32);      /* columns -> ip_idx_x, ip_frac_x, ip_n_x */
v = Get_IP_Word_3D_Table(CAL_AT(ip_er_std_thd__maf__n_32));
```

(from `asw/iga/iga_er.c`). A curve needs only the Y axis and
`Get_IP_*_2D_Table`. `_Byte_`/`_Word_` in each name is the width of that axis or table.

The RAM in between (`ip_idx`, `ip_frac`, `ip_idx_x`, `ip_frac_x`, `ip_n_x`) is
**shared by everyone**. That works because every lookup runs in the scheduler
loop, where tasks don't interrupt each other. No interrupt handler does a lookup.
**Don't add one to an ISR**: it would corrupt a lookup that a task has half
finished.

An axis result can be reused. Search an axis once and read several tables that
share it (`ldpm_` axes exist for this).

### Style 2: the descriptor lookup (one call)

There are 173 call sites. A small descriptor in page 28h names the table and its axes:

```
curve: data offset, data page, axis offset, axis page                         (struct ip2d)
map:   data offset, data page, axis 1 offset, page, axis 2 offset, page       (struct ip3d)
```

```c
v = Get_IP_Word_2D_Table_DWord_YByte(IP2D(ip2d_tia_t_is__near), tia_st);              /* asw/tia.c */
v = Get_IP_Word_3D_Table_DWord_XByte_YByte(IP3D(ip3d_cam_meas_max__near), n_32, toil);  /* asw/ivvt/ivvt_meas.c */
```

The descriptors live in `asw/sys/data_0xa0500.a66` (`DW POF x, PAG x`), and the
ones C uses by name are in `inc/tables.inc`. Descriptors have no RAM in between, so
they don't have the sharing issue of the split lookup.

**Watch the OEM's X/Y names in the 3D function names.** R13 goes with axis 1 (the
rows) and R14 with axis 2 (along a row). In `…_XByte_YWord`, **X is axis 2** with
byte breakpoints and Y is axis 1 with words. That's backwards from what the name
suggests, but it's how the OEM named them (`asw/rt/rt_ip3d.c` keeps the names).

### Not interpolated

`Get_Word_Y_Axis`/`Get_Byte_*_Axis` (`sys_axis.c`) search without a fraction,
and `Read_Table_Indexed`, `Read_Word_Far` and `Read_Byte_Far` (`sys_far.c`) read at that
index. `Get_Word_2D_Table_DWord_*` and `Get_*_3D_Table_DWord_*` (`sys_dword.c`,
`sys_tab3d.c`) are the descriptor versions. Most `id_` tables are read this way:
the value of the breakpoint at or below the input, a step function.

## Maps in memory and in the A2L

A map is stored **row by row**. There is one row per row-axis breakpoint, and each row
holds one value per column-axis breakpoint. In the split lookup the row axis is
the **Y** axis call and the columns are the **X** axis call.

The A2L uses `COLUMN_DIR` with its **X axis = the firmware's row axis**. For
`ip_er_std_thd__maf__n_32`:

| | firmware | A2L |
|---|---|---|
| MAF (8 breakpoints) | row axis, `Get_IP_Word_Y_Axis` | X (`x=ldp_maf_ip_er_std_thd`) |
| N_32 (8 breakpoints) | along a row, `Get_IP_Byte_X_Axis` | Y (`y=ldp_n_32_ip_er_std_thd`) |

A tuning tool shows MAF across and N_32 down, and the bytes in flash run along
N_32. This is consistent, so the A2L displays the maps correctly. It matters
when you read raw bytes or add a map by hand: in the `;@a2l MAP` line, `x=`
is the axis you search with the **Y**-axis call.

## Arithmetic helpers

`inc/rt.h` declares the rest of the runtime library (`asw/rt/rt_sat.c`,
`asw/sys/sys_mul.c`, `sys_div.c`), which lives in the fixed segment at `0xFE200`:

- saturating add/subtract: `Sat_Add_U16`, `Sat_Add_S16`, `Sat_Add_U8`, `Sat_Sub_*` …
- fixed-point multiply with saturation: `Mul_Q15_Sat`, `Mul_S16_Q9_Sat`, `Mul_Q8_U8` …
  (the Qn says where the binary point of the second factor is)
- multiply-divide with rounding: `MulDiv_U16`, `MulDiv_U16_Round_Sat`, `Div_U32_U16_Round` …
- clamps and ramps: `Clamp_U16`, `Min_S16`, `Ramp_Toward_U16` (one step towards a target)
- `Interp_U16`/`Interp_S16`: the same rounding interpolation as the maps, for your own pairs

The "8-bit" ones return a word in which only the low byte is defined. Each
function's definition documents its exact rounding and limits. Use those
instead of writing your own, because the difftests compare against them.

## Adding your own map

1. Find free space in the calibration (the erased area at the end: `0x996CE`
   up, which is outside DPP reach, so use `CAL_AT`/`CAL_H*`).
2. Add the axis and the table to `cal/cal.inc` with `;@a2l AXIS …` and `;@a2l MAP …`
   lines (copy an existing pair; mind `x=` as above), and their bytes to
   `cal/opengk01.dat`.
3. Look it up with the split style, Y axis first:
   ```c
   Get_IP_Word_Y_Axis(CAL_AT(ldp_my_rows), row_input);
   Get_IP_Byte_X_Axis(CAL_AT(ldp_my_cols), col_input);
   v = Get_IP_Word_3D_Table(CAL_AT(ip_my_map__rows__cols));
   ```
4. The calibration checksum zones (README, *How the build works*) end at
   `0x996CD`. A table above that isn't covered by the calibration CRC. Either
   extend the zone or accept that.
