$NOLIST NOSYMLIST	; keep this file out of every module's listing and symbol table
; The KWP2000 (ISO 14230-3) codes by name: the diagnostic sessions, the service identifiers and
; the negative response codes. tools/gen_c_headers.py makes build/gen/include/kwp_ids.h from this
; file: each ";@enum" group is a C enum. Assembly modules $INCLUDE (kwp_ids.inc).

;@enum kwp_session
; the sessions of 10h StartDiagnosticSession (the session lists in the service tables)
KWP_SESSION_0x81_DEFAULT                 EQU  081H   ; standardSession
KWP_SESSION_0x82_PERIODIC_TX             EQU  082H   ; ISO's periodicTransmissions; K-Line only here, its use not known
KWP_SESSION_0x85_FLASH_REPROGRAMMING     EQU  085H   ; ECUProgrammingSession: the bootloader's download services
KWP_SESSION_0x86_DEVELOPMENT             EQU  086H   ; ECUDevelopmentSession; K-Line only here
KWP_SESSION_0x90_MFG                     EQU  090H   ; ISO 14230-3 manufacturer range; the GDS tester's session on CAN (OBD and 30h together)

;@enum kwp_sid
; the service identifiers; a positive response is the SID + KWP_RESPONSE_0x40_POSITIVE (40h)
KWP_SID_0x01_OBD_CURRENT_DATA            EQU  001H   ; OBD mode 01
KWP_SID_0x02_OBD_FREEZE_FRAME            EQU  002H   ; OBD mode 02
KWP_SID_0x03_OBD_READ_DTC                EQU  003H   ; OBD mode 03
KWP_SID_0x04_OBD_CLEAR_DTC               EQU  004H   ; OBD mode 04
KWP_SID_0x05_OBD_O2_TEST                 EQU  005H   ; OBD mode 05
KWP_SID_0x06_OBD_TEST_RESULTS            EQU  006H   ; OBD mode 06
KWP_SID_0x07_OBD_PENDING_DTC             EQU  007H   ; OBD mode 07
KWP_SID_0x08_OBD_CONTROL                 EQU  008H   ; OBD mode 08
KWP_SID_0x09_OBD_VEHICLE_INFO            EQU  009H   ; OBD mode 09
KWP_SID_0x10_START_DIAG_SESSION          EQU  010H
KWP_SID_0x11_ECU_RESET                   EQU  011H
KWP_SID_0x12_READ_FREEZE_FRAME           EQU  012H
KWP_SID_0x13_READ_DTC                    EQU  013H
KWP_SID_0x14_CLEAR_DIAG_INFO             EQU  014H
KWP_SID_0x17_READ_DTC_STATUS             EQU  017H
KWP_SID_0x18_READ_DTC_BY_STATUS          EQU  018H
KWP_SID_0x1A_READ_ECU_ID                 EQU  01AH
KWP_SID_0x20_STOP_DIAG_SESSION           EQU  020H
KWP_SID_0x21_READ_DATA_BY_LOCAL_ID       EQU  021H
KWP_SID_0x22_READ_DATA_BY_COMMON_ID      EQU  022H
KWP_SID_0x23_READ_MEMORY_BY_ADDRESS      EQU  023H
KWP_SID_0x27_SECURITY_ACCESS             EQU  027H
KWP_SID_0x28_DISABLE_NORMAL_MSG_TX       EQU  028H
KWP_SID_0x29_ENABLE_NORMAL_MSG_TX        EQU  029H
KWP_SID_0x2C_DEFINE_LOCAL_ID             EQU  02CH   ; dynamicallyDefineLocalIdentifier
KWP_SID_0x30_IO_CONTROL_BY_LOCAL_ID      EQU  030H
KWP_SID_0x31_START_ROUTINE               EQU  031H   ; startRoutineByLocalIdentifier
KWP_SID_0x34_REQUEST_DOWNLOAD            EQU  034H
KWP_SID_0x35_REQUEST_UPLOAD              EQU  035H
KWP_SID_0x36_TRANSFER_DATA               EQU  036H
KWP_SID_0x37_REQUEST_TRANSFER_EXIT       EQU  037H
KWP_SID_0x3B_WRITE_DATA_BY_LOCAL_ID      EQU  03BH
KWP_SID_0x3D_WRITE_MEMORY_BY_ADDRESS     EQU  03DH
KWP_SID_0x3E_TESTER_PRESENT              EQU  03EH
KWP_SID_0x7F_NEGATIVE_RESPONSE           EQU  07FH
KWP_SID_0x81_START_COMMUNICATION         EQU  081H
KWP_SID_0x82_STOP_COMMUNICATION          EQU  082H
KWP_SID_0x83_ACCESS_TIMING_PARAMS        EQU  083H
KWP_SID_0xBA_MFG_READ_DTC                EQU  0BAH   ; manufacturer: the DTCs with 3 bytes each

