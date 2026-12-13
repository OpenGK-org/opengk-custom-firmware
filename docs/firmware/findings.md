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
| B3 | `KWP_BL_SID_37_RequestTransferExit` ([bootloader.md](bootloader.md)) | It examines `SIZE_LO \| SIZE_HI`, but not `SIZE_MID`. Thus, if a multiple of 256 bytes remains (for example `000100h`), the ECU accepts the exit. The assembly does the same. The final `31 02` CRC check still finds an incomplete download. | high | keep it (the CRC check catches it), or examine `SIZE_MID` too (this changes the image) |
| P7 | `RSW_Write` (`sys_sub32.a66`, [ccp.md](ccp.md)) | It accepts targets `082000h`–`087FFFh`, but maps CS2 with `ADDRSEL2 = 0821h`, an 8 KB window (`082000h`–`083FFFh`). Writes at `084000h` and above go to the flash as plain bus writes, which the flash ignores. Tested in the simulator (`5wy19_dev`). | high | keep it, limit the range to `083FFFh`, or use `0803h` (32 KB at `080000h`, which also covers the boot code at `080000h`–`081FFFh`); a correction changes the image |

## Open questions

| ID | where | finding | confidence | next step |
|---|---|---|---|---|
| K3 | `KWP_SID30_IOControlByLocalId` (`comm_function.c`), arms 0/1/4/6/7/8 | We do not know which ISO 14230-3 control parameter each arm uses. Arm 0 (returnControlToECU) calls `Calc_Inh_IV_AS`. Arm 1 (reportCurrentState) calls a function with the name `..._IOControl_By_LocalId`. Arm 4 (resetToDefault) calls `KWP_io_adaptive_values_adjustment`. The names do not agree with the standard meanings. | medium | compare the effect of each arm with the standard |
| K16 | session `90h` (CAN) | It is not a standard session. It is the only CAN session with 30h I/O control and the OBD modes. Its P3 is 5000. We do not know its purpose. | — | open question |
| T3 | `boot_kline_sm.c` state 7, `boot_kwp_tick.c` `fast_baud` | The code sets 300000 baud after **each** request, for the P2min wait. It sets the session rate again before the first response byte. The comments describe this. The purpose of the 300000-baud wait is not known. | high (the behaviour), unknown (the purpose) | open question |
| T5 | transport records, +4 (a word: 6, 6, 1) and +6 | The transport loads +4 into the mailbox timer, which `CommObj_Tp_Dispatch` decreases each 5 ms. Thus, the time-outs are possibly 30 ms (channels 0 and 1) and 5 ms (channel 2). ISO 15765 N_Bs and N_Cr are 1000 ms. We did not examine which time-out these values control. | low | examine `CommObj_Tp_Dispatch` and the timer users; compare with a tester that pauses between frames |
| P4 | `ccp_cebe`, `ccp_cec0` | Only `CCP_Disconnect` touches them (it clears them). Their meaning is not known. | high | open question |
| P6 | `CCP_Seed` | It sets `lv_ch` bit 2 each time that it makes a seed. We do not know what bit 2 of this word controls. | low | examine the readers of `lv_ch` bit 2 |
