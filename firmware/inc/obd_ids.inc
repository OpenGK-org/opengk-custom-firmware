$NOLIST NOSYMLIST	; keep this file out of every module's listing and symbol table
; The OBD-II (SAE J1979) codes by name, the value in the name: the PIDs of modes 01 and 02 and the
; info types of mode 09. tools/gen_c_headers.py makes build/gen/include/obd_ids.h from this
; file: each ";@enum" group is a C enum. The OBD modes themselves are KWP_SID_0x01_.. (kwp_ids.inc).

;@enum obd_pid
; the PIDs this ECU answers in mode 01 (KWP_OBD_Svc01_ReadPID) and mode 02 (KWP_ReadRecord_Fmt2)
OBD_PID_0x00_SUPPORTED_01_20       EQU  000H
OBD_PID_0x01_MONITOR_STATUS        EQU  001H   ; since the DTCs were cleared
OBD_PID_0x02_FREEZE_FRAME_DTC      EQU  002H   ; mode 02 only
OBD_PID_0x03_FUEL_SYSTEM_STATUS    EQU  003H
OBD_PID_0x04_ENGINE_LOAD           EQU  004H   ; calculated
OBD_PID_0x05_COOLANT_TEMP          EQU  005H
OBD_PID_0x06_STFT_B1               EQU  006H   ; short-term fuel trim, bank 1
OBD_PID_0x07_LTFT_B1               EQU  007H   ; long-term fuel trim, bank 1
OBD_PID_0x0B_INTAKE_MAP            EQU  00BH   ; answered as not supported
OBD_PID_0x0C_ENGINE_RPM            EQU  00CH
OBD_PID_0x0D_VEHICLE_SPEED         EQU  00DH
OBD_PID_0x0E_TIMING_ADVANCE        EQU  00EH
OBD_PID_0x0F_INTAKE_AIR_TEMP       EQU  00FH
OBD_PID_0x10_MAF                   EQU  010H
OBD_PID_0x11_THROTTLE_POS          EQU  011H
OBD_PID_0x13_O2_SENSORS_PRESENT    EQU  013H
OBD_PID_0x14_O2_B1S1               EQU  014H   ; the voltage and the short-term trim
OBD_PID_0x15_O2_B1S2               EQU  015H
OBD_PID_0x18_O2_B2S1               EQU  018H   ; answered as not supported
OBD_PID_0x19_O2_B2S2               EQU  019H   ; answered as not supported
OBD_PID_0x1C_OBD_STANDARD          EQU  01CH
OBD_PID_0x1F_RUN_TIME              EQU  01FH   ; since the engine start
OBD_PID_0x20_SUPPORTED_21_40       EQU  020H
OBD_PID_0x21_DIST_MIL_ON           EQU  021H
OBD_PID_0x2E_COMMANDED_PURGE       EQU  02EH
OBD_PID_0x2F_FUEL_LEVEL            EQU  02FH   ; from the purge diagnosis's volume
OBD_PID_0x30_WARMUPS_SINCE_CLEAR   EQU  030H
OBD_PID_0x31_DIST_SINCE_CLEAR      EQU  031H
OBD_PID_0x32_EVAP_PRESSURE         EQU  032H
OBD_PID_0x33_BARO_PRESSURE         EQU  033H
OBD_PID_0x3C_CAT_TEMP_B1S1         EQU  03CH
OBD_PID_0x3E_CAT_TEMP_B1S2         EQU  03EH
OBD_PID_0x40_SUPPORTED_41_60       EQU  040H
OBD_PID_0x41_MONITOR_STATUS_CYCLE  EQU  041H   ; this drive cycle
OBD_PID_0x42_MODULE_VOLTAGE        EQU  042H
OBD_PID_0x43_ABSOLUTE_LOAD         EQU  043H
OBD_PID_0x44_COMMANDED_LAMBDA      EQU  044H   ; the commanded equivalence ratio
OBD_PID_0x45_RELATIVE_THROTTLE     EQU  045H
OBD_PID_0x46_AMBIENT_AIR_TEMP      EQU  046H
OBD_PID_0x4D_TIME_MIL_ON           EQU  04DH
OBD_PID_0x4E_TIME_SINCE_CLEAR      EQU  04EH

