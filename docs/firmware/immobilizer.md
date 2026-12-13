# The immobiliser (SMARTRA)

This article describes the immobiliser: the SMARTRA transponder unit, the authentication at ignition on,
the key learning, the limp-home code and the KWP services.

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.

## Overview

The SMARTRA unit reads the transponder in the key. The ECU talks to the SMARTRA on a serial link.

| item | content |
|---|---|
| link | ASC0 (the same UART as the K-Line). P8.6 selects the SMARTRA. `asw/sys/sys_smartra.c` sets the baud rate and the frame for it. |
| keys | up to four learnt keys, a table at `0CA08h` (`imob_key_table`) |
| NVM | the key data in three copies (`102h`, `138h`, `16Eh`); the status word and counters with a checksum |
| warning lamp | software PWM on CC4 (P2.4) |
| effect | without a correct key, the injection stays off (`imob_inj_cut`, `Imob_Ign_Delay`) |

## Configuration and state at start-up (`asw/imob/imob_bw.c`)

`Imob_Init` reads the three NVM copies of the key data. Each byte is taken "two out of three".
A signature byte gives the state of the key data:

| signature | meaning |
|---|---|
| `39h` | keys learnt: the immobiliser is active |
| `ACh` | neutral: no keys learnt |
| other, or all three copies different | not valid |

**The immobiliser is not active** (`lv_conf_imob`, `flags_fd8e` bit 8, and `bl_imob_inactive`, `bl_mode_status_flags` bit 4, are set) in these conditions:

- the calibration has no immobiliser (`c_conf_imob` = 0, `Calc_Conf_Mis` in `asw/sys/sys_er.c`),
- the signature is `ACh` (neutral),
- the key data is not valid.

## Authentication at ignition on (`asw/imob/imob_smartra_5.c`)

`Imob_Ign_On` starts the authentication. `smartra_send_state` gives the step:

| step | action |
|---|---|
| 1 | presence echo |
| 2 | the device signature (`"MIKR"`) |
| 3 | read the key and compare it with the learnt keys |
| 4 | send a challenge |
| 5 | examine the response |

The challenge comes from a 32-bit linear congruential generator (`smartra_lcg_seed`, `smartra_lcg_const`),
mixed with the watchdog counter and the coolant temperature.
The ECU calculates the expected response with the SMARTRA cipher (`asw/imob/imob_cipher.c`):
a 48-bit shift register with an S-box (`0xA08C8`) and a parity table (`0xA08E8`).

`SMARTRA_comms_timeout_monitor` (`asw/sys/sys_smartra.c`) watches the byte timeouts of each phase and retransmits.
A negative response (`15h`) stops the authentication.

## Key learning (`asw/imob/imob_fmy.c`)

The learn protocol, one step for each call (`smartra_proto_step`):

| step | frame | action |
|---|---|---|
| 1 | `06h` | presence query |
| 2 | `57h` | seed |
| 3 | `4Bh` | key request |
| 4 | | compare with the learnt keys |
| 5 | `41h` | challenge |
| 6 | | examine the response |
| 7 | | write the key into the table, clear the DTCs |

After three failed attempts, the ECU sets DTC `0D522h`.
`asw/imob/imob_smartra_4.c` wipes the keys or saves them in the NVM.

## Limp-home code (`asw/imob/imob_fail.c`)

If the immobiliser has a fault, the driver can enter a code with the ignition key:

1. Turn the ignition on and off. `t_on_lih_imob` and `t_off_lih_imob` time the turns.
2. The number of turns gives a digit. A pause ends the digit.
3. The ECU examines the code. If it is correct, the limp-home is active (`lv_fmy_imob` bit 1).

Three incorrect codes lock the entry.

## KWP services

The immobiliser services are routines of `31h` StartRoutineByLocalId (`KWP_SID31_StartRoutineByLocalId`, `asw/comm/comm_function.c`):

| routine | content |
|---|---|
| `12h`–`15h` | status |
| `16h`–`19h` | PIN check and its counters |
| `1Ah` | SMARTRA seed exchange and check |
| `1Bh`–`1Eh` | learn key 1–4 |
| `20h` | reset |
| `21h` | (not examined) |

**These routines operate only if the immobiliser is not active** (`bl_imob_inactive`, see above).
On an ECU with learnt keys, the handler gives the request to the bootloader table, and the result is a negative response.
Thus, keys can be learnt only on a neutral ECU or an ECU without immobiliser.
After incorrect PIN entries, the ECU locks the immobiliser for `c_dly_lock_imob` minutes.

## DTCs

| record | content |
|---|---|
| `0D506h`, `0D4F8h`, `0D514h` | immobiliser faults (`imob_dtc.c`) |
| `0D522h` | key learning failed |
| `0D530h` | communication with the SMARTRA |

## Where to find the code

| subject | file |
|---|---|
| start-up, key data, state | `asw/imob/imob_bw.c` |
| authentication, challenge | `asw/imob/imob_smartra_5.c` |
| cipher | `asw/imob/imob_cipher.c` |
| learning, communication errors | `asw/imob/imob_fmy.c` |
| key storage | `asw/imob/imob_smartra_4.c` |
| limp-home code, command state machine | `asw/imob/imob_fail.c` |
| ignition on/off, warning lamp, communication DTC | `asw/imob/imob_warn.c` |
| serial link | `asw/sys/sys_smartra.c` |
| KWP routines | `asw/comm/comm_function.c` |
