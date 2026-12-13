$NOLIST NOSYMLIST	; keep this file out of every module's listing and symbol table
; The OBD-II (SAE J1979) codes by name, the value in the name: the PIDs of modes 01 and 02 and the
; info types of mode 09. tools/gen_c_headers.py makes build/gen/include/obd_ids.h from this
; file: each ";@enum" group is a C enum. The OBD modes themselves are KWP_SID_0x01_.. (kwp_ids.inc).

;@enum obd_pid
; the PIDs this ECU answers in mode 01 (KWP_OBD_Svc01_ReadPID) and mode 02 (KWP_ReadRecord_Fmt2)
OBD_PID_0x00_SUPPORTED_01_20      EQU  000H
OBD_PID_0x01_MONITOR_STATUS       EQU  001H   ; since the DTCs were cleared
OBD_PID_0x02_FREEZE_FRAME_DTC     EQU  002H   ; mode 02 only
OBD_PID_0x03_FUEL_SYSTEM_STATUS   EQU  003H
OBD_PID_0x04_ENGINE_LOAD          EQU  004H   ; calculated
OBD_PID_0x05_COOLANT_TEMP         EQU  005H
OBD_PID_0x06_STFT_B1              EQU  006H   ; short-term fuel trim, bank 1
OBD_PID_0x07_LTFT_B1              EQU  007H   ; long-term fuel trim, bank 1
OBD_PID_0x0B_INTAKE_MAP           EQU  00BH   ; answered as not supported
OBD_PID_0x0C_ENGINE_RPM           EQU  00CH
OBD_PID_0x0D_VEHICLE_SPEED        EQU  00DH
OBD_PID_0x0E_TIMING_ADVANCE       EQU  00EH
OBD_PID_0x0F_INTAKE_AIR_TEMP      EQU  00FH
OBD_PID_0x10_MAF                  EQU  010H
OBD_PID_0x11_THROTTLE_POS         EQU  011H
OBD_PID_0x13_O2_SENSORS_PRESENT   EQU  013H
OBD_PID_0x14_O2_B1S1              EQU  014H   ; the voltage and the short-term trim
OBD_PID_0x15_O2_B1S2              EQU  015H
OBD_PID_0x18_O2_B2S1              EQU  018H   ; answered as not supported
OBD_PID_0x19_O2_B2S2              EQU  019H   ; answered as not supported
OBD_PID_0x1C_OBD_STANDARD         EQU  01CH
OBD_PID_0x1F_RUN_TIME             EQU  01FH   ; since the engine start
OBD_PID_0x20_SUPPORTED_21_40      EQU  020H
OBD_PID_0x21_DIST_MIL_ON          EQU  021H
OBD_PID_0x2E_COMMANDED_PURGE      EQU  02EH
OBD_PID_0x2F_FUEL_LEVEL           EQU  02FH   ; from the purge diagnosis's volume
OBD_PID_0x30_WARMUPS_SINCE_CLEAR  EQU  030H
OBD_PID_0x31_DIST_SINCE_CLEAR     EQU  031H
OBD_PID_0x32_EVAP_PRESSURE        EQU  032H
OBD_PID_0x33_BARO_PRESSURE        EQU  033H
OBD_PID_0x3C_CAT_TEMP_B1S1        EQU  03CH
OBD_PID_0x3E_CAT_TEMP_B1S2        EQU  03EH
OBD_PID_0x40_SUPPORTED_41_60      EQU  040H
OBD_PID_0x41_MONITOR_STATUS_CYCLE EQU  041H   ; this drive cycle
OBD_PID_0x42_MODULE_VOLTAGE       EQU  042H
OBD_PID_0x43_ABSOLUTE_LOAD        EQU  043H
OBD_PID_0x44_COMMANDED_LAMBDA     EQU  044H   ; the commanded equivalence ratio
OBD_PID_0x45_RELATIVE_THROTTLE    EQU  045H
OBD_PID_0x46_AMBIENT_AIR_TEMP     EQU  046H
OBD_PID_0x4D_TIME_MIL_ON          EQU  04DH
OBD_PID_0x4E_TIME_SINCE_CLEAR     EQU  04EH

;@enum obd_infotype
; the info types of mode 09 (KWP_OBD_Svc09_VehicleInfo)
OBD_INFOTYPE_0x00_SUPPORTED       EQU  000H
OBD_INFOTYPE_0x02_VIN             EQU  002H
OBD_INFOTYPE_0x04_CALIBRATION_ID  EQU  004H
OBD_INFOTYPE_0x06_CVN             EQU  006H   ; the calibration verification number
OBD_INFOTYPE_0x08_IUMPR           EQU  008H   ; the in-use performance counters