;@enum kwp_response
KWP_RESPONSE_0x40_POSITIVE               EQU  040H   ; added to the SID in a positive response

;@enum kwp_nrc
; the negative response codes (7F <SID> <NRC>)
KWP_NRC_0x10_GENERAL_REJECT              EQU  010H
KWP_NRC_0x11_SERVICE_NOT_SUPPORTED       EQU  011H
KWP_NRC_0x12_SUBFUNCTION_NOT_SUPPORTED   EQU  012H   ; also an invalid format
KWP_NRC_0x21_BUSY_REPEAT_REQUEST         EQU  021H
KWP_NRC_0x22_CONDITIONS_NOT_CORRECT      EQU  022H
KWP_NRC_0x23_ROUTINE_NOT_COMPLETE        EQU  023H
KWP_NRC_0x31_REQUEST_OUT_OF_RANGE        EQU  031H
KWP_NRC_0x33_SECURITY_ACCESS_DENIED      EQU  033H
KWP_NRC_0x35_INVALID_KEY                 EQU  035H
KWP_NRC_0x36_EXCEEDED_ATTEMPTS           EQU  036H
KWP_NRC_0x37_TIME_DELAY_NOT_EXPIRED      EQU  037H
KWP_NRC_0x40_DOWNLOAD_NOT_ACCEPTED       EQU  040H
KWP_NRC_0x41_IMPROPER_DOWNLOAD_TYPE      EQU  041H
KWP_NRC_0x42_CANT_DOWNLOAD_TO_ADDRESS    EQU  042H
KWP_NRC_0x43_CANT_DOWNLOAD_BYTE_COUNT    EQU  043H
KWP_NRC_0x50_UPLOAD_NOT_ACCEPTED         EQU  050H
KWP_NRC_0x71_TRANSFER_SUSPENDED          EQU  071H
KWP_NRC_0x72_TRANSFER_ABORTED            EQU  072H
KWP_NRC_0x74_ILLEGAL_ADDRESS_IN_BLOCK    EQU  074H
KWP_NRC_0x75_ILLEGAL_BYTE_COUNT_IN_BLOCK EQU  075H
KWP_NRC_0x76_ILLEGAL_BLOCK_TYPE          EQU  076H
KWP_NRC_0x77_BLOCK_CHECKSUM_ERROR        EQU  077H
KWP_NRC_0x78_RESPONSE_PENDING            EQU  078H
KWP_NRC_0x79_WRONG_LENGTH                EQU  079H   ; ISO's incorrectByteCountDuringBlockTransfer; this firmware's "wrong length"
KWP_NRC_0x80_NOT_IN_ACTIVE_SESSION       EQU  080H   ; serviceNotSupportedInActiveDiagnosticSession

