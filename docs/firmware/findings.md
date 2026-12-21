# Findings

This file lists the **open** findings from the articles in `docs/firmware/`.
When a finding is resolved, we remove it from this file. The git history keeps the resolved findings.

Confidence levels:

- **high**: we read it directly in the code.
- **medium**: we found it from how the code uses the item.
- **low**: a possible problem that we must examine.

## Decisions for the owner

| ID | where | finding | confidence | options |
|---|---|---|---|---|
| K18 | `kwp_m_knk_lvl`, `kwp_m_iga_cyl1`–`4`, `kwp_m_ti_cyl1`–`4` (`zone_syms.inc`, `comm_lid.c`) | The GDS definition names `21 03` position 39 "calculated oil temperature" (0.0234375 °C − 273.15). The value is (`toil_mdl` high byte × 20 + `1237h`) × 32 / 15, the oil temperature model: it is not a knock level. The `_cyl1`–`4` names count the firing-order index + 1: `kwp_m_iga_cyl4` is cylinder 2 ([kwp-dispatcher.md](kwp-dispatcher.md#what-the-gds-tester-reads)). | high | rename (`kwp_m_toil_mdl`; the cylinder names by cylinder) with `tools/rename_sym.py`; the A2L measurement names change |
| B7 | `cstart` internal-RAM test (`bsw/bootloader.a66`, [cstart.md](cstart.md#the-r15-overwrite)) | The test region starts at `0F220h`. The register bank is at `CP = 0F206h`, so the test writes over R13–R15. R15 holds the self-test result. Thus, `bl_selftest` bits 0 (watchdog reset), 1 (internal RAM) and 15 (header or stack) are always `0`, and `ecu_diag_sf_word` never shows a watchdog reset. The stock bootloader does the same. Tested in the simulator (`5wy19`). | high | keep it (the bootloader sector stays stock), or start the test at `0F226h` (or keep R15 in a register that the test does not cover); a correction changes the bootloader sector, which is risky to reflash |

## Set aside by the owner

| ID | where | finding | confidence | options (for later) |
|---|---|---|---|---|
| P7 | `RSW_Write` (`sys_sub32.a66`, [ccp.md](ccp.md)) | It accepts targets `082000h`–`087FFFh`, but maps CS2 with `ADDRSEL2 = 0821h`, an 8 KB window (`082000h`–`083FFFh`). Writes at `084000h` and above go to the flash as plain bus writes, which the flash ignores. Tested in the simulator (`5wy19_dev`). | high | keep it, limit the range to `083FFFh`, or use `0803h` (32 KB at `080000h`, which also covers the boot code at `080000h`–`081FFFh`); a correction changes the image |

## Open questions

The owner does not know these either. We examine them in the code when there is time.

None at the moment (K16, T3, T5, P4 and P6 were answered on 2026-12-21; see the git history).
