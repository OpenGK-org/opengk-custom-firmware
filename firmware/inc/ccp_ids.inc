$NOLIST NOSYMLIST	; keep this file out of every module's listing and symbol table
; The CCP (ASAM CCP 2.1) codes by name: the command codes, the error codes, the resources and
; the session status bits. tools/gen_c_headers.py makes build/gen/include/ccp_ids.h from this
; file: each ";@enum" group is a C enum. Assembly modules $INCLUDE (ccp_ids.inc).

;@enum ccp_cmd
; the command codes (byte 0 of a CRO)
CCP_CMD_CONNECT                  EQU  001H
CCP_CMD_SET_MTA                  EQU  002H
CCP_CMD_DNLOAD                   EQU  003H
CCP_CMD_UPLOAD                   EQU  004H
CCP_CMD_TEST                     EQU  005H
CCP_CMD_START_STOP               EQU  006H
CCP_CMD_DISCONNECT               EQU  007H
CCP_CMD_START_STOP_ALL           EQU  008H
CCP_CMD_GET_ACTIVE_CAL_PAGE      EQU  009H
CCP_CMD_SET_S_STATUS             EQU  00CH
CCP_CMD_GET_S_STATUS             EQU  00DH
CCP_CMD_BUILD_CHKSUM             EQU  00EH
CCP_CMD_SHORT_UP                 EQU  00FH
CCP_CMD_CLEAR_MEMORY             EQU  010H
CCP_CMD_SELECT_CAL_PAGE          EQU  011H
CCP_CMD_GET_SEED                 EQU  012H
CCP_CMD_UNLOCK                   EQU  013H
CCP_CMD_GET_DAQ_SIZE             EQU  014H
CCP_CMD_SET_DAQ_PTR              EQU  015H
CCP_CMD_WRITE_DAQ                EQU  016H
CCP_CMD_EXCHANGE_ID              EQU  017H
CCP_CMD_PROGRAM                  EQU  018H
CCP_CMD_MOVE                     EQU  019H
CCP_CMD_GET_CCP_VERSION          EQU  01BH
CCP_CMD_DIAG_SERVICE             EQU  020H
CCP_CMD_ACTION_SERVICE           EQU  021H
CCP_CMD_PROGRAM_6                EQU  022H
CCP_CMD_DNLOAD_6                 EQU  023H

;@enum ccp_err
; the error codes (byte 1 of a CRM)
CCP_ACK                          EQU  000H
CCP_ERR_DAQ_OVERLOAD             EQU  001H
CCP_ERR_CMD_BUSY                 EQU  010H
CCP_ERR_DAQ_BUSY                 EQU  011H
CCP_ERR_INTERNAL_TIMEOUT         EQU  012H
CCP_ERR_KEY_REQUEST              EQU  018H
CCP_ERR_SESSION_STATUS_REQUEST   EQU  019H
CCP_ERR_COLD_START_REQUEST       EQU  020H
CCP_ERR_CAL_INIT_REQUEST         EQU  021H
CCP_ERR_DAQ_INIT_REQUEST         EQU  022H
CCP_ERR_CODE_UPDATE_REQUEST      EQU  023H
CCP_ERR_UNKNOWN_COMMAND          EQU  030H
CCP_ERR_COMMAND_SYNTAX           EQU  031H
CCP_ERR_OUT_OF_RANGE             EQU  032H
CCP_ERR_ACCESS_DENIED            EQU  033H
CCP_ERR_OVERLOAD                 EQU  034H
CCP_ERR_ACCESS_LOCKED            EQU  035H
CCP_ERR_NOT_AVAILABLE            EQU  036H

;@enum ccp_res
; the resources (GET_SEED, UNLOCK, ccp_res_avail, ccp_prot_mask)
CCP_RES_CAL                      EQU  001H
CCP_RES_DAQ                      EQU  002H
CCP_RES_PGM                      EQU  040H

;@enum ccp_sstat
; the session status bits (SET_S_STATUS, GET_S_STATUS)
CCP_SSTAT_CAL                    EQU  001H
CCP_SSTAT_DAQ                    EQU  002H
CCP_SSTAT_RESUME                 EQU  004H
CCP_SSTAT_STORE                  EQU  040H
CCP_SSTAT_RUN                    EQU  080H

;@enum ccp_action
; the services of ACTION_SERVICE (21h, PGM): ccp.md
CCP_ACTION_0x12_ENGINE_IDLE      EQU  012H   ; the engine stopped: programming ready
CCP_ACTION_0x13_RSW_WRITE        EQU  013H   ; DNLOAD to 082000H-087FFFH goes through RSW_Write
CCP_ACTION_0x14_CALL_RSW         EQU  014H   ; call the RSW at 082018H
CCP_ACTION_0x15_COMPARE_ID       EQU  015H   ; compare an ID block (ccp_id_blocks_2)
