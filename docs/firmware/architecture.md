# Architecture: from reset to the running engine

This article tells you which code runs, in which sequence, and at which rate.
It starts at reset and goes through the bootloader into the application.
It also describes the scheduler of the application and the interrupts below the scheduler.

The flash map and the build are in the top-level [README](../../README.md#flash-map).
This article is about the code at run time.

> This firmware is reverse-engineered. We examined the names and the descriptions
> in this article against the code. Some of them are possible meanings only.
> [findings.md](findings.md) has a list of the open questions.

## The parts

| part | location | runs |
|---|---|---|
| vector table, runtime functions | page 0, `bsw/boot_low.a66` | always: each interrupt starts here |
| bootloader | `0x88000`, `bsw/bootloader.a66` + `bsw/boot_*.c` | at reset. Then it starts the application, or it stays in its download loop. |
| application | `0xA0000`–`0xFFFFF`, `asw/**`, `custom/**` | after the bootloader starts it, until power-off |
| calibration | `0x90000`, `cal/opengk01.dat` | data only. The application reads it. |

The bootloader stays in use while the application runs.
The application calls the KWP stack, the CAN transport layer and the security access of the bootloader.
It calls them through the page-0 entry table at `0x202` (see [kwp-dispatcher.md](kwp-dispatcher.md)).
`bl_mode_status_flags` bit 5 shows which of the two has control.

## From reset to the application

```
reset vector (page 0, 0x0000)
  └─ JMPS 08:8046  cstart_reset_selftest_ramtest           bsw/bootloader.a66
       ├─ bus and CPU set-up: SYSCON, BUSCON0/ADDRSEL, CP, SP, STKUN/STKOV, DPP0-2 = 24h/28h/25h
       ├─ register self-test (0x5555 pattern)               failure → endless loop
       ├─ shortcut: does 0x4FFF0 contain A55Ah C956h?        yes → JMPS 04:8004 (see below)
       ├─ watchdog, stack self-test, check of the application header
       ├─ RAM march tests for each region, results OR'd into R15
       └─ JMPA 0x88000  BL_validate_app_launch_or_download
            ├─ program-zone header 0xA0000 == 4890h 4224h ┐
            ├─ signature 0x9FFF0 == 2442h 9048h           ├ all correct → far call [0xA045A] = App_Main
            ├─ the three triple-redundant blocks agree    ┘
            └─ other result: set bl_mode_status_flags bit 5, start the K-Line UART,
                     start the penalty delay, BL_download_service_loop (it does not return)
```

The checks are in `bsw/boot_appcheck.c`.
The signature at `0x9FFF0` is at the end of the calibration area.
Thus, **the ECU stays in the bootloader if the calibration is erased or has no signature.**
This is the recovery procedure. If the bootloader has control, KWP operates on CAN and on K-Line.

**The shortcut.** Before the usual checks, `cstart` reads two words with `EXTP #13h` at offset `3FF0h`.
The linear address is `0x4FFF0`.
The 512 KB flash is mirrored. Thus, this address is the same byte as `0xCFFF0`.
`0xCFFF0` is in the movable code of the application.
If the two words are `A55Ah C956h`, the code jumps to `0x48004` (≡ `0xC8004`) and does no checks.
This is possibly a development function.
At this time, `0xCFFF0` is erased.
But no part of the build prevents a module with these bytes at that address.
Refer to [findings](findings.md) A3.

### The loop of the bootloader

If there is no valid application, `BL_download_service_loop` runs.
It uses timer T1 (24 MHz / 128, `0BBh` ticks for each millisecond):

| interval | work |
|---|---|
| 1 ms | ADC poll, the KWP P2 timer |
| 5 ms | the CAN transport layer |
| 10 ms | watchdog, KWP request processing, session tick, P3 time-out |
| 2 s | the security-access penalty |

This loop uses only the KWP tables of the bootloader.
These tables are sufficient to identify, unlock and program the ECU.

## App_Main

`App_Main` (`asw/sys/sys_main.a66`, entry through `0xA045A`) runs one time:

1. **With the interrupts off**, it sets up these items:
   - the CCP working page and its state,
   - the ports, T1 and the ADC,
   - the SSC and its devices (output stage driver, relay driver, the frame of the knock IC),
   - the CC26 and CC10 interrupts.
2. **With the interrupts on**, it sets up these items:
   - the debounced port inputs,
   - the NVM: it opens the NVM and restores the saved data of each module (`Calc_TRT_Word`),
   - the outputs, the CCP command entry, the event masks,
   - the KWP session (`KWP_Session_Reset`).
3. It starts `Sched_Main_Loop`. This loop does not return.

## The scheduler

The application has no RTOS.
It has one background loop, `Sched_Main_Loop`.
This loop does work on each **5 ms tick**.
It also has three **task rings**. Between the ticks, the loop runs the tasks in the rings.

### The tick

`CC26INT_handler` (`asw/sys/sys_call.a66`) runs each millisecond. It samples the MAF.
Each fifth time, it sets `sched_flags` bit 4. This bit is the tick.
On each tick, the loop does this work:

| level | divider | work in the loop | tasks it puts in the rings |
|---|---|---|---|
| 5 ms | each tick | the CAN transport (`bl_api_tp_dispatch`), the purge-pressure ring, the 5 ms software timer | middle `11h`, low `23h` |
| 10 ms | `div_sched_fast` = 2 | **the watchdog** (`SRVWDT`), the 10 ms timers | high `10h` `24h`; middle `30h`, `02h`–`09h`, `1Ah`, `3Eh`; low `28h` `29h` `34h` `35h` `36h` |
| 100 ms | `div_sched_med` = 20 | CPU load (`cpu_load`), `t_ast`, the adaptations `Calc_IGA_ER_Adapt` and `Calc_Lamb_ER_Adapt`, the 100 ms timers | middle `19h` `1Bh`; low `0Fh` `0Bh` `0Ah` `38h` |
| 1 s | `div_sched_slow` = 200 | the 1 s timers | low `40h` `0Ch` `37h` |

If `lv_sched_diag_inh` bit 0 is set, the loop does not put the diagnosis tasks in the rings.

### How the loop runs the tasks

Between the ticks, each pass of the loop runs **one** item. It uses this sequence:

1. A pending interrupt-deferred event (see below).
2. If there is no event: the oldest task in the **high** ring (`tq_hi_*`, RAM `0F62Eh`).
3. If the high ring is empty: the oldest task in the **middle** ring (`0F64Eh`).
4. If the middle ring is empty: the oldest task in the **low** ring (`0F66Eh`).
5. If all rings are empty, the loop is idle. It increments `ctr_cpu_idle` (the CPU load measurement).
   It also calls `Diag_CRC16` (`asw/crc.c`).
   This function runs one step of the CRC check of the bootloader (`BL_Crc_Verify_Step`, page 0 `27Eh`).
   The check covers the program zones and the calibration zones.
   If the CRC is not correct, the function sets a checksum DTC from `crc_status`.
   Thus, the loop examines the flash in the idle time.

After each item, the loop examines the tick again.
A ring holds 32 task codes.
If a ring is full, the loop removes the oldest entry.
It then sets `sched_flags` bit 1 (high ring), bit 2 (middle ring) or bit 3 (low ring).

A task is a far `void` function in the **task table** at `0xA2218`. The task code is the index:

| code | task | code | task | code | task |
|---|---|---|---|---|---|
| 00 | Calc_CDN_Diag_MAF_Cond | 17 | Task_LSH_Up_PWM | 2E | Calc_ER_Adapt_Mem |
| 01 | Task_COP_IGA_TI | 18 | LS_Down_ReadyCheck | 2F | Diag_IGC_Duration |
| 02 | Task_Inputs_Act | 19 | CanPurge_Ctl_Entry | 30 | CAN1_Periodic_Task |
| 03 | Task_Idle_Gear | 1A | CanPurge_Calc_PWM_Prs | 31 | Calc_Seg_T_Mes |
| 04 | Task_TQ_Limits | 1B | CanPurgeSol_Adapt | 32 | DiagCP_Task_Group |
| 05 | Task_TQ_Clu | 1C | Calc_Eng_Pwr_State | 33 | DiagCP_Evap_Counters |
| 06 | Task_TQI_Coord | 1D | Calc_IGA_Adj_Knk | 34 | KWP_Process_Req_Task |
| 07 | Task_TQ_Control | 1E | Env_IGA_Adj_Knk | 35 | KWP_Session_Tick_Task |
| 08 | Task_AirPath_ISA | 1F | Calc_IGA_St | 36 | KWP_P3_Timeout_Check |
| 09 | Task_TqConverter | 20 | Calc_IGA_AV_CYL | 37 | KWP_Penalty_Tick_Task |
| 0A | Task_SpeedLimit_Loss | 21 | Calc_IGA_Av_Gen | 38 | Diag_DTC_CPS |
| 0B | Calc_CPU_Load | 22 | Calc_TI_Inj_SOI_EOI | 39 | SMARTRA_comms_timeout_monitor |
| 0C | Sched_Diag_Tasks | 23 | Calc_Fac_MTV | 3A | Imob_CmdFail_WarnLamp |
| 0D | CAN_Init_Task | 24 | Can2_BusOff_Timer_Task | 3B | SMARTRA_Cipher_Step |
| 0E | Set_Out_FuelReq_3 | 25 | CCP_Dispatch | 3C | SMARTRA_auth_protocol_sm |
| 0F | Diag_TPS_Det | 26 | Can2_CCP_Send_CRM_Task | 3D | Imob_WarnLamp_Dly |
| 10 | Task_IV_Combustion | 27–2A | CCP_DAQ_Task_A…D | 3E | Diag_MWSS |
| 11 | Select_Lam_Bank | 2B | Set_lv_crk_tooth_err | 3F | Diag_Thermostat |
| 12 | LS_Diag_Group_1 | 2C | OBD_Set_SysFlags | 40 | TAM_Update_Task |
| 13 | LS_Diag_Group_2 | 2D | Calc_CatHeat_State_2 | 41 | IVVT_Rev_Clc_Tick |
| 14 | Calc_LS_Up_Carrier | | | 42 | IVVT_MesStep_Start |
| 15 | Task_LSH_Down | | | 43 | Queue_Segment_Tasks |
| 16 | Calc_LSH_Up_Loop | | | | |

The tick table above does not show all codes. Other code puts these tasks in the rings:

- the software timers (the `Queue_*` callbacks),
- the CCP (`CCP_Dispatch`, the DAQ tasks),
- other tasks.

### Software timers

There are 45 one-shot down-counters at `tmr_*` (`0F93Ch`–`0F994h`):

| level | number of timers |
|---|---|
| 5 ms | 1 |
| 10 ms | 11 |
| 100 ms | 25 |
| 1 s | 8 |

If a timer is not zero, it decreases by one on each tick of its level.
If it gets to zero, the loop calls its callback.
The callbacks are in the table at `0xA2164`. Entry *i* is for the timer at `0F93Ch + 2i`.

The callbacks are short:

- Many of them only put a task in a ring (`Queue_DiagCP_Task_Group`, `Queue_LSH_Down`, …).
- Others set an output or a flag after a delay (`Set_Out_FuelReq`, `Power_Latch_End`, …).

To make a delay, a module writes a count into its timer.
The usual method is `tmr_efp = c_t_efp` (fuel pump prime, unit 100 ms).

### Interrupt-deferred events

Some interrupts have too much work for an ISR.
Such an interrupt sets a bit in `irq_evt_pending` and returns.
The interrupts of different sources use these bits (the old name `can_sched_flags0` was incorrect, see [findings](findings.md) A2).

The loop first runs the **highest** pending bit, before the three rings.
It uses the table at `0xA2324`:

| bit | source | function |
|---|---|---|
| 15 | crank interrupt (`sys_crank.a66`), once per crank segment | `Queue_Segment_Tasks`: it puts the tasks of the segment in the high and middle rings (ignition `1Dh`–`21h`, injection `22h`, segment DAQ `27h`, knock `2Bh`, …) |
| 14 | crank interrupt | `Task_TI_Reset` |
| 13 | `sched_flags2` events (CCP receive, DAQ sent) | `Task_Queue_Requests` |
| 12 | CAN2 driver | `Can2_Isr_Task` |
| 11 | serial transmit-buffer interrupt | `BL_Kline_OnTxBufIrq` |
| 10 | serial transmit interrupt | `BL_Kline_TxByte_Handler` |
| 9 | serial receive (`custom/kwp_fast_rx.a66`) | `BL_Kline_OnRxIrq` |
| 8 | serial error interrupt | `?BL_Kline_ChannelOp` |

Two more words operate with these flags:

- `irq_evt_enable` is the **enable mask**. An ISR copies its bit from this word.
  Thus, a disabled event does not become pending.
- `irq_evt_overrun` records **overruns**. If the event is still pending, the ISR sets its bit in this word.

## The interrupts

All vectors are in page 0.
Each vector jumps to a trampoline at `0xA0210 + 4n` (`asw/misc/misc_spin.a66`).
The trampoline jumps to the handler.
For an unused vector, the trampoline jumps to itself.

The work that has strict time limits occurs in these handlers.
The handlers are synchronised to the crank. The scheduler does not do this work.

| handler | module | function |
|---|---|---|
| CC24 (+ T6, CAPREL/CRINT, T5) | `sys_crank.a66`, `sys_segment.a66` | crank tooth chain, synchronisation, angle clock, engine stop if a tooth is not plausible |
| CC14 | `sys_crank.a66` | cam edge: synchronisation, cam position, limp-home start on the cam only |
| CC0–CC3 | `sys_ti.a66` | the state machines of the four injectors (start angle, open, close) |
| CC25 | `sys_cap.a66` | end-of-injection angle for each cylinder, wall-film terms |
| CC6, CC7, CC9, CC27, T4 | `sys_t4.a66` | the two ignition coils: dwell, spark, rise time of the coil current |
| CC16 | `sys_ivvt.a66` | the PWM of the IVVT valve |
| CC26 | `sys_call.a66` | the 1 ms MAF sample and the scheduler tick |
| SSC, XP2 | `sys_call.a66` | data transfer with the knock IC, the relay driver and the output stage driver |
| CC30, CC13 | `sys_ccpwm.a66` | vehicle speed inputs |
| CC11, CC21, CC4, CC19, CC5, CC29 | `sys_ccpwm.a66` | software PWM: purge valve, MAF output, immobiliser lamp, O2 heaters; knock IC commands |
| T1, T8, CC28 | `sys_ccpwm_rst.c` | timer overflow counts |
| S0 (serial) | `sys_s0_rst.c`, `custom/kwp_fast_rx.a66` | K-Line: acknowledge and set an event |

Some handlers (injection, crank) use **their own register banks**.
Each handler switches `CP` to a fixed bank.
Thus, each handler keeps data in its registers from one interrupt to the next.
For example, `sys_cap.a66` keeps the address of the next step in R3 of the injector bank.
Thus, you cannot read the code in these modules as usual functions.

## Clocks and on-chip peripherals

The CPU clock (fCPU) is 24 MHz (an 8 MHz crystal, PLL × 3). The settings below are decoded with the C167CS User's Manual:

| peripheral | setting | result |
|---|---|---|
| watchdog | `WDTCON = EA01h` in normal operation | 30 ms; the 10 ms scheduler level services it |
| watchdog | `9201h`, `0101h`, `0001h` in the bootloader; `FF00h` | 150 ms, 348 ms, 350 ms; 21 µs (a forced reset) |
| CAPCOM timers T1, T8 | `T01CON`, `T78CON` high byte `44h` | fCPU / 128 = 187.5 kHz (5.33 µs) |
| CAPCOM timers T0, T7 | counter mode | count the overflows of T6: the angle clock |
| GPT2 timer T6 | `T6CON = 8085h` | down at fCPU / 128, reloaded from `CAPREL` |
| GPT2 timer T5 | `T5CON` low byte `03h` | fCPU / 32 = 750 kHz |
| GPT1 timers T2, T4 | gated (`T2CON` `54h` gate low, `T4CON` `DCh` gate high) | the ignition coil current times, gated by the K-Line/W-Line IC |
| SSC (SPI) | `SSCBR = 17h`, `SSCCON` master, 8 bits, MSB first | 500 kHz, to the output drivers and the knock IC |
| ASC0 | `S0BG = 9Bh`, `S0CON = 8019h` for the SMARTRA | 4808 baud, 8 data bits, 2 stop bits |
| CAN1, CAN2 | `CxBTR = 3601h`, `CxPCIR = 0100h` | 500 kbit/s, both on one transceiver (bus sharing) |
| PEC channel 7 | `PECC7 = 0212h` | 18 word transfers, the destination incremented (the crank captures) |

## Where to add work

| work | procedure |
|---|---|
| periodic work | Put a task in a ring from the correct level in `Sched_Main_Loop`. Or, more easily, call your function from a task that has the correct rate. |
| a delay | Use a free `tmr_*` timer and its callback entry in `0xA2164`. |
| work after an interrupt | Use an event bit and its function entry in `0xA2324`. The table has only 8 entries, for bits 15–8. Other data follows the table. Thus, bits 7–0 have no entries. To use one of them, you must move the table. |
| work synchronised to the crank | Add it to the interrupt modules. Be careful: these modules are `.a66` and use register banks. |
