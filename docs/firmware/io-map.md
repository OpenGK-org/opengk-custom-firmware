# Inputs and outputs: what is used, what is free

This article lists all the inputs and outputs of the 5WY19 board: the pins of the C167CS,
the output drivers and the connector. It tells you which ones the firmware uses and which
ones are free. Use it when you want to connect your own device to the ECU.

> The pin connections come from the KiCad netlist of the board
> (`ecu-reverse-engineering/5wy19/5wy19_converted.net`). The firmware use comes from the code.
> The register settings come from the C167CS User's Manual (V2.0, 2000-07).
> Do a check on your board with a meter before you solder.

## The best places to connect a device

| you need | use | why |
|---|---|---|
| a message bus | CAN at 500 kbit/s, connector a6/a7 | no change on the board; [can-bus.md](can-bus.md) tells how to add a message |
| an analog input | AN13 (P5.13, net "SPARE PIN 1") | the firmware converts it already: `adc_acp`, the A/C pressure input (it is used when `c_conf_acp` is not 0) |
| an analog input | AN2, AN5 (P5.2, P5.5) or AN9 (P5.9) | no connection; add them to the ADC scan list |
| a digital input, a frequency or a pulse width | P8.2 (CC18) or P8.4 (CC20) | the pin, the CAPCOM channel and its interrupt are all free |
| a PWM or timed output (logic level) | P8.2 (CC18) or P8.4 (CC20) | compare mode 1 or 3 drives the pin from the hardware |
| a load (lamp, relay, solenoid) | the relay driver's spare channel OUT6 (IC4) | a low-side driver output with no load and no connector pin |
| an SPI device | the SPI bus and a spare latch output (IC3 Q2, Q5 or Q7) as its chip select | the latch has three free outputs |
| a general digital pin | P3.1, P4.4 ("SPARE PIN 2"), P6.5 | not connected and not used |

"SPARE PIN 1" and "SPARE PIN 2" are only the names of the nets in the schematic. In the
board file, these nets have the MCU pad only (pin 42 and pin 89): no track, no via and no
connector pin. The same is true for all the other free MCU pins. To use one, solder a wire
directly to the MCU pin (0.65 mm pitch) or to the next part on its path.

Every free MCU pin is a 5 V CMOS pin with no protection. To connect it to the vehicle wiring,
add a filter, a series resistor and a clamp, as the board does for its own inputs
(for example 30 kΩ and 100 nF on the A/C inputs). An MCU pin cannot drive a load: use a
transistor or a spare driver channel.

## The free connector pins

The connector J1 (2 × 41 pins) has 16 pins with no track on the board:
a12, a13, a15, a16, a19, a20, a28, a35, a36, a40, a41, b8, b12, b16, b22, b41.
Use them to bring the signal of your device to the board. Then connect a wire from the pin
to the free MCU pin or driver output.

## Analog inputs

Port 5 has 16 analog inputs (AN0–AN15). They are inputs only. The A/D converter has
10 bits and its reference (Varef) is the 5 V supply through 510 Ω.
`ADCINT_handler` stores each result at `0FA6AH + 2 × channel`. A scan converts the
channels in the list at 64A2H–64ADH (in the image at A24A2H), from the last entry to the
first: 6, 11, 14, 3, 7, 8, 0, 1, 4, 10, 12, 13. `adc_ch_sel` counts the entries down
(`sys_call.a66` starts it with 12, or with 6 for the short scan). The table after it
(64AEH) has the channels of the priority requests (`adc_req_prio`), for example the knock
channel 15 and the angle samples on channel 14.

| channel | pin | net | firmware | status |
|---|---|---|---|---|
| AN0 | P5.0 | MAF IN | `maf_raw` | used |
| AN1 | P5.1 | 12V IGN MON | `adc_igk` | used |
| AN2 | P5.2 | – | not in the scan list | **free** |
| AN3 | P5.3 | O2 S2 | `adc_vls_down` | used |
| AN4 | P5.4 | 12V REL MON | `adc_vb` | used |
| AN5 | P5.5 | – | not in the scan list | **free** |
| AN6 | P5.6 | OIL TEMP | `adc_toil` | used |
| AN7 | P5.7 | O2 S1 | `adc_vls_up` | used |
| AN8 | P5.8 | FTPS | `adc_cp_prs` | used |
| AN9 | P5.9 | 100 nF to ground only | not in the scan list | **free** (the capacitor is a filter already) |
| AN10 | P5.10 | TPS | `adc_tps` | used |
| AN11 | P5.11 | COOLANT TEMP | `adc_tco` | used |
| AN12 | P5.12 | wheel speed (IC9 WHSPO) | `adc_mwss` | used |
| AN13 | P5.13 | SPARE PIN 1 | `adc_acp`, averaged into `v_acp_mes` when `c_conf_acp` ≠ 0 | **free on this board**, converted |
| AN14 | P5.14 | IAT | `adc_tia`, also the angle samples | used |
| AN15 | P5.15 | KNOCK (IC5 output) | `adc_knk` | used |

