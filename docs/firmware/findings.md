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
| I1 | `bl_imob_inactive` (`zone_syms.inc`, `bl_mode_status_flags` bit 4) | The name and its comment say "not active". The code sets it together with `lv_conf_imob` when the immobiliser is **on** (`Calc_Conf_Mis`, `Imob_Init`), and the KWP immobiliser routines need it. [immobilizer.md](immobilizer.md#is-the-immobiliser-on) describes this. | high | rename it (for example `bl_imob_on`, with `tools/rename_sym.py`), or keep it |
| I2 | the vehicle secret (RAM `0CA1Eh`–`0CA26h`, NVM block + `128h`) | CCP `UPLOAD` reads the NVM sectors `0x4000`–`0x7FFF` with no resource, and KWP `23h` reads them with the fixed seed and key. A virgin or neutral ECU accepts any secret from `31 1A`, and the routines need no security level. Thus, a person with a tester can read the secret of a car or marry an ECU to new keys. | high | keep it (it helps ECU replacement), or add a CCP region for `0x4000`–`0x7FFF` and a level for `31 1A`; a change makes the image different from the stock image |
| I3 | [virginization.md](virginization.md), `Imob_Init` | A new software version (`lv_ecu_stat` bit 2) resets all vehicle data except the immobiliser data. With the signature `ACh`, the immobiliser stays on also when `c_conf_imob` is `01h`. Thus, to switch off the immobiliser of a used ECU, you need a flash programmer (or the vehicle secret, to get the neutral state, which still does not start the engine). | high | keep it, or erase the key data when `c_conf_imob` is `01h` or when bit 2 is set (a change in `imob_bw.c`; it makes the image different from the stock image) |
| B7 | `cstart` internal-RAM test (`bsw/bootloader.a66`, [cstart.md](cstart.md#the-r15-overwrite)) | The test region starts at `0F220h`. The register bank is at `CP = 0F206h`, so the test writes over R13–R15. R15 holds the self-test result. Thus, `bl_selftest` bits 0 (watchdog reset), 1 (internal RAM) and 15 (header or stack) are always `0`, and `ecu_diag_sf_word` never shows a watchdog reset. The stock bootloader does the same. Tested in the simulator (`5wy19`). | high | keep it (the bootloader sector stays stock), or start the test at `0F226h` (or keep R15 in a register that the test does not cover); a correction changes the bootloader sector, which is risky to reflash |

## Set aside by the owner

| ID | where | finding | confidence | options (for later) |
|---|---|---|---|---|
| P7 | `RSW_Write` (`sys_sub32.a66`, [ccp.md](ccp.md)) | It accepts targets `082000h`–`087FFFh`, but maps CS2 with `ADDRSEL2 = 0821h`, an 8 KB window (`082000h`–`083FFFh`). Writes at `084000h` and above go to the flash as plain bus writes, which the flash ignores. Tested in the simulator (`5wy19_dev`). | high | keep it, limit the range to `083FFFh`, or use `0803h` (32 KB at `080000h`, which also covers the boot code at `080000h`–`081FFFh`); a correction changes the image |

## Open questions

The owner does not know these either. We examine them in the code when there is time.

None at the moment (K16, T3, T5, P4 and P6 were answered on 2026-12-21; see the git history).
