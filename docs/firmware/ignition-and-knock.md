# Ignition and knock control

This article describes how the ECU calculates the ignition angle of each cylinder,
how it drives the coils, and how the knock control retards the angle.

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.

## The angle chain

Angles are bytes (0–FFh). Most maps have an offset of 80h. Sums are made in 16 bits and limited to 0–FFh.

| step | file | content |
|---|---|---|
| reference angle | `asw/iga/iga_ref.c` | the reference angle and its temperature corrections |
| base angle | `asw/iga/iga_ext.c` | the base angle, its correction, the minimum angle limits |
| set point | `asw/iga/iga_mpl.c` | the ignition set point and its efficiency, the ignition inhibit, the knock transition retard (`lv_iga_tra_knk`) |
| valve overlap | `asw/vo.c` | the corrections for the valve overlap (IVVT) and the ambient pressure |
| per cylinder | `asw/iga/iga_av.c` | see below |

`Calc_IGA_Av` (`iga_av.c`) makes the angle of each cylinder:

```
iga_n = iga_bas_cor + c_iga_as_n + c_iga_as     (iga_0 … iga_3, before knock)
iga_av_n = iga_n − knock retard of the cylinder  (iga_av_0 … iga_av_3)
limits: iga_min … iga_sp_max_1
```

The index n is the position in the firing order (1-3-4-2), not the cylinder number:
`iga_av_0` is cylinder 1, `iga_av_1` cylinder 3, `iga_av_2` cylinder 4, `iga_av_3` cylinder 2.
The other per-cylinder arrays (knock, misfire, injection) use the same order.
The GDS tester's `21h` positions show this ([kwp-dispatcher.md](kwp-dispatcher.md#what-the-gds-tester-reads)).


Exceptions:

- **Manual angle:** if `lc_iga_man_act` is set, a calibrated angle replaces the result.
- **Start:** during the start (`lv_ch` bit 15), the start angle and its ramp (`iga_st_ramp`) replace it.

`Calc_EFF_IGA` converts the angle differences to efficiencies (table at `0xA098A`).
The torque structure uses these efficiencies (see `torque-structure.md`).

The segment task batch queues the ignition tasks `1Dh`–`21h` in each segment (see [crank-cam-sync.md](crank-cam-sync.md)).

## The coils

The ECU has two coil outputs, P2.6 and P2.7 (`asw/sys/sys_t4.a66`).
With four cylinders and two coils, each coil fires two cylinders (wasted spark).

| handler | content |
|---|---|
| `CC6INT_handler`, `CC7INT_handler` | each coil: switch on at the dwell start (`igc_on_t_a/_b`), fire at the angle; multiple sparks (`ign_mpl_ctr_a/_b`) |
| `CC9INT_handler` | gives the segment compare to coil A or B |
| `CC27INT_handler` | the dwell slot of each cylinder |
| `T4INT_handler` | fires a coil if its dwell is too long (a protection) |

After each spark, the handler measures the rise time of the coil current with T1 (`dur_igc_raw_*`).
Bit 15 means that the current did not reach its value.

**Coil diagnosis** (`asw/igc.c`): the current duration of each cylinder against a minimum for speed and load.
DTC records `0D3A8h` + `0Eh` × cylinder.
If the misfire detection is not available, the ECU stops the injection of the cylinders with a coil fault
(`msk_cyl_igc_off`). If three or more coils have a fault, it releases all cylinders again.

## Knock control

The knock sensor signal goes to a knock IC. The ECU sends commands to the IC on the SSC (see [architecture.md](architecture.md)):
the window, the integrator, the filter and the gain of each cylinder.

### Window and cylinder

Each crank segment evaluates one cylinder. `Calc_Seg_Timing` sets two values:

- `seg_next`: the next segment. It selects the knock window maps `id_knkwb_z__n__maf` (begin) and `id_knkwe_z__n__maf` (end), over engine speed and air mass.
  The window bases are `14h`, `32h`, `50h`, `6Eh`: 30 tooth positions (one segment) apart.
- `cyl_knk`: the cylinder of the knock and coil checks in this segment.

### Detection and retard (`asw/knk/knk_iga.c`)

| item | content |
|---|---|
| noise level | for each cylinder (`0CBF2h`), with a threshold (`0C310h`) |
| knock event | the integrator value above the threshold |
| retard | for each cylinder (`0CBFAh`, × 256, `8000h` neutral). A knock event adds a step (`0CC02h`), up to a limit (`0CC0Ah`). Without knock, the retard goes back in steps. |
| adaptation | four adaptation maps (60 bytes each, at `0F395h`) and a global retard `iga_ad2_knk` |

`asw/knk/knk_iga_2.c` restores and saves the adaptation maps in the NVM (block `00Eh`–`0FEh`).
`asw/knk/knk_maps.c` moves the maps back towards the base and saves the sensor gains (NVM block `5D2h`).

### When knock control is off

The knock control is off in these conditions:

- cam-only limp-home (`crk_lih_act`) or a cam fault (`cam_err_lih`),
- a coil current fault (`lv_dur_igc_0_err` bit 8),
- a knock control fault (`lv_knk_c2fa`).

### Knock sensor diagnosis (`asw/knks.c`)

The dynamic value of the sensor (its distance from the reference) is integrated over `c_cycnr_knks_diag` cylinders.
There is also a noise level range check. DTC record `0D3E0h`.

## Roughness adaptation

`asw/iga/iga_er.c` calculates the engine roughness (its standard deviation for each segment)
and adapts the ignition from it. The misfire detection uses the roughness too (see `misfire-detection.md`).

## Where to find the code

| subject | file |
|---|---|
| angle chain | `asw/iga/iga_ref.c`, `iga_ext.c`, `iga_mpl.c`, `iga_av.c`, `asw/vo.c` |
| coil outputs | `asw/sys/sys_t4.a66` |
| coil diagnosis | `asw/igc.c` |
| knock control, adaptation | `asw/knk/knk_iga.c`, `knk_iga_2.c`, `knk_maps.c` |
| knock sensor diagnosis | `asw/knks.c` |
| roughness | `asw/iga/iga_er.c` |
