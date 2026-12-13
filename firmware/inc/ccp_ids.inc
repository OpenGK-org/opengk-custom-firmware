$NOLIST NOSYMLIST	; keep this file out of every module's listing and symbol table
; The CCP (ASAM CCP 2.1) codes by name: the command codes, the error codes, the resources and
; the session status bits. tools/gen_c_headers.py makes build/gen/include/ccp_ids.h from this
; file: each ";@enum" group is a C enum. Assembly modules $INCLUDE (ccp_ids.inc).

;@enum ccp_cmd
; the command codes (byte 0 of a CRO)
CCP_CMD_0x01_CONNECT                EQU  001H
CCP_CMD_0x02_SET_MTA                EQU  002H
CCP_CMD_0x03_DNLOAD                 EQU  003H
CCP_CMD_0x04_UPLOAD                 EQU  004H
CCP_CMD_0x05_TEST                   EQU  005H
CCP_CMD_0x06_START_STOP             EQU  006H
CCP_CMD_0x07_DISCONNECT             EQU  007H
CCP_CMD_0x08_START_STOP_ALL         EQU  008H
CCP_CMD_0x09_GET_ACTIVE_CAL_PAGE    EQU  009H
CCP_CMD_0x0C_SET_S_STATUS           EQU  00CH
CCP_CMD_0x0D_GET_S_STATUS           EQU  00DH
CCP_CMD_0x0E_BUILD_CHKSUM           EQU  00EH
CCP_CMD_0x0F_SHORT_UP               EQU  00FH
CCP_CMD_0x10_CLEAR_MEMORY           EQU  010H
CCP_CMD_0x11_SELECT_CAL_PAGE        EQU  011H
CCP_CMD_0x12_GET_SEED               EQU  012H
CCP_CMD_0x13_UNLOCK                 EQU  013H
CCP_CMD_0x14_GET_DAQ_SIZE           EQU  014H
CCP_CMD_0x15_SET_DAQ_PTR            EQU  015H
CCP_CMD_0x16_WRITE_DAQ              EQU  016H
CCP_CMD_0x17_EXCHANGE_ID            EQU  017H
CCP_CMD_0x18_PROGRAM                EQU  018H
CCP_CMD_0x19_MOVE                   EQU  019H
CCP_CMD_0x1B_GET_CCP_VERSION        EQU  01BH
CCP_CMD_0x20_DIAG_SERVICE           EQU  020H
CCP_CMD_0x21_ACTION_SERVICE         EQU  021H
CCP_CMD_0x22_PROGRAM_6              EQU  022H
CCP_CMD_0x23_DNLOAD_6               EQU  023H

;@enum ccp_err
; the error codes (byte 1 of a CRM)
CCP_ERR_0x00_ACK                    EQU  000H
CCP_ERR_0x01_DAQ_OVERLOAD           EQU  001H
CCP_ERR_0x10_CMD_BUSY               EQU  010H
CCP_ERR_0x11_DAQ_BUSY               EQU  011H
CCP_ERR_0x12_INTERNAL_TIMEOUT       EQU  012H
CCP_ERR_0x18_KEY_REQUEST            EQU  018H
CCP_ERR_0x19_SESSION_STATUS_REQUEST EQU  019H
CCP_ERR_0x20_COLD_START_REQUEST     EQU  020H
CCP_ERR_0x21_CAL_INIT_REQUEST       EQU  021H
CCP_ERR_0x22_DAQ_INIT_REQUEST       EQU  022H
CCP_ERR_0x23_CODE_UPDATE_REQUEST    EQU  023H
CCP_ERR_0x30_UNKNOWN_COMMAND        EQU  030H
CCP_ERR_0x31_COMMAND_SYNTAX         EQU  031H
CCP_ERR_0x32_OUT_OF_RANGE           EQU  032H
CCP_ERR_0x33_ACCESS_DENIED          EQU  033H
CCP_ERR_0x34_OVERLOAD               EQU  034H
CCP_ERR_0x35_ACCESS_LOCKED          EQU  035H
CCP_ERR_0x36_NOT_AVAILABLE          EQU  036H

;@enum ccp_res
; the resources (GET_SEED, UNLOCK, ccp_res_avail, ccp_prot_mask)
CCP_RES_0x01_CAL                    EQU  001H
CCP_RES_0x02_DAQ                    EQU  002H
CCP_RES_0x40_PGM                    EQU  040H

;@enum ccp_sstat
; the session status bits (SET_S_STATUS, GET_S_STATUS)
CCP_SSTAT_0x01_CAL                  EQU  001H
CCP_SSTAT_0x02_DAQ                  EQU  002H
CCP_SSTAT_0x04_RESUME               EQU  004H
CCP_SSTAT_0x40_STORE                EQU  040H
CCP_SSTAT_0x80_RUN                  EQU  080H

;@enum ccp_action
; the services of ACTION_SERVICE (21h, PGM): ccp.md
CCP_ACTION_0x12_ENGINE_IDLE         EQU  012H   ; the engine stopped: programming ready
CCP_ACTION_0x13_RSW_WRITE           EQU  013H   ; DNLOAD to 082000H-087FFFH goes through RSW_Write
CCP_ACTION_0x14_CALL_RSW            EQU  014H   ; call the RSW at 082018H
CCP_ACTION_0x15_COMPARE_ID          EQU  015H   ; compare an ID block (ccp_id_blocks_2)

;@enum ccp_pid
; byte 0 of a DTO: below FEh a DAQ list's ODT
CCP_PID_0xFF_CRM                    EQU  0FFH   ; the command's response
CCP_PID_0xFE_EVENT                  EQU  0FEH   ; an event message (a request to the tool, a DAQ overrun)

;@enum ccp_station
CCP_STATION_0x0001_ECU              EQU  00001H   ; this ECU's station address (CONNECT, TEST, DISCONNECT)

;@enum ccp_version
; GET_CCP_VERSION's answer: CCP 2.1
CCP_VERSION_0x02_MAJOR              EQU  002H
CCP_VERSION_0x01_MINOR              EQU  001H

;@enum ccp_mta
; SET_MTA's memory transfer address number
CCP_MTA_0x00_MTA0                   EQU  000H   ; DNLOAD, UPLOAD, BUILD_CHKSUM, PROGRAM ...
CCP_MTA_0x01_MTA1                   EQU  001H   ; MOVE's destination

;@enum ccp_disconnect
CCP_DISC_0x00_TEMPORARY             EQU  000H
CCP_DISC_0x01_END_OF_SESSION        EQU  001H   ; the resources locked again; running DAQ lists kept for RESUME

;@enum ccp_daq
; START_STOP's mode, which is also a DAQ list's state (byte 0 of its record at ccp_daq_list_0_)
CCP_DAQ_0x00_STOP                   EQU  000H
CCP_DAQ_0x01_START                  EQU  001H   ; running
CCP_DAQ_0x02_PREPARE                EQU  002H   ; prepared for START_STOP_ALL's synchronized start
CCP_DAQ_0x03_RESUME                 EQU  003H   ; a state only: running at an END_OF_SESSION disconnect, started again by RESUME

;@enum ccp_start_stop_all
CCP_SSALL_0x00_STOP                 EQU  000H   ; every DAQ list
CCP_SSALL_0x01_START                EQU  001H   ; the prepared lists