;@enum kwp_ioclid
; the local IDs of 30h InputOutputControlByLocalId (kwp-dispatcher.md); the output tests need the
; ignition on and the engine stopped
KWP_IOCLID_0x10_MIL                      EQU  010H   ; check engine light (with a MIL configured)
KWP_IOCLID_0x11_CANISTER_CLOSE_VALVE     EQU  011H
KWP_IOCLID_0x12_FUEL_PUMP_RELAY          EQU  012H
KWP_IOCLID_0x13_AC_COMPRESSOR_RELAY      EQU  013H   ; with an A/C configured
KWP_IOCLID_0x14_FUEL_PUMP_CONTROL        EQU  014H
KWP_IOCLID_0x15_IMMOBILISER_LAMP         EQU  015H   ; with an immobiliser configured
KWP_IOCLID_0x16_CANISTER_CLOSE_LOCK      EQU  016H
KWP_IOCLID_0x1A_FAN_RELAY_HIGH           EQU  01AH
KWP_IOCLID_0x1B_FAN_RELAY_LOW            EQU  01BH
KWP_IOCLID_0x1C_MAIN_RELAY               EQU  01CH
KWP_IOCLID_0x20_PURGE_VALVE              EQU  020H   ; with a purge valve configured
KWP_IOCLID_0x23_IDLE_ACTUATOR            EQU  023H
KWP_IOCLID_0x24_CVVT_VALVE               EQU  024H
KWP_IOCLID_0x31_COIL_1_4                 EQU  031H
KWP_IOCLID_0x32_COIL_2_3                 EQU  032H
KWP_IOCLID_0x39_INJECTOR_1               EQU  039H
KWP_IOCLID_0x3A_INJECTOR_2               EQU  03AH
KWP_IOCLID_0x3B_INJECTOR_3               EQU  03BH
KWP_IOCLID_0x3C_INJECTOR_4               EQU  03CH
KWP_IOCLID_0x3F_ALL_OUTPUT_TESTS         EQU  03FH   ; returnControlToECU: every output test off
KWP_IOCLID_0x40_TCU_CODING               EQU  040H   ; longTermAdjustment: forget MT/AT, learn it again from CAN
KWP_IOCLID_0x41_TCS_CODING               EQU  041H   ; longTermAdjustment: forget TCS, learn it again from CAN
KWP_IOCLID_0x42_VS_SOURCE                EQU  042H   ; the vehicle speed's source (conf_vs)
KWP_IOCLID_0x50_ADAPT_ALL                EQU  050H   ; resetToDefault: every adaptation below
KWP_IOCLID_0x51_ADAPT_ALTITUDE           EQU  051H   ; the ambient pressure / altitude factor
KWP_IOCLID_0x52_ADAPT_KNOCK              EQU  052H   ; the knock adaptation and the torque ratio
KWP_IOCLID_0x53_ADAPT_TPS_IDLE           EQU  053H   ; the throttle's idle position
KWP_IOCLID_0x54_ADAPT_LAMBDA_COLD        EQU  054H   ; the lambda's cold-start counter (with a probe)
KWP_IOCLID_0x55_ADAPT_IDLE_TORQUE        EQU  055H   ; the idle torque adaptation
KWP_IOCLID_0x59_ADAPT_IGN_ROUGHNESS      EQU  059H   ; the ignition's roughness adaptation
KWP_IOCLID_0x5A_ADAPT_PURGE              EQU  05AH   ; the purge valve's duty adaptation
KWP_IOCLID_0x5B_ADAPT_MISFIRE            EQU  05BH   ; the misfire thresholds (with misfire detection)
KWP_IOCLID_0x5C_ADAPT_CAM_EDGES          EQU  05CH   ; the cam reference edges
KWP_IOCLID_0x70_INJ_TIME_ALL             EQU  070H   ; the injection time, all cylinders
KWP_IOCLID_0x71_INJ_TIME_SLOT_0          EQU  071H   ; one cylinder's, by slot (ti_as_0_ .. 3_)
KWP_IOCLID_0x72_INJ_TIME_SLOT_1          EQU  072H
KWP_IOCLID_0x73_INJ_TIME_SLOT_2          EQU  073H
KWP_IOCLID_0x74_INJ_TIME_SLOT_3          EQU  074H
KWP_IOCLID_0x79_INJ_START                EQU  079H   ; the start of injection
KWP_IOCLID_0x7A_INJ_INHIBIT_MASK         EQU  07AH   ; the cylinders' injection inhibit mask
KWP_IOCLID_0x8E_PURGE_DUTY               EQU  08EH   ; returnControlToECU only
KWP_IOCLID_0x8F_IDLE_ACTUATOR_POS        EQU  08FH   ; the idle actuator's set point
KWP_IOCLID_0x90_IDLE_CO_ADJUST           EQU  090H   ; the idle CO trim (no lambda probe)
KWP_IOCLID_0x91_IDLE_SPEED_ADJUST        EQU  091H
KWP_IOCLID_0x95_PURGE_EOL_TEST           EQU  095H   ; executeControlOption: the purge diagnosis's end-of-line test
KWP_IOCLID_0x96_CVVT_DIAG                EQU  096H   ; executeControlOption: the CVVT diagnosis
KWP_IOCLID_0xA0_DTC_MEMORY_SELECT        EQU  0A0H