;@enum obd_infotype
; the info types of mode 09 (KWP_OBD_Svc09_VehicleInfo)
OBD_INFOTYPE_0x00_SUPPORTED        EQU  000H
OBD_INFOTYPE_0x02_VIN              EQU  002H
OBD_INFOTYPE_0x04_CALIBRATION_ID   EQU  004H
OBD_INFOTYPE_0x06_CVN              EQU  006H   ; the calibration verification number
OBD_INFOTYPE_0x08_IUMPR            EQU  008H   ; the in-use performance counters

;@enum obd_mid
; the monitor IDs (OBDMIDs) of mode 06 (KWP_OBD_Svc06_ReadMonitor, comm_m01_2.c); 00H, 20H .. A0H
; give the supported MIDs. The misfire MIDs are by cylinder number (the code's indices follow the
; firing order: A3H reads index 3).
OBD_MID_0x00_SUPPORTED_01_20       EQU  000H
OBD_MID_0x01_O2_B1S1               EQU  001H
OBD_MID_0x02_O2_B1S2               EQU  002H   ; with the catalyst monitor: the catalyst and the downstream sensor
OBD_MID_0x20_SUPPORTED_21_40       EQU  020H
OBD_MID_0x21_CATALYST_B1           EQU  021H
OBD_MID_0x39_EVAP_0150             EQU  039H   ; EVAP leak 0.150"
OBD_MID_0x3A_EVAP_0090             EQU  03AH   ; EVAP leak 0.090"
OBD_MID_0x3B_EVAP_0040             EQU  03BH   ; EVAP leak 0.040"
OBD_MID_0x3C_EVAP_0020             EQU  03CH   ; EVAP leak 0.020"
OBD_MID_0x3D_PURGE_FLOW            EQU  03DH
OBD_MID_0x40_SUPPORTED_41_60       EQU  040H
OBD_MID_0x41_O2_HEATER_B1S1        EQU  041H
OBD_MID_0x42_O2_HEATER_B1S2        EQU  042H
OBD_MID_0x60_SUPPORTED_61_80       EQU  060H
OBD_MID_0x80_SUPPORTED_81_A0       EQU  080H
OBD_MID_0x81_FUEL_SYSTEM_B1        EQU  081H
OBD_MID_0xA0_SUPPORTED_A1_C0       EQU  0A0H
OBD_MID_0xA1_MISFIRE_GENERAL       EQU  0A1H
OBD_MID_0xA2_MISFIRE_CYL_1         EQU  0A2H
OBD_MID_0xA3_MISFIRE_CYL_2         EQU  0A3H
OBD_MID_0xA4_MISFIRE_CYL_3         EQU  0A4H
OBD_MID_0xA5_MISFIRE_CYL_4         EQU  0A5H

;@enum obd_tid
; the test IDs in a mode 06 answer: 01H-0CH standard, 80H and up this ECU's (named by the MID that
; uses them)
OBD_TID_0x01_RICH_LEAN_THRESHOLD   EQU  001H   ; the O2 sensor's rich-to-lean threshold voltage
OBD_TID_0x02_LEAN_RICH_THRESHOLD   EQU  002H   ; the O2 sensor's lean-to-rich threshold voltage
OBD_TID_0x0B_MISFIRE_EWMA          EQU  00BH   ; the misfires, averaged over the last 10 cycles
OBD_TID_0x0C_MISFIRE_COUNT         EQU  00CH   ; the misfires of the last or the current cycle
OBD_TID_0x82_O2_CYCLE_DIFF         EQU  082H   ; MID 01
OBD_TID_0x85_CAT_DOWNSTREAM_CYCLES EQU  085H   ; MID 02: the catalyst, by the downstream sensor's cycles
OBD_TID_0x86_O2_DOWNSTREAM_V       EQU  086H   ; MID 02
OBD_TID_0x87_O2_RATIO_AFR          EQU  087H   ; MID 01
OBD_TID_0x88_O2_RATIO_AFL          EQU  088H   ; MID 01
OBD_TID_0xA2_EVAP                  EQU  0A2H   ; MIDs 39H-3CH: the leak pressure or the diaphragm
OBD_TID_0xA8_PURGE_FLOW            EQU  0A8H   ; MID 3DH
OBD_TID_0xB0_O2_HEATER             EQU  0B0H   ; MIDs 41H, 42H
OBD_TID_0xB4_CATALYST              EQU  0B4H   ; MID 21H
OBD_TID_0xF0_FUEL_SUM_MAX          EQU  0F0H   ; MID 81H
OBD_TID_0xF1_FUEL_SUM_MIN          EQU  0F1H   ; MID 81H
