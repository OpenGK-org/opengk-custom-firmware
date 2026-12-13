$NOLIST NOSYMLIST	; keep this file out of every module's listing and symbol table
; The KWP2000 (ISO 14230-3) codes by name: the diagnostic sessions, the service identifiers and
; the negative response codes. tools/gen_c_headers.py makes build/gen/include/kwp_ids.h from this
; file: each ";@enum" group is a C enum. Assembly modules $INCLUDE (kwp_ids.inc).

;@enum kwp_session
; the sessions of 10h StartDiagnosticSession (the session lists in the service tables)
KWP_SESSION_DEFAULT              EQU  081H   ; standardSession
KWP_SESSION_PERIODIC_TX          EQU  082H   ; ISO's periodicTransmissions; K-Line only here, its use not known
KWP_SESSION_FLASH_REPROGRAMMING  EQU  085H   ; ECUProgrammingSession: the bootloader's download services
KWP_SESSION_DEVELOPMENT          EQU  086H   ; ECUDevelopmentSession; K-Line only here
KWP_SESSION_MFG_90               EQU  090H   ; not a standard session; CAN only: OBD and 30h together (finding K16)

;@enum kwp_sid
; the service identifiers; a positive response is the SID + KWP_POSITIVE (40h)
KWP_SID_OBD_CURRENT_DATA         EQU  001H   ; OBD mode 01
KWP_SID_OBD_FREEZE_FRAME         EQU  002H   ; OBD mode 02
KWP_SID_OBD_READ_DTC             EQU  003H   ; OBD mode 03
KWP_SID_OBD_CLEAR_DTC            EQU  004H   ; OBD mode 04
KWP_SID_OBD_O2_TEST              EQU  005H   ; OBD mode 05
KWP_SID_OBD_TEST_RESULTS         EQU  006H   ; OBD mode 06
KWP_SID_OBD_PENDING_DTC          EQU  007H   ; OBD mode 07
KWP_SID_OBD_CONTROL              EQU  008H   ; OBD mode 08
KWP_SID_OBD_VEHICLE_INFO         EQU  009H   ; OBD mode 09
KWP_SID_START_DIAG_SESSION       EQU  010H
KWP_SID_ECU_RESET                EQU  011H
KWP_SID_READ_FREEZE_FRAME        EQU  012H
KWP_SID_READ_DTC                 EQU  013H
KWP_SID_CLEAR_DIAG_INFO          EQU  014H
KWP_SID_READ_DTC_STATUS          EQU  017H
KWP_SID_READ_DTC_BY_STATUS       EQU  018H
KWP_SID_READ_ECU_ID              EQU  01AH
KWP_SID_STOP_DIAG_SESSION        EQU  020H
KWP_SID_READ_DATA_BY_LOCAL_ID    EQU  021H
KWP_SID_READ_DATA_BY_COMMON_ID   EQU  022H
KWP_SID_READ_MEMORY_BY_ADDRESS   EQU  023H
KWP_SID_SECURITY_ACCESS          EQU  027H
KWP_SID_DISABLE_NORMAL_MSG_TX    EQU  028H
KWP_SID_ENABLE_NORMAL_MSG_TX     EQU  029H
KWP_SID_DEFINE_LOCAL_ID          EQU  02CH   ; dynamicallyDefineLocalIdentifier
KWP_SID_IO_CONTROL_BY_LOCAL_ID   EQU  030H
KWP_SID_START_ROUTINE            EQU  031H   ; startRoutineByLocalIdentifier
KWP_SID_REQUEST_DOWNLOAD         EQU  034H
KWP_SID_REQUEST_UPLOAD           EQU  035H
KWP_SID_TRANSFER_DATA            EQU  036H
KWP_SID_REQUEST_TRANSFER_EXIT    EQU  037H
KWP_SID_WRITE_DATA_BY_LOCAL_ID   EQU  03BH
KWP_SID_WRITE_MEMORY_BY_ADDRESS  EQU  03DH
KWP_SID_TESTER_PRESENT           EQU  03EH
KWP_SID_NEGATIVE_RESPONSE        EQU  07FH
KWP_SID_START_COMMUNICATION      EQU  081H
KWP_SID_STOP_COMMUNICATION       EQU  082H
KWP_SID_ACCESS_TIMING_PARAMS     EQU  083H
KWP_SID_MFG_READ_DTC             EQU  0BAH   ; manufacturer: the DTCs with 3 bytes each

;@enum kwp_response
KWP_POSITIVE                     EQU  040H   ; added to the SID in a positive response

;@enum kwp_nrc
; the negative response codes (7F <SID> <NRC>)
KWP_NRC_GENERAL_REJECT           EQU  010H
KWP_NRC_SERVICE_NOT_SUPPORTED    EQU  011H
KWP_NRC_SUBFUNCTION_NOT_SUPPORTED EQU 012H   ; also an invalid format
KWP_NRC_BUSY_REPEAT_REQUEST      EQU  021H
KWP_NRC_CONDITIONS_NOT_CORRECT   EQU  022H
KWP_NRC_ROUTINE_NOT_COMPLETE     EQU  023H
KWP_NRC_REQUEST_OUT_OF_RANGE     EQU  031H
KWP_NRC_SECURITY_ACCESS_DENIED   EQU  033H
KWP_NRC_INVALID_KEY              EQU  035H
KWP_NRC_EXCEEDED_ATTEMPTS        EQU  036H
KWP_NRC_TIME_DELAY_NOT_EXPIRED   EQU  037H
KWP_NRC_DOWNLOAD_NOT_ACCEPTED    EQU  040H
KWP_NRC_IMPROPER_DOWNLOAD_TYPE   EQU  041H
KWP_NRC_CANT_DOWNLOAD_TO_ADDRESS EQU  042H
KWP_NRC_CANT_DOWNLOAD_BYTE_COUNT EQU  043H
KWP_NRC_UPLOAD_NOT_ACCEPTED      EQU  050H
KWP_NRC_TRANSFER_SUSPENDED       EQU  071H
KWP_NRC_TRANSFER_ABORTED         EQU  072H
KWP_NRC_ILLEGAL_ADDRESS_IN_BLOCK EQU  074H
KWP_NRC_ILLEGAL_BYTE_COUNT_IN_BLOCK EQU 075H
KWP_NRC_ILLEGAL_BLOCK_TYPE       EQU  076H
KWP_NRC_BLOCK_CHECKSUM_ERROR     EQU  077H
KWP_NRC_RESPONSE_PENDING         EQU  078H
KWP_NRC_WRONG_LENGTH             EQU  079H   ; ISO's incorrectByteCountDuringBlockTransfer; this firmware's "wrong length"
KWP_NRC_NOT_IN_ACTIVE_SESSION    EQU  080H   ; serviceNotSupportedInActiveDiagnosticSession