;@enum kwp_rlid
; the local IDs of 21h ReadDataByLocalId (KWP_SID21_ResolveLID_Descriptor, comm_lid.c)
KWP_RLID_0x01_STATUS                     EQU  001H   ; the switches and states, bit by bit
KWP_RLID_0x02_AIR_FUEL                   EQU  002H   ; air mass, MAP, load, TPS, speed, altitude, battery, purge, injection times
KWP_RLID_0x03_IGNITION_IDLE              EQU  003H   ; heater duties, lambda delay, idle set point, oil, knock, ignition per cylinder, speed
KWP_RLID_0x04_LAMBDA_CATALYST            EQU  004H   ; the lambda adaptation, exhaust temperature, catalyst diagnosis
KWP_RLID_0x05_LAMBDA_FREQ_DIAG           EQU  005H
KWP_RLID_0x08_CVVT                       EQU  008H   ; the cam position and its set point
KWP_RLID_0x80_CVVT_ADAPT                 EQU  080H   ; O2 voltages, lambda trims, knock retard/adaptation per cylinder, cam reference difference and adaptation
KWP_RLID_0x90_VIN                        EQU  090H   ; the VIN (page 0 at 3E1DH), while kwp_lid90_idx (its write count) is 3 or less
KWP_RLID_0x91_CONDITIONS                 EQU  091H   ; the voltage, A/C and engine-state flags
KWP_RLID_0x92_MONITOR_STATES             EQU  092H   ; the segment adaptation, O2 sensor and CVVT trip states
KWP_RLID_0xF0_DYNAMIC                    EQU  0F0H   ; the one 2Ch defined
KWP_RLID_0xF1_SUMMARY                    EQU  0F1H   ; a compact set of the live values

;@enum kwp_wlid
; the local IDs of 3Bh WriteDataByLocalId: the application's (90h) and the bootloader's (all, in
; KWP_BL_SID_3B_WriteDataByLocalId: each written to a fixed place in flash; most are also 1Ah options)
KWP_WLID_0x90_VIN                        EQU  090H   ; the VIN: the application's (KWP_SID3B_WriteBlock90, at most 3 writes) or the bootloader's (17 bytes at 0A008CH)
KWP_WLID_0x8A_CAL_TESTER_CODE            EQU  08AH   ; 10 bytes at 097FE2H, with the calibration
KWP_WLID_0x8B_CAL_PROG_DATE              EQU  08BH   ; 4 bytes at 097FECH
KWP_WLID_0x98_TESTER_CODE                EQU  098H   ; ISO's repairShopCodeOrTesterSerialNumber: 10 bytes at 0A00A9H
KWP_WLID_0x99_PROG_DATE                  EQU  099H   ; ISO's programmingDate: 4 bytes at 0A00B3H
KWP_WLID_0xFA_SECURITY_KEY               EQU  0FAH   ; 4 bytes at 3E01H in page 0 (permanent)

;@enum kwp_routine
; the routines of 31h StartRoutineByLocalId: the bootloader's (00h-05h, FAh) and the
; application's immobiliser routines (12h-21h, immobilizer.md)
KWP_ROUTINE_0x00_ERASE_PROGRAM           EQU  000H   ; erase the application (0A0000H-0FFFFFH)
KWP_ROUTINE_0x01_ERASE_CALIBRATION       EQU  001H
KWP_ROUTINE_0x02_CHECKSUM                EQU  002H   ; verify, and write the validity marks
KWP_ROUTINE_0x03_CHECKSUM_STATUS         EQU  003H
KWP_ROUTINE_0x04_CLEAR_FUSE              EQU  004H   ; the level flag at 3E00H to 00h (permanent)
KWP_ROUTINE_0x05_CLEAR_FUSE_2            EQU  005H   ; the level flag at 3FBEH to 00h (permanent)
KWP_ROUTINE_0x12_IMMO_STATUS_1           EQU  012H
KWP_ROUTINE_0x13_IMMO_STATUS_2           EQU  013H
KWP_ROUTINE_0x14_IMMO_STATUS_3           EQU  014H
KWP_ROUTINE_0x15_IMMO_STATUS_4           EQU  015H
KWP_ROUTINE_0x16_IMMO_PIN_1              EQU  016H   ; the PIN check and its counters
KWP_ROUTINE_0x17_IMMO_PIN_2              EQU  017H
KWP_ROUTINE_0x18_IMMO_PIN_3              EQU  018H
KWP_ROUTINE_0x19_IMMO_PIN_4              EQU  019H
KWP_ROUTINE_0x1A_IMMO_SEED               EQU  01AH   ; the SMARTRA seed exchange and its check
KWP_ROUTINE_0x1B_IMMO_LEARN_KEY_1        EQU  01BH
KWP_ROUTINE_0x1C_IMMO_LEARN_KEY_2        EQU  01CH
KWP_ROUTINE_0x1D_IMMO_LEARN_KEY_3        EQU  01DH
KWP_ROUTINE_0x1E_IMMO_LEARN_KEY_4        EQU  01EH
KWP_ROUTINE_0x20_IMMO_RESET              EQU  020H
KWP_ROUTINE_0x21_IMMO_UNKNOWN            EQU  021H   ; not examined
KWP_ROUTINE_0xFA_MTOS_LOADER             EQU  0FAH