To use AN2, AN5 or AN9, add the channel to the scan list. The list has no free
space: the priority table follows it. Thus move the list, or replace an entry, or
convert the channel with a priority request of your own (the table at 64AEH and
`adc_req_prio`).
Pins P5.10–P5.15 are also timer inputs (T2EUD–T6IN). The firmware does not use these
functions.

## Digital pins of the MCU

Statuses:

- **free**: no connection on the board, and the firmware does not use the pin. Some of
  these pins are set to outputs at start; the table tells you which.
- **free, used by the firmware**: no connection on the board, but the firmware reads or
  writes the pin. Remove that code before you use the pin.
- **bus**: a pin of the external bus. Do not use it.
- used: connected and used.

### Port 2 (CAPCOM CC0–CC15, fast external interrupts on P2.8–P2.15)

| pin | net | firmware | status |
|---|---|---|---|
| P2.0–P2.3 | DRV3 CH1–CH4 EN | CC0–CC3: injectors 1–4 | used |
| P2.4 | DRV2 CH3 EN | CC4: the IMMO lamp | used |
| P2.5 | KNOCK INTEGRATE | CC5: the knock window | used |
| P2.6, P2.7 | IGN 4/1, IGN 2/3 | CC6, CC7: the coils | used |
| P2.8 | – | CC8's interrupt is a software interrupt for the crank code | **free** as a port pin; not as EX0IN or CC8 |
| P2.9 | – | output: a pulse from `CC17INT_handler` | **free, used by the firmware** |
| P2.10 | – | input: CC10 captures its falling edges (`Reset_P3`) | **free, used by the firmware** |
| P2.11 | DRV1 CH3 EN | CC11: the canister purge valve | used |
| P2.12 | HIP0045 IN0 | CC12: the engine speed output | used |
| P2.13 | IC9 GPIO4 | CC13 | used |
| P2.14 | CAM POS | CC14: the cam | used |
| P2.15 | CRANK POS | CC15: the crank, PEC 7 | used |

P2.9, P2.10 and P3.12 make one function: at a falling edge on P2.10, `CC10INT_handler`
sets P3.12 low. About 22 ms later (101DH counts of T8), `CC17INT_handler` sets P3.12 high
and gives a 32 µs pulse on P2.9. This board does not have these connections.
`Reset_P3` arms the function at start. If you remove the call, you get three free pins
and CC10.

### Port 3

| pin | net | firmware | status |
|---|---|---|---|
| P3.0, P3.2 | CRANK POS | T0IN, CAPIN | used |
| P3.1 | – | T6OUT is off (`T6CON` T6OE = 0) | **free** |
| P3.3 | MEMPWR MON | input | used |
| P3.4 | AC REQUEST | input | used |
| P3.5 | IC9 GPIO6 (the schematic calls the net "P3.4") | T4IN, the gate of T4 | used |
| P3.6 | AC PRESS SW | input | used |
| P3.7 | IC9 GPIO5 | T2IN, the gate of T2 | used |
| P3.8, P3.9, P3.13 | MISO, MOSI, SCLK | the SPI bus | used |
| P3.10, P3.11 | TxD, RxD | ASC0: K-Line and SMARTRA | used |
| P3.12 | – | open-drain output, see P2.10 | **free, used by the firmware** |
| P3.15 | MCU CLK OUT | CLKOUT, the knock IC clock | used |

### Port 4

The board selects 4 segment address lines (SALSEL = 00: pull-down resistors on P0.11 and
P0.12). P4.0–P4.3 are the address lines A16–A19.

| pin | net | firmware | status |
|---|---|---|---|
| P4.0–P4.2 | FLASH A15–A17 | address | bus |
| P4.3 | – | address A19 | bus (it has no connection, but it is an address output) |
| P4.4 | SPARE PIN 2 | – | **free** |
| P4.5 | PSU ENABLE | output | used |
| P4.6, P4.7 | CAN TXD, CAN RXD | CAN1 and CAN2 | used |

### Port 6

The board selects 5 chip selects (CSSEL = 11). P6.0–P6.4 are CS0–CS4.

| pin | net | firmware | status |
|---|---|---|---|
| P6.0 | FLASH OE | CS0 | bus |
| P6.1 | FLASH WE | CS1 | bus |
| P6.2 | – | CS2: the window of the calibration RAM, which this board does not have | **free**, as a chip select only ([ccp.md](ccp.md)) |
| P6.3 | 74HCT574 CLOCK | CS3: the output latch | bus |
| P6.4 | – | CS4: its window is off (BUSCON4 BUSACT = 0) | **free**, as a chip select only |
| P6.5 | – | input | **free** |
| P6.6 | HIP0045 IN1 | output | used |
| P6.7 | KNOCK IC CS | output | used |

CS2 can select a device of your own on the external bus (8 bits, 1 wait state).
The board does not connect the RD and WR pins of the MCU. Thus a bus device needs
wires on the MCU pins 95 and 96.

### Port 7

