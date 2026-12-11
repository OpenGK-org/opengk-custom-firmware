"""asw/sys/sys_adcic.c against sys_adcic.a66.

Each function (far): the ADC's control and interrupt registers, P2/P3 and
their direction and open-drain registers, CC10/CC17's interrupt control
and the CAPCOM modes random before (interrupts are off: requests stay
pending) and compared after, the variables random. Set_lv_err_com_resp_imob
converts the 16 channels, waiting on ADCON's busy bit with a T1 timeout:
T1 runs (ADCON's start and busy bits clear before). R13-R15 preserved for
Reset_ADCIC_4da (FuelPump_Out_Init's caller passes them to the
bootloader).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "429cf71"

SFRS = ("ADCON", "ADCIC", "ADDAT", "P2", "DP2", "ODP2", "P3", "DP3", "ODP3", "CC10IC", "CC17IC", "CCM2", "CCM4")


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def inputs(rng):
    v = {n: rng.getrandbits(16) for n in SFRS}
    v["ADCON"] &= ~0x0380                                        # no conversion running
    for n in ("p_maf_lin_tab", "p_maf_lin_tab_pag", "v_igk_acc", "vb_acc", "acp_avg_acc", "maf_raw",
              "lv_err_com_resp_imob", "lv_ecu_stat"):
        v[ram(n)] = w(rng.getrandbits(16))
    for n in ("ctr_igk_low", "div_vb_avg", "div_acp_avg", "div_adc_ch1", "div_adc_ch2", "ctr_adc_ch_err",
              "adc_ch_sel"):
        v[ram(n)] = bytes([rng.getrandbits(8)])
    v[0xFA6A] = bytes(rng.getrandbits(8) for _ in range(32))
    v.update({"R13": rng.getrandbits(16), "R14": rng.getrandbits(16), "R15": rng.getrandbits(16)})
    return v


TESTS = [Case("Set_lv_err_com_resp_imob", inputs, returns=SFRS, runs=200, max_instructions=400_000),
         Case("Reset_ADCIC_4da", inputs, returns=SFRS, preserves=("R13", "R14", "R15"), runs=300),
         Case("Reset_P3_4f0", inputs, returns=SFRS, runs=300),
         Case("Reset_CC10IC_514", inputs, returns=SFRS, runs=300)]
