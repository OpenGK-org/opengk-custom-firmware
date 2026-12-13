# The DTC manager

This article describes how a monitor sets a DTC: the descriptor table, the DTC record,
the debounce, the fault memory, the freeze frame, the readiness and the MIL.
The services that read and clear the DTCs are in [obd-services.md](obd-services.md).

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.

## The parts

| part | location | content |
|---|---|---|
| descriptor table | `dtc_desc`, `0xA122E` (page 28h), 102 entries of 22 bytes | for each DTC: flags, the three DTC codes, the pointers to the environment data, the reset function |
| DTC record | RAM, 14 bytes for each DTC (for example `0D3E0h`) | the status, the debounce counter, the counters, the environment data |
| fault memory | 10 entries: index pairs at `0CE8Dh`, records at `0CE00h` | the stored DTCs |
| pending bits | `0F854h` | one bit for each descriptor index |
| freeze frame | `0D676h`, 36 bytes | the values at the first emission fault |

## The descriptor (22 bytes)

| offset | content |
|---|---|
| +0 | flags (bit 4 is copied into the record status; bits 5 and 6 select the readiness group) |
| +2, +4, +6 | the DTC codes in BCD (`0123h` is P0123). `dtc_test_result` bits 1 and 2 select one of the three. |
| +8 … +0Eh | pointers to the four environment bytes |
| +14h, +16h | the reset function of the DTC (a far pointer). `DTC_Clear_FaultMemory` calls it. |

## The record (14 bytes)

| offset | content |
|---|---|
| +0 | status: bits 0–3 the fault type, bit 5 debounced, bit 6 active, bit 7 healed |
| +1 | the debounce counter |
| +2 | the occurrence counter |
| +3 | `28h` after a debounced fault |
| +4 … +7 | the environment bytes |
| +8, +9 | the run time (`trt_word`) of the first fault |
| +0Ah | flags: bit 5 tested in this cycle, bit 4 the result of the cycle, bits 0–3 after-start and confirmed states |
| +0Bh | the readiness counter |
| +0Ch | the trip counter (2 bits) |
| +0Dh | the first result |

## How a monitor sets a DTC

A monitor does two steps:

1. It writes the test result to `dtc_test_result`: 0 for "passed", or the fault type (not 0).
2. It calls one of these functions with its record and its descriptor:

| function | file | use |
|---|---|---|
| `DTC_Update_Debounced(rec, desc, inc, max)` | `asw/dtc/dtc_debounced.c` | the counter increases by `inc` for each fault, up to `max` |
| `DTC_Update_Debounced_OBD(…)` | `asw/dtc/dtc_debounced.c` | the same, with the OBD trip logic |
| `DTC_Update_Immediate(rec, desc)` | `asw/dtc/dtc_activation.c` | no debounce |

`DTC_Update_Debounced` does this:

- **Result 0 (passed):** the counter decreases; at 0 the fault heals (status bit 7).
- **A new fault** (counter 0, record empty): the ECU adds the DTC to the pending list (`fmy_s_f_anz`),
  copies the environment bytes and the run time, and captures the freeze frame.
- **The counter gets to `max`:** the fault is debounced (status bit 5).
  The ECU adds it to the fault memory (`fmy_f_anz`, `dtc_act`) and increments the occurrence counter.
  `DTC_Update_Status_MIL` updates the MIL request.
- The function always sets `dtc_test_result` back to 0.

The `inc` and `max` values are calibration bytes (`c_abc_inc_*`, `c_abc_max_*`).

Example (`asw/knks.c`):

```c
dtc_test_result = ...;                        /* 0: passed, else the fault type */
DTC_Update_Debounced(dtc_rec_nl_knk__addr, DTC_DESC(DTC_ID_0x38_P0325_NL_KNK), c_abc_inc_nl_knk, c_abc_max_nl_knk);
```

`dtc_rec_nl_knk` is the record (RAM `0D3E0h`, `zone_syms.inc`).
`DTC_ID_0x38_P0325_NL_KNK` is the index of the descriptor (56), and `DTC_DESC` gives its address in `dtc_desc` (`asw/dtc/dtc.h`).
Each DTC has a name with its index and its codes: `DTC_ID_0x63_P0562_VB_LOW`. The list of all 102 is `firmware/inc/dtc_ids.inc` (C: `dtc_ids.h`); each entry's comment gives its codes and its record.
For DTC index i, the record is at `0D0D0h` + 14 × i, and the descriptor at `dtc_desc` + 22 × i.

## Readiness and drive cycles

`asw/comm/comm_readiness.c` and `asw/comm/comm_obd.c`:

- each DTC with descriptor bit 5 or 6 belongs to a readiness group (table at `0xA1AF2`),
- the groups have lists of 8-byte entries (`0D69Ah`, `0D6BAh`, `0D6DAh`, `0D6FAh`),
- the continuous monitors (misfire, fuel system) set their readiness in `obd_rdy_cont`,
- the time and distance since the clear and with the MIL on are kept in the NVM (block `1C2h`).

## MIL

`DTC_Update_Status_MIL` sets the MIL request of a debounced emission fault.
`asw/osc.c` makes the OBD system flags (`obd_sf`) from the fault memory and drives the MIL output (`state_out_fault`).
The MIL state also goes to CAN frame `545h` (see [can-bus.md](can-bus.md)).

## Clear

`DTC_Clear_FaultMemory` clears the fault memory, calls the reset function of each descriptor,
and clears the freeze frames and the readiness (see [obd-services.md](obd-services.md), mode 04).

## How to add a DTC

This is a large change:

- The descriptor table has 102 fixed entries, and other data follows it. Thus, a new DTC needs a free entry or a larger table.
- The record needs 14 bytes of free RAM.
- OBD readiness and IUMPR need more entries (`comm_readiness.c`, `asw/rbm/`).

The simplest method is to use the descriptor and the record of a DTC that this vehicle does not use,
and to change its codes (+2, +4, +6). Then call `DTC_Update_Debounced` from your monitor.

## Where to find the code

| subject | file |
|---|---|
| debounced update | `asw/dtc/dtc_debounced.c` |
| immediate update, MIL | `asw/dtc/dtc_activation.c` |
| clear, search by code | `asw/dtc/dtc_adaptive.c`, `asw/diag/diag_by.c` |
| setters of the O2, catalyst, purge, thermostat monitors | `asw/dtc/dtc_fsd.c` |
| output stage DTCs | `asw/diag/diag_dur.c`, `asw/diag/diag_output.c` |
| readiness, freeze frame, OBD statistics | `asw/comm/comm_readiness.c`, `asw/comm/comm_obd.c` |
| OBD system flags, MIL | `asw/osc.c` |
| fuel system monitor | `asw/fsd.c` |