| pin | net | firmware | status |
|---|---|---|---|
| P7.0, P7.1 | DRV2 CH1, CH2 EN | the idle valve open and close | used |
| P7.2 | TPS PWM DRV | the TPS PWM output | used |
| P7.3 | DRV1 CH4 EN | the CVVT OCV | used |
| P7.4 | a net with no other part | CC28: a timer only, compare mode 2 does not change the pin | **free** as a port pin |
| P7.5 | FUEL OUT DRV | CC29: the fuel consumption output | used |
| P7.6 | V. SPEED (30 kΩ) | CC30: captures the vehicle speed | used |
| P7.7 | AC COMP IN | input | used |

### Port 8 (CAPCOM CC16–CC23)

| pin | net | firmware | status |
|---|---|---|---|
| P8.0, P8.1 | DRV1 CH1, CH2 EN | the oxygen sensor heaters | used |
| P8.2 | – | output, set low at start (`DP8` in `sys_spin_2.c`) | **free**, with CC18 |
| P8.3 | PSU WDOG | the watchdog of the power supply | used |
| P8.4 | – | output, set low at start (`DP8` in `sys_spin_2.c`) | **free**, with CC20 |
| P8.5 | DRV2 CH4 EN | the CCV | used |
| P8.6 | OR TOGGLE | selects the line of ASC0 (K-Line or W-Line) | used |
| P8.7 | RxD Out 1 | CC23: the receive line from IC9 | used |

To use P8.2 or P8.4 as an input, remove its bit from the `DP8` mask in `sys_spin_2.c`
(`_bfld(DP8, 0x57, 0x57)`). Set the channel's mode in CCM4 (CC18: bits 8–11) or in CCM5
(CC20: bits 0–3). Then set CC18IC or CC20IC to a free interrupt priority. The priorities
in use are in [architecture.md](architecture.md); no two sources can have the same priority.

### Ports 0 and 1

These are the external bus (the flash, the output latch). Do not use them.

## Output drivers

| driver | channel | output | connector | status |
|---|---|---|---|---|
| IC10 MC33385 | OUT1–OUT4 | injectors 1, 3, 4, 2 | a24, b20, a23, b21 | used |
| IC6 MC33385 | OUT1, OUT2 | HO2S heaters S1, S2 | a8, a9 | used |
| | OUT3, OUT4 | PCSV PWM, CVVT OCV | a26, a11 | used |
| IC8 MC33385 | OUT1, OUT2 | ISCV open, close | b39, b37 | used |
| | OUT3, OUT4 | IMMO lamp, CCV | b40, b38 | used |
| IC4 HIP0045 | OUT0 | engine speed out | b25 | used |
| | OUT1 | main relay control | b26 | used |
| | OUT2, OUT4 | fan low, fan high | b24, b23 | used |
| | OUT3 | A/C compressor | b27 | used |
| | OUT5 | fuel pump | b28 | used |
| | OUT6 | – | – | **free** |
| | OUT7 | MIL | b29 | used |
| IC7 A2C20219 | Q2, Q3 | the 5 V sensor supplies | b5, a25 | used |

The MC33385 channels have an enable pin each (the `EN` nets above), and the SPI bus
reads their diagnosis. The HIP0045 gets its outputs from the SPI bus (the relay driver
command in `sys_call.a66`) and from its two inputs IN0 and IN1.
OUT6 of the HIP0045 is the only spare driver channel. It is a low-side switch: connect the
load between +12 V and the output. Set its bit in the relay driver's SPI command.

## SPI

The SSC of the C167CS is the SPI master: 500 kHz, 8 bits, MSB first, clock low when idle
(SSCCON PO = 0, PH = 0). The bus has these devices:

| device | chip select |
|---|---|
| 3 × MC33385 (in a daisy chain) | output latch IC3 Q3 |
| HIP0045 | output latch IC3 Q4 |
| TPIC8101 knock IC | P6.7 |

The output latch IC3 (74HCT574, written through CS3 at 0A000H, `out_latch`) has three
free outputs: Q2, Q5 and Q7. They have no connection. Each one can be the chip select of
a new SPI device. Set the latch bit with `out_latch`, as `XP2INT_handler` in `sys_call.a66`
does for bits 3 and 4. A new device must not drive MISO while its chip select is not
active. Add its exchange to the SSC request table in `sys_call.a66`.

## UART

The C167CS has one UART (ASC0, P3.10 and P3.11). The K-Line and the W-Line (SMARTRA)
use it through IC9 (ATM46C3). P8.6 selects the line. There is no free UART.

For a serial device, use the K-Line at its own times (for example a diagnostic tool),
or use a free CAPCOM pin as a software UART (P8.2 or P8.4: capture to receive, compare to
send).

## I²C

The C167CS has no I²C. Use two free port pins (for example P3.1 and P6.5) in software,
with open-drain outputs (the ODPx registers) and pull-up resistors to 5 V.

## CAN

The two CAN controllers share one transceiver (PCA82C250) at 500 kbit/s
(see [can-bus.md](can-bus.md)). This is the easiest way to connect a device: no change to
the board, and the article tells you how to add a message.
