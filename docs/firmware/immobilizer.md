# The immobiliser (SMARTRA)

This article describes the immobiliser: the SMARTRA transponder unit, the states and the key data,
the authentication at ignition on, the key learning, the limp-home code, the KWP services and the tester procedures.
To reset the full ECU (the immobiliser, the adaptations, the coding), see [virginization.md](virginization.md).

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.

## Overview

The SMARTRA unit reads the transponder in the key. The ECU talks to the SMARTRA on a serial link.

| item | content |
|---|---|
| link | ASC0 (the same UART as the K-Line). P8.6 selects the SMARTRA. `asw/sys/sys_smartra.c` sets 4800 baud, 8 data bits and 2 stop bits. |
| keys | up to four learnt keys, a table at `0CA0Ch` (`imob_key_table`) in the data block at `0CA08h` |
| NVM | the key data in three copies (`102h`, `138h`, `16Eh`); the status word and counters with a checksum |
| warning lamp | software PWM on CC4 (P2.4) |
| effect | without a correct key, the injection stays off (`imob_inj_cut`, `Imob_Ign_Delay`) |

## Terms

| term | meaning |
|---|---|
| virgin | state 2. The ECU has no key data. It never had a key, or its key data was erased. |
| neutral | state 3. A tester erased the keys, the vehicle secret and the PIN with KWP `31 20`. |
| married | state 1. The ECU has one or more learnt keys and a vehicle secret. |
| vehicle secret | 9 bytes (`q_imob_seed_material` … `imob_mac1`, RAM `0CA1Eh`–`0CA26h`). The ECU writes them into each key that it learns. The KWP routine `1Ah` sends them. |
| PIN | 16 bits (`imob_sdr_b5`). The limp-home code. Four digits, one digit in each nibble. |
| new key | a transponder that has its transport password `"MIKR"` in page 1. |

## The states

`imob_data_ram_state_imob` (RAM `0CA1Ch`, A2L conversion `cv_none_97`) gives the state:

| value | A2L name | the engine | how the ECU gets into this state |
|---|---|---|---|
| 0 | `NOT_YET_CHECKED` | **does not start** | the key data in the NVM is not valid (see [Key data that is not valid](#key-data-that-is-not-valid)) |
| 1 | `LEARNT` | starts with a learnt key | the first key is learnt (`31 1B`) |
| 2 | `VIRGIN` | starts only with a new key and the fast-key sequence, 32 times maximum | no key data in the NVM |
| 3 | `NEUTRAL` | **does not start** | `31 20 01` |
| 4 | `LOCKED BY TIMER` | does not start | three incorrect secrets or PINs; after `c_dly_lock_imob` (60 min), state 1 again |

The injection stays off while `lv_lock_imob` (`imob_bw` bit 8) is set (`Imob_Ign_Delay`, `asw/imob/imob_warn.c`).

`key_state_imob` (RAM `0C282h`, A2L conversion `cv_none_89`) gives the result for the key in the ignition:

| value | A2L name | meaning |
|---|---|---|
| 0 | `NOT YET CHECKED` | no answer from the SMARTRA yet |
| 1 | `LEARNT` | the key ID is in the key table |
| 2 | `VIRGIN` | page 1 is `"MIKR"`: a new key |
| 3 | `INVALID` | page 1 is in password mode (the key has a secret), and its ID is not in the table |

## Is the immobiliser on?

Two flags control all of the immobiliser functions:

| flag | where | effect when set |
|---|---|---|
| `lv_conf_imob` | `flags_fd8e` bit 8 | the ECU talks to the SMARTRA, authenticates the key, controls the warning lamp and saves the key data at power-down |
| `bl_imob_inactive` | `bl_mode_status_flags` bit 4 | the KWP immobiliser routines (`31 12`–`31 21`) operate. **The name is not correct:** the flag is set when the immobiliser is on. |

The ECU sets the two flags together. It sets them at start-up in these conditions:

1. The calibration byte `c_conf_imob` (`0x9014E`) is `00h` (`Calc_Conf_Mis`, `asw/sys/sys_er.c`).
   The A2L conversion is `1 − raw`. Thus, the A2L shows `1` for `00h`.
2. The signature byte of the key data is `ACh` (`Imob_Init`, `asw/imob/imob_bw.c`).
3. The key data is not valid.

If the flags are clear, the immobiliser does nothing. The engine starts with all keys, and the KWP immobiliser routines give a negative response.

**The calibration in this repository has `c_conf_imob` = `01h`.**
Thus, a virgin ECU with this calibration has no immobiliser.
To marry the ECU to keys, set `c_conf_imob` to `00h` first.

## The key data

### In RAM

The immobiliser keeps its data in RAM `0CA08h`–`0CA3Dh` (36h bytes).
The words are little-endian.

| RAM | offset | name | content |
|---|---|---|---|
| `0CA08h` | `00h` | `imob_eeprom_block_sig` | the signature: `39h` virgin, `ACh` the ECU read a key ID at least one time |
| `0CA09h` | `01h` | `imob_data_ram_ctr_lih_imob` | the number of limp-home activations by KWP |
| `0CA0Bh` | `03h` | `imob_auth_state` | the counter of failed SMARTRA exchanges (P1690 at 3) |
| `0CA0Ch` | `04h`–`13h` | `imob_key_table` … | four key IDs, 4 bytes each. `FF FF FF FF` is an empty slot. |
| `0CA1Ch` | `14h` | `imob_data_ram_state_imob` | the state (see above) |
| `0CA1Dh` | `15h` | `key_nr_learn_dflt_imob` | the number of learnt keys (the copy for the NVM) |
| `0CA1Eh` | `16h`–`1Eh` | `q_imob_seed_material` … `imob_mac1` | **the vehicle secret**, 9 bytes |
| `0CA27h` | `1Fh` | `imob_sdr_ctr` | the PIN state: `5` no PIN, `2` first key learnt and no PIN, `1` PIN set, `4` locked |
| `0CA28h` | `20h` | `imob_sdr_b5` | **the PIN**, a word |
| `0CA2Ah` | `22h` | `imob_learn_act` | a key learning is in progress |
| `0CA2Bh` | `23h` | `ctr_dflt_imob_1` | the counter of incorrect secrets (the copy for the NVM) |
| `0CA2Ch` | `24h` | `ctr_dflt_imob_2` | the counter of incorrect PINs (the copy for the NVM) |
| `0CA2Dh` | `25h` | `imob_data_ram_ctr_key_fast_imob` | the number of fast-key starts in the virgin state |
| `0CA2Eh` | `26h`–`2Dh` | `imob_data_ram_ctr_sdr_1_imob` … `_4_` | four event counters (words) |
| `0CA36h` | `2Eh`–`31h` | `smartra_lcg_seed`, `smartra_lcg_const` | the state of the challenge generator |
| `0CA3Ah` | `32h` | `bw_imob_dflt` | `imob_bw` bits 9–11 (the copy for the NVM) |
| `0CA3Ch` | `34h` | `ctr_cmd_tries_imob` | the counter of incorrect responses |

The vehicle secret goes into the key as three transponder pages (`Imob_Write_Key_Pages`, `asw/imob/imob_fmy.c`):

| page | bytes |
|---|---|
| 1 (password) | secret 0–3 |
| 2 (key) | `20h 18h`, secret 4–5 |
| 3 (configuration) | `0Eh`, secret 6–8 |

### In the NVM

The NVM is in the boot flash, `0x4000`–`0x7FFF` (see [nvm-and-adaptations.md](nvm-and-adaptations.md)).
Each NVM block has three copies of the 36h bytes at data offsets `102h`, `138h` and `16Eh`.
The data area starts at block offset `10h`. Thus, in a flash dump the copies are at
block + `112h`, block + `148h` and block + `17Eh`.
The copies have no CRC of their own. The CRC of the block (+`7FEh`) covers them.

`SMARTRA_Save_data_to_EEPROM` (`asw/imob/imob_smartra_4.c`) writes the three copies at each power-down, but only if `lv_conf_imob` is set.

Another 8 bytes (`0E7E2h`–`0E7E9h`: speed, `imob_bw`, the number of learnt keys, the two counters) are in a RAM area that a reset does not clear.
Their checksum is at `0E7EAh`. If the checksum is not correct (for example after the battery was disconnected), the ECU uses the copies in the 36h bytes.

### Start-up

`Imob_Init` (`asw/imob/imob_bw.c`) does these steps:

1. If the first two copies are all `FFh`, or no valid NVM block was found (`lv_ecu_stat` bit 0 clear), it calls `reset()`.
   This makes the ECU **virgin**: state 2, signature `39h`, all keys `FFh`, the secret and the PIN `0`, `imob_sdr_ctr` = 5, all counters `0`.
2. Else it takes each byte "two out of three" from the copies.
3. If the three copies of one byte are all different, or the signature is not `39h` or `ACh`, the data is **not valid**: state 0, the flags on.
4. Else it restores the data. If the signature is `ACh`, it sets the flags.

**A new software version does not change the key data.**
`lv_ecu_stat` bit 2 (another version) has no effect on the immobiliser.
The bootloader erase routines (`31 00`, `31 01`) do not erase the NVM sectors.
Thus, programming a new application or calibration does not erase the key data.

### Key data that is not valid

If the three copies of one byte are all different, or the signature is not `39h` or `ACh`, the ECU goes into state 0:

- The engine does not start.
- DTC P1696 is set.
- No KWP routine operates in state 0: `31 1A`, `31 1B` and `31 20` all give NRC `10h`.
- The ECU saves the state 0 at each power-down.

Thus, a partial edit of the copies can lock the ECU. Only a new flash write repairs it (see [virginization.md](virginization.md)).
Always write all three copies.

## Virgin and neutral

| item | virgin (2) | neutral (3) |
|---|---|---|
| how | no key data in the NVM | `31 20 01`, after the secret was sent |
| signature | `39h` | `ACh` (not changed) |
| immobiliser on | only if `c_conf_imob` = `00h` | always (the signature is `ACh`) |
| keys, secret, PIN | erased | erased |
| fast-key counter | `0` | not changed |
| engine | starts with a new key and the fast-key sequence | does not start |
| `31 1A` | keeps any 9 bytes as the secret | keeps any 9 bytes as the secret |
| `31 1B` (key 1) | permitted | permitted |
| `31 20` | refused | permitted, after `31 1A` |

### The fast-key start in the virgin state

A virgin ECU can start the engine without a learnt key. Possibly this is for the production line.
The conditions (`Imob_Ign_On`, `Imob_Ign_Off` in `asw/imob/imob_warn.c`; `Imob_ValidateKey` in `asw/imob/imob_smartra_5.c`; `Imob_Learn_Result` in `asw/imob/imob_fail.c`):

1. The key is new (page 1 is `"MIKR"`).
2. Turn the ignition on for not more than `c_key_fast_max1_imob` (1.5 s).
3. Turn the ignition off for more than `c_key_fast_min2_imob` (0.2 s) and less than `c_key_fast_max2_imob` (1.5 s).
4. Turn the ignition on again. The ECU sets `lv_key_fast_imob` and releases the injection.

Each fast-key start increases `imob_data_ram_ctr_key_fast_imob`. At 32 (`20h`), the fast-key start stops.
When the ECU erases the key data (`reset()`), the counter goes back to `0`.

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

**These routines operate only if the immobiliser is on** (`bl_imob_inactive`, see above).
If it is off, the handler gives the request to the bootloader table, and the result is a negative response.
The procedures below use these routines.
After incorrect PIN entries, the ECU locks the immobiliser for `c_dly_lock_imob` minutes.

## Procedure: neutralize with KWP

Use this procedure on a married ECU if you know the vehicle secret.

Conditions:

- The immobiliser is on (see above).
- Session `81h` on CAN. On K-Line, session `81h` or `86h`.
  In the other sessions, the request goes to the bootloader and gives a negative response (see [kwp-dispatcher.md](kwp-dispatcher.md)).
- No security level is necessary.
- The engine is stopped (`n_32` = 0). Most routines refuse the request when the engine turns.

**CAUTION:** Three incorrect secrets lock the ECU for 60 minutes (state 4).
The counter stays in the NVM. The lock time counts only while the ECU has power.

1. Turn the ignition on. Do not start the engine.
2. Send `31 12`. The response gives the number of learnt keys, the state and the key state. Make sure that the state is `1`.
3. Send `31 1A` and the 9 bytes of the secret. A positive response is `71 1A 01`.
4. Send `31 20 01`. A positive response is `71 20 01`. The state is now `3`.
5. Turn the ignition off. Wait until the main relay opens (the end of the power latch).
   The ECU writes the NVM during this time. If you disconnect the battery before this, the ECU keeps the old data.

`31 20` gives NRC `10h` in these conditions: the state is `2`, the engine turns, or step 3 was not done (`imob_bw` bit 10 clear).

## Procedure: learn keys

Use this procedure on a virgin or a neutral ECU.
It is also the procedure to marry a replacement ECU to the keys of a vehicle.

**CAUTION:** The ECU writes the secret into each key. After this, the key is in password mode.
The firmware cannot put a key back into the transport state.
Another ECU can learn this key only with the same secret.

1. Make sure that the immobiliser is on. For a virgin ECU, `c_conf_imob` must be `00h`.
2. Turn the ignition on with key 1. Do not start the engine.
3. Send `31 1A` and 9 bytes. In states 2 and 3, the ECU keeps these bytes as the new secret.
   The positive response repeats the 9 bytes.
   - To reuse the keys of the vehicle, send the secret of the old ECU (see [Read the secret](#read-the-secret)).
   - For new keys, use a new random secret. Record it.
4. Send `31 1B 01`. The ECU sends `7F 31 78` (response pending) while it writes the key.
   The final response:

   | response | meaning |
   |---|---|
   | `71 1B` | key 1 is learnt. The state is `1`. |
   | `7F 31 90` | this key is already learnt |
   | `7F 31 91` | the key refused the authentication: it has another secret, or the write failed |
   | `7F 31 10` | another error (no SMARTRA, antenna, no transponder). Read the DTCs (P1690–P1694). |

5. For each other key, put the key into the ignition and send the next routine: `31 1C 01` (key 2), `31 1D 01` (key 3), `31 1E 01` (key 4).
   Learn the keys in this sequence. The ECU refuses a key number that is not the next one.
   After `91h`, send `31 1A` with the same secret again.
6. Set the PIN for the limp-home code:
   1. Send `31 17` and the PIN (2 bytes, high byte first). Each nibble is one digit.
   2. Send `31 19 01`. A positive response is `71 19 01`. `imob_sdr_ctr` is now `1`.
7. Turn the ignition off. Wait until the main relay opens.
8. Turn the ignition on with each key. Start the engine. Make sure that it runs.

**Note:** `31 1B` in state 1 erases all keys first (`SMARTRA_disable`). Then it learns key 1 only.
To add a key to a married ECU, send `31 1A` with the secret, then the routine of the next free key
(for example `31 1D 01` if two keys are learnt).

## Read the secret

To marry a replacement ECU to the old keys, you need the 9 bytes of the old ECU.
The old ECU must start, or you must read its flash.

| source | address | access |
|---|---|---|
| KWP `23h` | RAM `0CA1Eh`–`0CA26h` | the Hyundai level (`27 01` / `27 02`; the seed and key are fixed bytes) |
| KWP `23h` | NVM `0x4000`–`0x7FFF` (the newest block, + `128h`) | the Siemens or the Hyundai level |
| CCP `UPLOAD` | NVM `0x4000`–`0x7FFF` | **no resource** (the range is in no region, see [ccp.md](ccp.md)) |
| CCP `UPLOAD` | RAM `0CA1Eh`–`0CA26h` | a resource (CAL, DAQ or PGM) |
| a flash dump | the newest NVM block, + `128h` | a flash programmer |

The PIN is at RAM `0CA28h` (a little-endian word), or at block + `132h` in the NVM.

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
| the configuration byte | `asw/sys/sys_er.c` (`Calc_Conf_Mis`) |
| serial link | `asw/sys/sys_smartra.c` |
| KWP routines | `asw/comm/comm_function.c` |
