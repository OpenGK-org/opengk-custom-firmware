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
| link | ASC0 (the same UART as the K-Line). P8.6 selects the SMARTRA. `asw/sys/sys_smartra.c` sets 4800 baud, 8 data bits and 2 stop bits. |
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

## The SMARTRA protocol

Bosch's SMARTRA III protocol specification (F005VP0801, 2007) describes the link. The SMARTRA III keeps the SMARTRA 2 protocol, and this firmware uses only that part.
The names are in `firmware/inc/smartra_ids.inc` (C: `smartra_ids.h`).

A frame from the ECU: the address `49h`, the length (the bytes after it), the action, the data, the checksum.
The answer: the address `69h`, the length, the data, the checksum. The checksum is the sum of all bytes except the address.
The frame is in `smartra_frm_len` (the length) and `smartra_frm_d0`…`d15` (the action or the first byte received, then the data).

| action | name | request data | answer | the SMARTRA answers within |
|---|---|---|---|---|
| `06h` | ACK | — | `06h` | 5 ms |
| `52h` | read a transponder page | the page (0–7) | 4 bytes | 100 ms |
| `4Bh` | IDE: the transponder ID | — (SMARTRA III: also a 6-byte random number) | 4 bytes | 110 ms |
| `41h` | authenticate | RN1–4, ELP1–4 (the encrypted lock password) | EKP1–4 (the encrypted key password) | 150 ms |
| `57h` | write transponder pages | up to 3 × (page, 4 bytes) | `57h` | 600 ms |
| `15h` | (answer only) negative response | | the error code | |

The SMARTRA III also has `53h` (software version), `4Eh` (neutralise) and `54h` (teach the 9-byte PIN).
This firmware does not send them. A SMARTRA III in the virgin or neutral state operates as a SMARTRA 2, thus it operates with this firmware.

The negative response codes, and the DTC that each one sets during learning (`Imob_CommErr_DTC`):

| code | meaning | DTC |
|---|---|---|
| `01h` | antenna open or short circuit | P1691 `IMOB_ANTENNA` |
| `02h` | transponder data corrupt, no transponder, or more than one | P1693 `IMOB_TRANSPONDER` |
| `03h` | the request is not valid (format or checksum) | P1694 `IMOB_INVALID_REQUEST` |
| `04h` | page read or write while the transponder is in password mode (a learnt key) | P1693 |
| `1Ph` | the write of page P failed | P1693 |

`SMARTRA_comms_timeout_monitor` (`asw/sys/sys_smartra.c`) watches the times.
If one is too long, it sends the frame again and sets a flag. After the third failure, DTC P1690 `IMOB_NO_RESPONSE` is set:

| phase | time-out | flag |
|---|---|---|
| 4: between the ECU's bytes | 4 ms | `lv_err_com_p4max_imob` |
| 5: until the answer starts | 25Bh = 603 ms (the longest answer is 600 ms) | `lv_err_com_p2max_imob` |
| 6: between the answer's bytes | 4 ms | `lv_err_com_p1max_imob` |

## Authentication at ignition on (`asw/imob/imob_smartra_5.c`)

`Imob_Ign_On` starts the authentication. `smartra_send_state` gives the step:

| step | frame | action |
|---|---|---|
| 1 | `06h` | is the SMARTRA there |
| 2 | `52h`, page 1 | the transponder's password page. `"MIKR"` (the transport password) means a new key. A negative response `04h` (password mode) means a learnt key. |
| 3 | `4Bh` | the key's ID: compare it with the learnt keys |
| 4 | `41h` | send a challenge (a random number and the encrypted lock password) |
| 5 | | examine the encrypted key password in the answer |

The challenge comes from a 32-bit linear congruential generator (`smartra_lcg_seed`, `smartra_lcg_const`),
mixed with the watchdog counter and the coolant temperature.
The ECU calculates the expected response with the transponder cipher (`asw/imob/imob_cipher.c`):
a 48-bit shift register with an S-box (`0xA08C8`) and a parity table (`0xA08E8`).
A negative response (`15h`) stops the authentication.

## Key learning (`asw/imob/imob_fmy.c`)

The learn protocol, one step for each call (`smartra_proto_step`):

| step | frame | action |
|---|---|---|
| 1 | `06h` | is the SMARTRA there |
| 2 | `57h` | write the key into the transponder: page 1 (the password), page 2 (`20h 18h` and two key bytes), page 3 (the configuration byte `0Eh` and the transponder's password) |
| 3 | `4Bh` | the key's ID |
| 4 | | compare it with the learnt keys |
| 5 | `41h` | challenge |
| 6 | | examine the response (it must decrypt to page 3: `0Eh` and the transponder's password) |
| 7 | | write the key into the table, clear the DTCs |
| 8 | | a negative response: its code sets a DTC (see above) |

After three failed attempts, the ECU sets P1690 (`0D522h`).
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
| `0D4F8h` | P1693 `DTC_ID_0x4C_P1693_IMOB_TRANSPONDER`: transponder data, password mode, a page write |
| `0D506h` | P1691 `DTC_ID_0x4D_P1691_IMOB_ANTENNA`: the antenna |
| `0D514h` | P1694 `DTC_ID_0x4E_P1694_IMOB_INVALID_REQUEST`: the SMARTRA refused a request |
| `0D522h` | P1690 `DTC_ID_0x4F_P1690_IMOB_NO_RESPONSE`: no answer, or late, three times |
| `0D530h` | P1696 `DTC_ID_0x50_P1696_IMOB_E`: the ECU's immobiliser state (`imob_warn.c`; not examined) |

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
