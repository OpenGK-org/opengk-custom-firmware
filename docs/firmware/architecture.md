# Architecture: from reset to the running engine

What runs, in which order, and at what rate. This covers the path from reset
through the bootloader into the application, the scheduler that runs the
application's tasks, and the interrupts underneath it. The flash map and the build are
in the top-level [README](../../README.md#flash-map). This article is about
run time.

> Reverse-engineered firmware: names and readings below are checked against the
> code, but some are still inferences. Doubts go to [findings.md](findings.md).

## The pieces

| piece | where | runs when |
|---|---|---|
| vector table, runtime helpers | page 0, `bsw/boot_low.a66` | always: every interrupt enters here |
| bootloader | `0x88000`, `bsw/bootloader.a66` + `bsw/boot_*.c` | at reset; then either hands over or stays as the download loop |
| application | `0xA0000`–`0xFFFFF`, `asw/**`, `custom/**` | after the hand-over, forever |
| calibration | `0x90000`, `cal/opengk01.dat` | data only, read by the application |

Even while the application runs, the bootloader is still around: the
application calls its KWP stack, its CAN transport layer and its security
access through the page-0 entry table at `0x202` (see
[kwp-dispatcher.md](kwp-dispatcher.md)). `bl_mode_status_flags` bit 5 says
which of the two is in charge.

## Reset to application

```
reset vector (page 0, 0x0000)
  └─ JMPS 08:8046  cstart_reset_selftest_ramtest           bsw/bootloader.a66
       ├─ bus/CPU set-up: SYSCON, BUSCON0/ADDRSEL, CP, SP, STKUN/STKOV, DPP0-2 = 24h/28h/25h
       ├─ register self-test (0x5555 pattern)               fail → dead loop
       ├─ shortcut: 0x4FFF0 holds A55Ah C956h?              yes → JMPS 04:8004 (see below)
       ├─ watchdog, stack self-test, application header check
       ├─ RAM march tests per region, results OR'd into R15
       └─ JMPA 0x88000  BL_validate_app_launch_or_download
            ├─ program-zone header 0xA0000 == 4890h 4224h ┐
            ├─ signature 0x9FFF0 == 2442h 9048h           ├ all pass → far call [0xA045A] = App_Main
            ├─ the three triple-redundant blocks agree    ┘
            └─ else: bl_mode_status_flags bit 5 set, K-Line UART up, penalty delay armed,
                     BL_download_service_loop (never returns)
```

The checks live in `bsw/boot_appcheck.c`. The signature at `0x9FFF0` is at the end
of the calibration area, so **a calibration that is erased or flashed without
its signature keeps the ECU in the bootloader**. That is the recovery
path: with the bootloader in charge, KWP still works on both CAN and K-Line.

**The shortcut.** Before the normal checks, `cstart` reads two words with `EXTP
#13h` at offset `3FF0h`, which is linear `0x4FFF0`. With the 512 KB flash mirrored,
that is the same byte as `0xCFFF0`, inside the application's movable code. If they are
`A55Ah C956h`, it jumps to `0x48004` (≡ `0xC8004`) without checking anything.
It looks like a development hook. Today `0xCFFF0` is erased. Nothing in the build
prevents a module from landing there with those bytes, though. See
[findings](findings.md) A3.

### The bootloader's own loop

When no valid application exists, `BL_download_service_loop` runs on timer T1
(24 MHz / 128, `0BBh` ticks a millisecond):

| every | work |
|---|---|
| 1 ms | ADC poll, the KWP P2 timer |
| 5 ms | the CAN transport layer |
| 10 ms | watchdog, KWP request processing, session tick, P3 timeout |
| 2 s | the security-access penalty |

It serves only the bootloader's own KWP tables. That is enough to identify the
ECU, unlock it and reprogram it.

## App_Main

`App_Main` (`asw/sys/sys_main.a66`, entered through `0xA045A`) runs once:

1. **Interrupts off:** the CCP working page and its state, the ports, T1, the ADC,
   the SSC and the devices on it (output stage driver, relay driver, the
   knock IC's frame), the CC26 and CC10 interrupts.
2. **Interrupts on:** debounced port inputs; the NVM is opened and every module's
   saved data is restored (`Calc_TRT_Word`); the outputs; the CCP command entry;
   the event masks; `KWP_Session_Reset`.
3. `Sched_Main_Loop`, which never returns.

## The scheduler

The application has no RTOS. It has one background loop (`Sched_Main_Loop`) that
runs work on a **5 ms tick**, plus three **task rings** that it drains between ticks.

### The tick

`CC26INT_handler` (`asw/sys/sys_call.a66`) fires every millisecond and samples
the MAF. Every fifth time it sets `sched_flags` bit 4, the tick. On each tick the loop:

| level | divider | work done in the loop itself | tasks queued |
|---|---|---|---|
| 5 ms | every tick | the CAN transport (`bl_api_tp_dispatch`), the purge-pressure ring, the 5 ms software timer | mid `11h`, low `23h` |
| 10 ms | `div_sched_fast` = 2 | **the watchdog** (`SRVWDT`), the 10 ms timers | hi `10h` `24h`; mid `30h`, `02h`–`09h`, `1Ah`, `3Eh`; low `28h` `29h` `34h` `35h` `36h` |
| 100 ms | `div_sched_med` = 20 | CPU load (`cpu_load`), `t_ast`, the adaptations `Calc_IGA_ER_Adapt`, `Calc_Lamb_ER_Adapt`, the 100 ms timers | mid `19h` `1Bh`; low `0Fh` `0Bh` `0Ah` `38h` |
| 1 s | `div_sched_slow` = 200 | the 1 s timers | low `40h` `0Ch` `37h` |

With `lv_sched_diag_inh` bit 0 set, the diagnosis tasks aren't queued.

### Running the tasks

Between ticks, each pass of the loop runs **one** item, in this order:

1. **an interrupt-deferred event**, if any is pending (see below);
2. otherwise the oldest task in the **high** ring (`tq_hi_*`, RAM `0F62Eh`);
3. otherwise the **middle** ring (`0F64Eh`);
4. otherwise the **low** ring (`0F66Eh`);
5. otherwise it is idle: it counts `ctr_cpu_idle` (the CPU load measure) and runs
   `Diag_CRC16` (`asw/crc.c`). That runs a step of the bootloader's CRC check
   (`BL_Crc_Verify_Step`, page 0 `27Eh`) over the program and calibration zones
   and reports a checksum DTC from `crc_status`. The flash is checked in
   the background, using idle time.

After each item the loop checks the tick again. A ring holds 32 task codes. A
full ring drops its oldest entry and sets `sched_flags` bit 2 (middle) or 3 (low).
A task is a far `void` function from the **task table** at `0xA2218`, indexed by
its code:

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
| 15 | Task_LSH_Down | | | 43 | Build_DAQ_SignalList |
| 16 | Calc_LSH_Up_Loop | | | | |

Codes that aren't in the tick table above get queued from elsewhere: by
software timers (the `Queue_*` callbacks), by the CCP (`CCP_Dispatch`, the DAQ
tasks), or by other tasks.

### Software timers

There are 45 one-shot down-counters at `tmr_*` (`0F93Ch`–`0F994h`): 1 counted at 5
ms, 11 at 10 ms, 25 at 100 ms and 8 at 1 s. A non-zero timer counts down
on its level's tick, and when it reaches 0 the loop calls its callback from the table at
`0xA2164` (entry *i* for the timer at `0F93Ch + 2i`). The callbacks are short.
Many of them only queue a task (`Queue_DiagCP_Task_Group`,
`Queue_LSH_Down`, ...), and others set an output or a flag after a delay
(`Set_Out_FuelReq`, `Power_Latch_End`, ...). To delay something, a module writes a
count into its timer: `tmr_efp = c_t_efp` (fuel pump prime, 100 ms units) is
the usual pattern.

### Interrupt-deferred events

An interrupt that has more work than belongs in an ISR sets a bit in
`can_sched_flags0` and returns. Despite the name, these flags aren't CAN-specific
(see [findings](findings.md) A2). The loop serves the **highest** pending bit
first, ahead of all three rings, through the table at `0xA2324`:

| bit | set by | runs |
|---|---|---|
| 15 | crank interrupt (`sys_crank.a66`) | `Build_DAQ_SignalList` |
| 14 | crank interrupt | `Task_TI_Reset` |
| 13 | `sched_flags2` events (CCP receive, DAQ sent) | `Task_Queue_Requests` |
| 12 | CAN2 driver | `Can2_Isr_Task` |
| 11 | serial transmit-buffer interrupt | `BL_Kline_OnTxBufIrq` |
| 10 | serial transmit interrupt | `BL_Kline_TxByte_Handler` |
| 9 | serial receive (`custom/kwp_fast_rx.a66`) | `BL_Kline_OnRxIrq` |
| 8 | serial error interrupt | `?BL_Kline_ChannelOp` |

Two companion words go with it. `can_sched_flags2` is the **enable mask**: an ISR copies
its bit from there, so a disabled event never becomes pending. `can_sched_flags1`
records **overruns**: the ISR ORs in its bit when the event was still pending.

## The interrupts

All vectors are in page 0. Each one jumps to a trampoline at `0xA0210 + 4n`
(`asw/misc/misc_spin.a66`), which jumps on to the handler, or to itself for an unused
vector. The time-critical work happens here, synchronised to the crank, not in the scheduler:

| handler | module | does |
|---|---|---|
| CC24 (+ T6, CAPREL/CRINT, T5) | `sys_crank.a66`, `sys_segment.a66` | crank tooth chain, sync, angle clock, engine stop on implausible teeth |
| CC14 | `sys_crank.a66` | cam edge: sync, cam position, limp-home start on the cam alone |
| CC0–CC3 | `sys_ti.a66` | the four injectors' state machines (start angle, open, close) |
| CC25 | `sys_cap.a66` | end-of-injection angle per cylinder, wall-film terms |
| CC6, CC7, CC9, CC27, T4 | `sys_t4.a66` | the two ignition coils: dwell, spark, coil current rise time |
| CC16 | `sys_ivvt.a66` | the IVVT valve's PWM |
| CC26 | `sys_call.a66` | the 1 ms MAF sample and the scheduler tick |
| SSC, XP2 | `sys_call.a66` | exchanges with the knock IC, relay driver and output stage driver |
| CC30, CC13 | `comm_pwm3.a66` | vehicle speed inputs |
| CC11, CC21, CC4, CC19, CC5, CC29 | `comm_pwm3.a66` | software PWM: purge valve, MAF output, immobiliser lamp, O2 heaters; knock IC commands |
| T1, T8, CC28 | `comm_pwm3_rst.c` | timer overflow counts |
| S0 (serial) | `sys_s0_rst.c`, `custom/kwp_fast_rx.a66` | K-Line: acknowledge and defer as events |

Several handlers (injection, crank) run on **their own register banks** (`CP`
switched to a fixed bank), so each keeps state in registers between interrupts.
`sys_cap.a66` keeps the next arm's address in R3 of the injector bank, for example.
Code in those modules can't be read like ordinary functions.

## Where to add things

| you want | do |
|---|---|
| periodic work | queue a task from the right level in `Sched_Main_Loop`, or (simpler) call it from an existing task of that rate |
| a delay | a free `tmr_*` slot and its callback in `0xA2164` |
| work triggered by an interrupt | an event bit with its handler in `0xA2324`. The table only has the 8 entries for bits 15–8, and other data follows it, so bits 7–0 have no slots: adding one means moving the table |
| crank-synchronous work | in the interrupt modules, carefully: they are `.a66` and bank-based |
