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
; the map descriptors in page 28H that the C uses (IP2D/IP3D), named after their map
ip3d_td                      EQU  0A050CH
ip2d_td_mpl                  EQU  0A0518H
ip2d_dly_st_ivvt             EQU  0A0520H
ip2d_toil_max_ivvt           EQU  0A0528H
ip2d_pv_av_fl_ivvt           EQU  0A0530H
ip2d_cmb_ivvt                EQU  0A0538H
ip3d_cam_sp_afs_lgrd         EQU  0A0540H
ip3d_cyc_min_adh_ivvt        EQU  0A0554H
ip2d_ivvthpwm_adh            EQU  0A0560H
ip3d_ivvthpwm_ad_chg         EQU  0A0568H
ip2d_ivvthpwm_cor_drift_ad   EQU  0A0578H
ip2d_cyc_min_drift_ad_ivvt   EQU  0A0580H
ip2d_ivvtpwm_cle_slv         EQU  0A05A8H
ip2d_fac_tmag_ivvtpwm        EQU  0A05BEH
ip2d_n_grd_thd               EQU  0A05C6H
ip2d_pv_av_tps_av            EQU  0A05CEH
ip2d_amp_dec                 EQU  0A05D6H
ip2d_crlc_opg_sp_mdl_isa     EQU  0A05DEH
ip3d_opg_sp_mdl_bas_isa      EQU  0A05E6H
ip3d_tmag_ivvt               EQU  0A05F2H
ip3d_fac_tq_req_driv_pas     EQU  0A05FEH
ip3d_fac_tq_req_driv_act     EQU  0A060AH
ip3d_fac_tq_req_driv_at      EQU  0A0616H
ip3d_tqi_ref                 EQU  0A0622H
ip3d_tqi_ref_2               EQU  0A062EH
ip3d_maf_sp                  EQU  0A063AH
ip3d_tqi_ref_3               EQU  0A0646H
ip3d_maf_sp_2                EQU  0A0652H
ip3d_tqfr_add                EQU  0A065EH
ip2d_tqfr_st                 EQU  0A066AH
ip2d_tqfr_dec_st             EQU  0A0672H
ip3d_tq_loss_lim             EQU  0A067AH
ip3d_tq_st                   EQU  0A0686H
ip2d_acp                     EQU  0A069EH
ip3d_iga_bas_amp_cor         EQU  0A070CH
ip3d_iga_bas_ofs_ivvt        EQU  0A0718H
ip2d_iga_bas_fac_ivvt        EQU  0A0724H
ip3d_iga_ref_ofs_ivvt        EQU  0A072CH
ip2d_iga_ref_fac_ivvt        EQU  0A0738H
ip3d_p_d_dt_is               EQU  0A0740H
ip3d_p_d_is                  EQU  0A074CH
ip3d_fac_n_grd_is            EQU  0A0758H
ip3d_tq_i_is                 EQU  0A0764H
ip2d_sum_cam_ad_ivvt         EQU  0A0770H
ip3d_fac_cam_sp_add_ch_pl_ivvt EQU  0A07AAH
ip2d_pv_av_fl_ivvt_2         EQU  0A07B6H
ip3d_pq_stat                 EQU  0A07DCH
ip3d_ar_red_isa              EQU  0A07E8H
ip2d_vs_min_perc_max_th_diag EQU  0A07F4H
ip2d_load_min_perc_max_th_diag EQU  0A07FCH
ip3d_opg_rel_st_isa_at       EQU  0A0804H
ip3d_opg_rel_st_isa_mt       EQU  0A0810H
ip2d_opg_rel_st_isa_pv       EQU  0A081CH
ip2d_fac_tia_opg_st_isa      EQU  0A0824H
ip3d_fac_amp_opg_st_isa      EQU  0A082CH
ip3d_opg_sp_st_isa           EQU  0A0838H
ip3d_ti_is_1                 EQU  0A0844H
ip3d_ti_is_2                 EQU  0A0850H
ip2d_toil_mdl_dif_min_diag   EQU  0A085CH
ip2d_toil_mes_dif_min_diag   EQU  0A0864H
ip2d_fac_t_tra               EQU  0A086CH
ip3d_fac_tq_add_cor_ch       EQU  0A0874H
ip2d_fac_tco_st_cor_wf_pos_vo EQU  0A0880H
ip2d_fac_tco_st_cor_wf_neg_vo EQU  0A0888H
ip3d_fac_wf_vo_tib_int_fdout EQU  0A0890H
ip3d_fac_wf_vo_tco_fdout     EQU  0A089CH
ip3d_ti_dif_wf_pos_vo_chg    EQU  0A08A8H
ip3d_ti_dif_wf_neg_vo_chg    EQU  0A08B4H
ip2d_fac_tib_cor             EQU  0A08C0H
ip3d_n_dif_ref_lpf_aj_min    EQU  0A0946H
ip2d_n_dif_ref_lpf_aj_max    EQU  0A0952H
ip3d_n_gear_shift_ofs        EQU  0A095AH
ip2d_gr_mt                   EQU  0A0966H
ip2d_gr_mt_rng_1             EQU  0A096EH
ip2d_gr_mt_rng_2             EQU  0A0976H
ip3d_crlc_n_vs_ratio_fil     EQU  0A097EH
ip2d_ipm_eff_iga             EQU  0A098AH
ip2d_iga_lgrd_ast            EQU  0A0992H
ip3d_iga_dif_min_bas         EQU  0A099AH
ip3d_iga_dif_min             EQU  0A09A6H
ip2d_fac_iga_dif_min         EQU  0A09B2H
ip2d_iga_dif_sp              EQU  0A09BAH
ip3d_tqi_ref_4               EQU  0A09C2H
ip2d_iga_dif_min_teg         EQU  0A09CEH
ip2d_ipm_eff_iga_2           EQU  0A09D6H
ip2d_opg_sp_lih_isa          EQU  0A09EAH
ip3d_opg_sp_lgrd_st_isa      EQU  0A09F2H
ip3d_isapwm_isa              EQU  0A09FEH
ip2d_fac_vvt                 EQU  0A0A0AH
ip2d_rev_nr_clc_ivvt         EQU  0A0A12H
ip3d_ar_red_isa_2            EQU  0A0A1AH
ip3d_ar_red_thr              EQU  0A0A26H
ip2d_fac_n_sp_add_cat        EQU  0A0A32H
ip2d_dri_n_sp_add_min_vb     EQU  0A0A3AH
ip2d_n_sp_add_vb_min_vb      EQU  0A0A42H
ip2d_n_sp_lgrd               EQU  0A0A4AH
ip3d_n_sp_ofs_vs_mt          EQU  0A0A52H
ip3d_int_teg                 EQU  0A0A5EH
ip3d_int_teg_thd             EQU  0A0A6AH
ip2d_ctr_cold_st             EQU  0A0A76H
ip3d_ipm_teg_1               EQU  0A0A7EH
ip2d_ipm_add_teg_iga         EQU  0A0A8AH
ip2d_fac_lamb_teg            EQU  0A0A92H
ip2d_fac_scc_teg             EQU  0A0A9AH
ip2d_add_teg_stat_scc        EQU  0A0AA2H
ip2d_fac_vs_teg_1            EQU  0A0AAAH
ip2d_crlc_teg_inc_1          EQU  0A0AB2H
ip2d_crlc_teg_dec_1          EQU  0A0ABAH
ip2d_teg_subt_st             EQU  0A0AC2H
ip2d_dec_teg_subt            EQU  0A0ACAH
ip3d_int_teg_cat_down_thd    EQU  0A0AD2H
ip3d_add_teg_exo             EQU  0A0ADEH
ip2d_crlc_teg_down_inc_1     EQU  0A0AEAH
ip2d_crlc_teg_down_dec_1     EQU  0A0AF2H
ip2d_teg_down_subt_st        EQU  0A0AFAH
ip2d_dec_teg_down_subt       EQU  0A0B02H
ip3d_teg_s_1                 EQU  0A0B0AH
ip2d_crlc_teg_inc_s_1        EQU  0A0B16H
ip2d_crlc_teg_dec_s_1        EQU  0A0B1EH
ip3d_add_teg_exo_s           EQU  0A0B3EH
ip3d_ti_vo_wup               EQU  0A0B4AH
ip3d_fac_ti_vo_wup           EQU  0A0B56H
ip3d_tq_loss_trans_at        EQU  0A0B62H
ip2d_fac_n_dif_is            EQU  0A0B6EH
ip3d_tqi_min_req_pu          EQU  0A0B76H
ip2d_tqi_min_req_pu_ofs_amp  EQU  0A0B82H
ip3d_tqi_gs_min_fast_dec     EQU  0A0B8AH
ip3d_tqi_gs_min_fast_dec_esp EQU  0A0B96H
ip3d_tqi_min_pu              EQU  0A0BA2H
ip2d_tqi_add_puc             EQU  0A0BAEH
ip2d_tqi_min_pu_ofs_amp      EQU  0A0BB6H
ip2d_tqi_msr_can_max         EQU  0A0BBEH
ip2d_ipm_eff_iga_3           EQU  0A0BC6H
ip3d_fac_tq_aj               EQU  0A0BCEH
ip2d_n_dif_aj_thd_ac_mt      EQU  0A0BDAH
ip2d_n_dif_aj_thd_deacc_mt   EQU  0A0BE2H
ip2d_n_dif_aj_thd_ac_at      EQU  0A0BEAH
ip2d_n_dif_aj_thd_deacc_at   EQU  0A0BF2H
ip3d_tq_add_ch               EQU  0A0BFAH
ip3d_fac_tq_add_ch           EQU  0A0C06H
ip3d_tq_add_ch_is            EQU  0A0C12H
ip3d_n_tur_conv              EQU  0A0C1EH
ip3d_fac_tq_conv_tra         EQU  0A0C2AH
ip2d_nr_pat_scc              EQU  0A0C36H
ip2d_accin_dly_st            EQU  0A0C3EH
ip2d_tco_sub_inc_diag_fast   EQU  0A0C46H
ip2d_tco_sub_inc_diag_slow   EQU  0A0C4EH
ip3d_fac_tco_sub_inc_fast    EQU  0A0C56H
ip3d_fac_tco_sub_inc_slow    EQU  0A0C62H
ip2d_t_min_ls                EQU  0A0FEEH
ip3d_maf_kgh_mes_fac         EQU  0A0FF6H
ip2d_fac_maf_trim_cor        EQU  0A1002H
ip2d_tps_seg_maf_max         EQU  0A100AH
ip2d_maf_tps_plaus_diag_2    EQU  0A1012H
ip3d_opg_sp_lim_isa          EQU  0A101AH
ip2d_maf_mdl_dif_opg_lim_isa EQU  0A1026H
ip3d_diagcp_mdl_estim        EQU  0A102EH
ip2d_diagcp_vol              EQU  0A103AH
ip2d_fac_diagcp_vol          EQU  0A1042H
ip2d_maf_cps_sp_vap_chk      EQU  0A104AH
ip3d_cl_crlc_ramp_open_vap_chk EQU  0A1052H
ip2d_isapwm_min_diag         EQU  0A1094H
ip2d_isapwm_max_diag         EQU  0A109CH
ip3d_on_cfa_es               EQU  0A11A4H
ip3d_tq_add_ch_is_2          EQU  0A1212H
ip2d_soi_ast                 EQU  0A1BAEH
