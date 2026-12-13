; firmware/inc/tables.inc - the application's constant tables in page 28H (0A0000H-0A3FFFH),
; which the C reads through DPP1 (= 28H). Each is a label in asw/asw_header.a66 or
; asw/sys/data_0xa0500.a66 (both fixed); tools/build.py checks after the link that every
; address here is its label's, and tools/gen_c_headers.py makes build/gen/include/tables.h
; (name__addr, name__near) from it.
; a variant byte: 0A8H inhibits the diagnosis when the IDs differ (cop.c)
asw_hdr_variant              EQU  0A004CH
; the identification block (tools/build.py writes its IDs)
asw_id_block                 EQU  0A004EH
; the rate-based monitors: per monitor a near pointer to its words, 4 bytes apart
rbm_mon_tab                  EQU  0A06C0H
; a 3D map's descriptor over n_32 and toil (ivvt_meas.c)
ip3d_cam_meas_max            EQU  0A0788H
; a 2D map's descriptor over tia_st (tia.c)
ip2d_tia_spread_max          EQU  0A0C6EH
; a 2D map's descriptor over tia_st (tia.c)
ip2d_tia_t_is                EQU  0A0C76H
; EXCHANGE_ID's (page offset, page, length) blocks
ccp_id_blocks                EQU  0A0C98H
; ACTION_SERVICE's (page offset, page, length) blocks
ccp_id_blocks_2              EQU  0A0CCEH
; the CCP's download regions: start, end, id, flag (comm_ccp_region.c)
ccp_regions_1                EQU  0A0CF2H
; the CCP's upload and checksum regions
ccp_regions_0                EQU  0A0D1AH
; BUILD_CHKSUM's CRC-16 table, polynomial 1021H
ccp_crc16_tab                EQU  0A0D56H
; the DAQ lists' ODTs: base, count, first PID, 6 bytes a list
ccp_odt_tab                  EQU  0A0F56H
; RESUME's (destination, length) pairs (exec_ccp.c)
ccp_resume_regions           EQU  0A0F7AH
; the DAQ list numbers 1-4, 30, 31
ccp_daq_list_ids             EQU  0A0FA2H
; CAN1's 15 message objects, 16 bytes each
can1_obj_template            EQU  0A10B4H
; the DTC descriptors, 22 bytes each, by DTC id
dtc_desc                     EQU  0A122EH
; the DTC ids of the OBD groups (comm_readiness.c, comm_obd.c)
obd_grp_dtc_ids              EQU  0A1AF2H
; the local identifiers' data pointers (comm_lid.c)
kwp_lid_ptr_tab              EQU  0A20EAH
; and their lengths
kwp_lid_len_tab              EQU  0A2100H
; the injection valves' bit masks (sys_combustion.c)
iv_mask_tab                  EQU  0A2344H
; 16 masks, each clearing one bit from the top (Can2_Drv_Take_Pending)
can2_bit_clr_tab             EQU  0A2358H
; the CAN2 driver's 8 descriptors, 10 bytes each
can2_drv_desc                EQU  0A2378H
; the CAN2 interaction layer's 8 messages, 12 bytes each
can2_msg_tab                 EQU  0A23C8H
; a CAN2 object's initial 8 data bytes
can2_obj_data                EQU  0A2428H
; the CAN2 network management's constants (3, then the step and limit)
can2_nm_cfg                  EQU  0A2430H
; the DAQ lists' transmit records: first, count, message, overrun
ccp_daq_rec_tab              EQU  0A2436H
; the cylinder mask for the injection pattern restart (sys_spin_2.c)
tipr_cyl_cfg                 EQU  0A25EAH
; per segment its knock zone, cylinder and previous segment (crank.c)
seg_tab                      EQU  0A25EFH
; a reflected CRC table (comm_crc.c)
kwp_crc_tab                  EQU  0A25F6H
; the local identifiers' memory regions (comm_local.c)
kwp_local_regions            EQU  0A28FAH
; the KWP service tables' descriptors, on CAN and on K-Line (docs/firmware/kwp-dispatcher.md)
kwp_can_svc_table            EQU  0A2A4AH
kwp_kline_svc_table          EQU  0A2A56H
; the application's interface table for the bootloader (asw/sys/sys_spin.a66): a far pointer
; (offset, segment) or a data word pair per slot; the bootloader's C reads them by these names
app_if_kwp_dispatch          EQU  0A0410H
app_if_kwp_session_reset     EQU  0A0414H
app_if_commobj_handle        EQU  0A0418H
app_if_kwp_set_pending       EQU  0A041CH
app_if_kwp_hook_pre          EQU  0A0420H
app_if_kwp_hook_post         EQU  0A0424H
app_if_mbx_status            EQU  0A0428H
app_if_set_pending_by_handle EQU  0A042CH
app_if_tp_submit_segment     EQU  0A0430H
app_if_tp_send               EQU  0A0434H
app_if_clear_pending         EQU  0A0438H
app_if_tp_set_tx_data        EQU  0A043CH
app_if_bl_entry_prep         EQU  0A0440H
app_if_rd_mem_regions        EQU  0A0444H
app_if_wr_mem_regions        EQU  0A0448H
app_if_ecuid_tab_0           EQU  0A044CH
app_if_ecuid_tab_1           EQU  0A0450H
app_if_app_main              EQU  0A045AH
app_if_bl_entry              EQU  0A045EH
app_if_flash_hook_pre        EQU  0A0462H
app_if_flash_hook_post       EQU  0A0466H
app_if_flash_write_pre       EQU  0A046AH
app_if_init_adc              EQU  0A046EH
app_if_nvm_write             EQU  0A0472H
app_if_flash_write_post      EQU  0A0476H
app_if_stop_outputs          EQU  0A047AH
app_if_can2_rx_read          EQU  0A047EH
app_if_can2_tx_setup         EQU  0A0482H
app_if_can2_poll             EQU  0A0486H
app_if_reserved_0            EQU  0A048AH
app_if_reserved_1            EQU  0A048EH
app_if_reserved_2            EQU  0A0492H
app_if_redund_blk_a          EQU  0A049AH
app_if_redund_blk_b          EQU  0A04BEH
