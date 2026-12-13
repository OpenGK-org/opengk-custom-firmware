$NOLIST NOSYMLIST	; keep this file out of every module's listing and symbol table
; The DTCs by their descriptor index, the index and the OBD codes in the name: DTC_ID_0x63_P0562_VB_LOW.
; For index i the descriptor is at dtc_desc + 22 x i (DTC_DESC(id), asw/dtc/dtc.h) and the record at
; 0D0D0H + 14 x i (dtc_rec_<name>, zone_syms.inc). A descriptor holds up to three codes (+2, +4, +6,
; chosen by dtc_test_result); one without a code is an internal monitor. tools/gen_c_headers.py makes
; build/gen/include/dtc_ids.h from this file. See docs/firmware/dtc-manager.md.

;@enum dtc_id
DTC_ID_0x00_P0122_P0123_TPS_CIRCUIT         EQU  000H   ; codes P0122, P0123; record dtc_rec_p0123
DTC_ID_0x01_P0121_TPS_RANGE                 EQU  001H   ; codes P0121; record dtc_rec_p0121
DTC_ID_0x02_P0102_P0103_MAF                 EQU  002H   ; codes P0102, P0103; record dtc_rec_maf
DTC_ID_0x03_P0101_MAF_RANGE                 EQU  003H   ; codes P0101; record dtc_rec_p0101
DTC_ID_0x04_P0505_MAF_DIF_CH                EQU  004H   ; codes P0505; record dtc_rec_maf_dif_ch
DTC_ID_0x05_P0335_CRK                       EQU  005H   ; codes P0335; record dtc_rec_crk
DTC_ID_0x06_P0340_CAM                       EQU  006H   ; codes P0340; record dtc_rec_cam
DTC_ID_0x07_VS_PLAUS                        EQU  007H   ; no code: internal; record dtc_rec_vs_plaus
DTC_ID_0x08_MWSS                            EQU  008H   ; no code: internal; record dtc_rec_mwss
DTC_ID_0x09_P0501_VS                        EQU  009H   ; codes P0501; record dtc_rec_vs
DTC_ID_0x0A_P0112_P0113_TIA                 EQU  00AH   ; codes P0112, P0113; record dtc_rec_tia
DTC_ID_0x0B_P0111_TIA_PLAUS_DIAG            EQU  00BH   ; codes P0111; record dtc_rec_tia_plaus_diag
DTC_ID_0x0C_P0117_P0118_TCO                 EQU  00CH   ; codes P0117, P0118; record dtc_rec_tco
DTC_ID_0x0D_TCO_SUB                         EQU  00DH   ; no code: internal; record dtc_rec_tco_sub
DTC_ID_0x0E_TIA_TCO                         EQU  00EH   ; no code: internal; record dtc_rec_tia_tco
DTC_ID_0x0F_P0116_TCO_RAT                   EQU  00FH   ; codes P0116; record dtc_rec_tco_rat
DTC_ID_0x10_P0119_TCO_GRD                   EQU  010H   ; codes P0119; record dtc_rec_tco_grd
DTC_ID_0x11_P0125_TCO_LAM                   EQU  011H   ; codes P0125; record dtc_rec_tco_lam
DTC_ID_0x12_P0128_THERMOSTAT                EQU  012H   ; codes P0128; record dtc_rec_p0128
DTC_ID_0x13_P0130_P0131_P0132_VLS_UP        EQU  013H   ; codes P0130, P0131, P0132; record dtc_rec_vls_up
DTC_ID_0x14_P0134_VLS_UP_B                  EQU  014H   ; codes P0134; record dtc_rec_vls_up_b
DTC_ID_0x15_VLS_UP_PUC                      EQU  015H   ; no code: internal; record dtc_rec_vls_up_puc
DTC_ID_0x16_VLS_UP_STK                      EQU  016H   ; no code: internal; record dtc_rec_vls_up_stk
DTC_ID_0x17_P0170_VLS_UP_C                  EQU  017H   ; codes P0170; record dtc_rec_vls_up_c
DTC_ID_0x18_P0136_P0137_P0138_VLS_DOWN      EQU  018H   ; codes P0136, P0137, P0138; record dtc_rec_vls_down
DTC_ID_0x19_VLS_DOWN_PUC                    EQU  019H   ; no code: internal; record dtc_rec_vls_down_puc
DTC_ID_0x1A_P0140_O2_B1S2_NO_ACTIVITY       EQU  01AH   ; codes P0140; record dtc_rec_p0140
DTC_ID_0x1B_P0031_P0032_O2H_B1S1_CIRCUIT    EQU  01BH   ; codes P0031, P0032; record dtc_rec_p0032
DTC_ID_0x1C_P0037_P0038_O2H_B1S2_CIRCUIT    EQU  01CH   ; codes P0037, P0038; record dtc_rec_p0038
DTC_ID_0x1D_P0030_O2H_0                     EQU  01DH   ; codes P0030; record dtc_rec_o2h_0
DTC_ID_0x1E_P0036_O2H_1                     EQU  01EH   ; codes P0036; record dtc_rec_o2h_1
DTC_ID_0x1F_P0420_CAT_EFF                   EQU  01FH   ; codes P0420; record dtc_rec_cat_eff
DTC_ID_0x20_P1134_O2_B1S1_TRANSITION        EQU  020H   ; codes P1134; record dtc_rec_p1134
DTC_ID_0x21_P0133_O2_0                      EQU  021H   ; codes P0133; record dtc_rec_o2_0
DTC_ID_0x22_P0139_O2_1                      EQU  022H   ; codes P0139; record dtc_rec_o2_1
DTC_ID_0x23_O2_2                            EQU  023H   ; no code: internal; record dtc_rec_o2_2
DTC_ID_0x24_P0171_P0172_FSD                 EQU  024H   ; codes P0171, P0172; record dtc_rec_fsd
DTC_ID_0x25_P0444_P0445_PURGE_VALVE_CIRCUIT EQU  025H   ; codes P0444, P0445; record dtc_rec_p0445
DTC_ID_0x26_P0441_CP_4                      EQU  026H   ; codes P0441; record dtc_rec_cp_4
DTC_ID_0x27_P0452_P0453_DTP_SENS            EQU  027H   ; codes P0452, P0453; record dtc_rec_dtp_sens
DTC_ID_0x28_P0451_DTP_CON                   EQU  028H   ; codes P0451; record dtc_rec_dtp_con
DTC_ID_0x29_P0454_DTP_NOISE                 EQU  029H   ; codes P0454; record dtc_rec_dtp_noise
DTC_ID_0x2A_P0456_CP_0                      EQU  02AH   ; codes P0456; record dtc_rec_cp_0
DTC_ID_0x2B_P0442_EVAP_LEAK_SMALL           EQU  02BH   ; codes P0442; record 00D32AH
DTC_ID_0x2C_P0455_EVAP_LEAK_LARGE           EQU  02CH   ; codes P0455; record 00D338H
DTC_ID_0x2D_P0457_EVAP_FUEL_CAP             EQU  02DH   ; codes P0457; record 00D346H
DTC_ID_0x2E_P0447_P0448_VENT_VALVE_CIRCUIT  EQU  02EH   ; codes P0447, P0448; record dtc_rec_p0448
DTC_ID_0x2F_P0449_SOV_MECHA                 EQU  02FH   ; codes P0449; record dtc_rec_sov_mecha
DTC_ID_0x30_P0261_P0262_INJECTOR_1          EQU  030H   ; codes P0261, P0262; record dtc_rec_p0262
DTC_ID_0x31_P0267_P0268_INJECTOR_3          EQU  031H   ; codes P0267, P0268; record 00D37EH
DTC_ID_0x32_P0270_P0271_INJECTOR_4          EQU  032H   ; codes P0270, P0271; record 00D38CH
DTC_ID_0x33_P0264_P0265_INJECTOR_2          EQU  033H   ; codes P0264, P0265; record 00D39AH
DTC_ID_0x34_P0351_COIL_A                    EQU  034H   ; codes P0351; record dtc_rec_p0351
DTC_ID_0x35_P0353_COIL_C                    EQU  035H   ; codes P0353; record 00D3B6H
DTC_ID_0x36_P0354_COIL_D                    EQU  036H   ; codes P0354; record 00D3C4H
DTC_ID_0x37_P0352_COIL_B                    EQU  037H   ; codes P0352; record 00D3D2H
DTC_ID_0x38_P0325_NL_KNK                    EQU  038H   ; codes P0325; record dtc_rec_nl_knk
DTC_ID_0x39_P1326                           EQU  039H   ; codes P1326; record 00D3EEH
DTC_ID_0x3A_P1327                           EQU  03AH   ; codes P1327; record 00D3FCH
DTC_ID_0x3B_P1328                           EQU  03BH   ; codes P1328; record 00D40AH
DTC_ID_0x3C_P1329                           EQU  03CH   ; codes P1329; record 00D418H
DTC_ID_0x3D_P1505_P1506_ISA_1               EQU  03DH   ; codes P1505, P1506; record dtc_rec_isa_1
DTC_ID_0x3E_P1507_P1508_ISA_2               EQU  03EH   ; codes P1507, P1508; record dtc_rec_isa_2
DTC_ID_0x3F_P0506_ISAPWM_L                  EQU  03FH   ; codes P0506; record dtc_rec_isapwm_l
DTC_ID_0x40_P0507_ISAPWM_H                  EQU  040H   ; codes P0507; record dtc_rec_isapwm_h
DTC_ID_0x41_P1545                           EQU  041H   ; codes P1545; record dtc_rec_p1545
DTC_ID_0x42_P0230_FUEL_PUMP_RELAY           EQU  042H   ; codes P0230; record dtc_rec_p0230
DTC_ID_0x43_P0605_ECU_ROM                   EQU  043H   ; codes P0605; record dtc_rec_p0605
DTC_ID_0x44_P0630_VIN                       EQU  044H   ; codes P0630; record dtc_rec_vin
DTC_ID_0x45_P0315_T_SEG                     EQU  045H   ; codes P0315; record dtc_rec_t_seg
DTC_ID_0x46_P0300_MIS                       EQU  046H   ; codes P0300; record dtc_rec_mis
DTC_ID_0x47_P0301_MISFIRE_CYL_1             EQU  047H   ; codes P0301; record dtc_rec_p0301
DTC_ID_0x48_P0303_MISFIRE_CYL_3             EQU  048H   ; codes P0303; record 00D4C0H
DTC_ID_0x49_P0304_MISFIRE_CYL_4             EQU  049H   ; codes P0304; record 00D4CEH
DTC_ID_0x4A_P0302_MISFIRE_CYL_2             EQU  04AH   ; codes P0302; record 00D4DCH
DTC_ID_0x4B_P0650_MIL_CIRCUIT               EQU  04BH   ; codes P0650; record dtc_rec_p0650
DTC_ID_0x4C_P1693_IMOB_TRANSPONDER                    EQU  04CH   ; codes P1693; record dtc_rec_imob_a
DTC_ID_0x4D_P1691_IMOB_ANTENNA                    EQU  04DH   ; codes P1691; record dtc_rec_imob_b
DTC_ID_0x4E_P1694_IMOB_INVALID_REQUEST                    EQU  04EH   ; codes P1694; record dtc_rec_imob_c
DTC_ID_0x4F_P1690_IMOB_NO_RESPONSE                    EQU  04FH   ; codes P1690; record dtc_rec_imob_d
DTC_ID_0x50_P1696_IMOB_E                    EQU  050H   ; codes P1696; record dtc_rec_p1696
DTC_ID_0x51_P0648_IMOB_LAMP                 EQU  051H   ; codes P0648; record dtc_rec_p0648
DTC_ID_0x52_P1624                           EQU  052H   ; codes P1624; record dtc_rec_p1624
DTC_ID_0x53_P1625                           EQU  053H   ; codes P1625; record dtc_rec_p1625
DTC_ID_0x54_P0560_SYSTEM_VOLTAGE            EQU  054H   ; codes P0560; record dtc_rec_p0560
DTC_ID_0x55_U0001_CAN_BUS_OFF               EQU  055H   ; codes U0001; record dtc_rec_can_bus_off
DTC_ID_0x56_U0101_TIMEOUT_TCU1              EQU  056H   ; codes U0101; record dtc_rec_timeout_tcu1
DTC_ID_0x57_P1609_TIMEOUT_TCS1              EQU  057H   ; codes P1609; record dtc_rec_timeout_tcs1
DTC_ID_0x58_P0700_TCU_MIL_REQUEST           EQU  058H   ; codes P0700; record dtc_rec_p0700
DTC_ID_0x59_P0197_P0198_TOIL                EQU  059H   ; codes P0197, P0198; record dtc_rec_toil
DTC_ID_0x5A_TOIL_STUCK                      EQU  05AH   ; no code: internal; record dtc_rec_toil_stuck
DTC_ID_0x5B_TOIL_PLAUS_H                    EQU  05BH   ; no code: internal; record dtc_rec_toil_plaus_h
DTC_ID_0x5C_TOIL_PLAUS_L                    EQU  05CH   ; no code: internal; record dtc_rec_toil_plaus_l
DTC_ID_0x5D_P0196_TOIL_RAT                  EQU  05DH   ; codes P0196; record dtc_rec_toil_rat
DTC_ID_0x5E_AD_MEC_REF_IVVT                 EQU  05EH   ; no code: internal; record dtc_rec_ad_mec_ref_ivvt
DTC_ID_0x5F_TOOTH_OFF_IVVT                  EQU  05FH   ; no code: internal; record dtc_rec_tooth_off_ivvt
DTC_ID_0x60_P0016_CRK_CAM_CORRELATION       EQU  060H   ; codes P0016; record dtc_rec_p0016
DTC_ID_0x61_P0011_CAM_DIF_IVVT              EQU  061H   ; codes P0011; record dtc_rec_cam_dif_ivvt
DTC_ID_0x62_P0076_P0077_SLV_IVVT            EQU  062H   ; codes P0076, P0077; record dtc_rec_slv_ivvt
DTC_ID_0x63_P0562_VB_LOW                    EQU  063H   ; codes P0562; record dtc_rec_vb_low
DTC_ID_0x64_P0563_VB_HIGH                   EQU  064H   ; codes P0563; record dtc_rec_vb_high
DTC_ID_0x65_P0532_P0533_ACP                 EQU  065H   ; codes P0532, P0533; record dtc_rec_acp