;@enum kwp_ecuid
; the options of 1Ah ReadEcuIdentification (the records in page 0's tables; ids.txt sets the strings)
KWP_ECUID_0x80_ALL                       EQU  080H   ; every record
KWP_ECUID_0x81_RAW_TABLE                 EQU  081H   ; the record table itself
KWP_ECUID_0x8A_CAL_TESTER_CODE           EQU  08AH   ; 3Bh 8Ah writes it
KWP_ECUID_0x8B_CAL_PROG_DATE             EQU  08BH
KWP_ECUID_0x8C_BOOT_VERSION              EQU  08CH
KWP_ECUID_0x8D_PROGRAM_VERSION           EQU  08DH
KWP_ECUID_0x8E_CALIBRATION_VERSION       EQU  08EH
KWP_ECUID_0x8F_CALIBRATION_LAYOUT        EQU  08FH
KWP_ECUID_0x90_VIN                       EQU  090H
KWP_ECUID_0x91_VM_HW_NUMBER              EQU  091H   ; ISO's vehicleManufacturerECUHardwareNumber (12 bytes, erased here)
KWP_ECUID_0x92_SUPPLIER_HW_NUMBER        EQU  092H   ; ISO's systemSupplierECUHardwareNumber (12 bytes, erased here)
KWP_ECUID_0x98_TESTER_CODE               EQU  098H
KWP_ECUID_0x99_PROG_DATE                 EQU  099H

;@enum kwp_tpi
; the timing parameter identifiers of 83h AccessTimingParameters
KWP_TPI_0x00_READ_LIMITS                 EQU  000H
KWP_TPI_0x01_SET_DEFAULT                 EQU  001H
KWP_TPI_0x02_READ_ACTIVE                 EQU  002H
KWP_TPI_0x03_SET_GIVEN                   EQU  003H

;@enum kwp_tester_present
; the option of 3Eh TesterPresent (none: answered)
KWP_TP_0x00_ANSWER                       EQU  000H   ; answered, with the 00
KWP_TP_0x80_NO_ANSWER                    EQU  080H

;@enum kwp_response_required
; the option of 28h/29h (Disable/EnableNormalMessageTransmission)
KWP_RESP_REQ_0x01_YES                    EQU  001H
KWP_RESP_REQ_0x02_NO                     EQU  002H

;@enum kwp_dtc_status
; the status filter of 18h ReadDTCByStatus (comm_sid18.c)
KWP_DTC_STATUS_0x00_STORED               EQU  000H
KWP_DTC_STATUS_0x01_UNSERVED             EQU  001H   ; accepted, answers no DTC
KWP_DTC_STATUS_0x02_PENDING              EQU  002H
KWP_DTC_STATUS_0x03_UNSERVED             EQU  003H   ; accepted, answers no DTC
KWP_DTC_STATUS_0xFA_SECOND_MEMORY        EQU  0FAH   ; the second fault memory's
KWP_DTC_STATUS_0xFB_UNSERVED             EQU  0FBH   ; accepted, answers no DTC

;@enum kwp_dtc_group
; the group of DTCs (2 bytes) of 14h, 18h and BAh
KWP_DTC_GROUP_0x0000_POWERTRAIN          EQU  00000H
KWP_DTC_GROUP_0xFF00_ALL                 EQU  0FF00H

;@enum kwp_secacc
; the sub-functions of 27h SecurityAccess (page 0's level table at 4D0H): request the seed, and
; the seed + 1, send the key
KWP_SECACC_0x01_HYUNDAI_SEED             EQU  001H   ; erase and program (31 00/01)
KWP_SECACC_0x02_HYUNDAI_KEY              EQU  002H
KWP_SECACC_0xFD_SIEMENS_SEED             EQU  0FDH   ; MTOS execution (31 FA), memory reads
KWP_SECACC_0xFE_SIEMENS_KEY              EQU  0FEH

;@enum kwp_define_mode
; the definition modes of 2Ch DynamicallyDefineLocalId (local ID F0h, comm_local.c)
KWP_DEFINE_0x01_BY_LOCAL_ID              EQU  001H
KWP_DEFINE_0x03_BY_MEMORY                EQU  003H
KWP_DEFINE_0x04_CLEAR                    EQU  004H

;@enum kwp_baud
; the baud rate option of 10h StartDiagnosticSession on K-Line (boot_kwp_progb.c)
KWP_BAUD_0x01_TABLE_1                    EQU  001H   ; 01h-05h: an index into page 0's rate table at 408H
KWP_BAUD_0x05_TABLE_5                    EQU  005H
KWP_BAUD_0x06_GIVEN                      EQU  006H   ; then the rate in 3 bytes (at most 1 030 000)

