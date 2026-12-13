#!/usr/bin/env python3
"""Generate the CAN database (DBC) of the firmware's bus messages.

The frame layouts are in FRAMES below; they follow asw/comm/comm_can1.c
(docs/firmware/can-bus.md describes them).  A signal that is a copy of a RAM
variable names it (a2l=<symbol>): its factor, offset and unit come from that
variable's ;@a2l MEASUREMENT conversion, so the DBC and the A2L agree.

The generator checks the frames against the built image: each CAN1 identifier,
DLC and direction against can1_obj_template, and the CAN2 identifiers against
can2_drv_desc / can2_msg_tab.  A frame that is not in the image, or an object
in the image that is not in FRAMES, stops it.

Usage: python3 tools/gen_dbc.py [--image build/out/opengk01.bin] [-o out.dbc]
       (tools/build.py calls generate() with the image and the link's symbol table)
"""
import argparse
import glob
import os
import sys
from fractions import Fraction

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen_a2l  # noqa: E402

REPO = os.path.dirname(HERE)
FW = os.path.join(REPO, "firmware")
FLASH_BASE = 0x80000
ECU = "OPENGK01"


class DBCError(Exception):
    pass


def S(name, start, length, a2l=None, factor=1, offset=0, unit="", signed=False,
      div=1, mux=None, comment="", recv=None):
    """A signal: Intel byte order, start bit counted from bit 0 of byte 0.

    a2l=<symbol>: factor/offset/unit from its measurement conversion.  div=n: the
    frame holds the variable times n (e.g. the engine speed x 4).
    mux='M' for the multiplexer, an integer for a multiplexed signal.
    """
    return dict(name=name, start=start, length=length, a2l=a2l, factor=Fraction(factor),
                offset=Fraction(offset), unit=unit, signed=signed, div=div, mux=mux,
                comment=comment, recv=recv)


def F(can_id, name, dlc, sender, receivers, signals=(), cycle=None, bus="CAN1", obj=None,
      comment=""):
    return dict(id=can_id, name=name, dlc=dlc, sender=sender, receivers=receivers,
                signals=list(signals), cycle=cycle, bus=bus, obj=obj, comment=comment)


TQ = "percent of the standard torque (320 x tq_stnd)"

FRAMES = [
    # ---- CAN1: sent by the ECU each 10 ms (CAN1_Periodic_Task) ----
    F(0x316, "EMS_Torque", 8, ECU, ["TCU", "TCS"], cycle=10, obj=13,
      comment="tx_torque_frame: the engine torques and speed", signals=[
          S("IgnitionOn", 0, 1),
          S("CrankError", 1, 1, comment="lv_cam_err bit 5"),
          S("TcsRequestPlausible", 2, 1, comment="the TCS torque requests are plausible"),
          S("LvPl2", 3, 1, comment="lv_pl bit 2"),
          S("TorqueInterventionState", 4, 2, comment="state_tq_intv (3: 3 or more)"),
          S("OutputFault", 6, 1, comment="state_out_fault bit 14"),
          S("MafError", 7, 1, comment="lv_cam_err bit 2 or 3"),
          S("TorqueIndicated", 8, 8, a2l="tqi_acor_can", comment="tqi_av, " + TQ),
          S("EngineSpeed", 16, 16, a2l="n_eng", div=4, comment="n_eng x 4; 0xFFFF: n_eng > 0x3FFF"),
          S("TorqueEms", 32, 8, a2l="tqi_can", comment="tqi_av_ems, " + TQ),
          S("TorqueFriction", 40, 8, a2l="tqfr_can", comment="-tq_loss, " + TQ),
          S("VehicleSpeed", 48, 8, a2l="vs", comment="0xFF: not valid"),
          S("RatioTqiBasMax", 56, 8, a2l="ratio_tqi_bas_max_stnd"),
      ]),
    F(0x329, "EMS_Status", 7, ECU, ["TCU", "TCS"], cycle=10, obj=12,
      comment="tx_status_frame. Byte 0 changes each 80 ms (only with the ignition on): "
              "11h, 40h/4Fh, 80h + OBD bits, C0h + tq_stnd", signals=[
          S("StatusMuxId", 6, 2, mux="M", comment="bits 6-7 of the multiplexed byte"),
          S("StatusMux0", 0, 6, mux=0, comment="always 11h"),
          S("StatusMux1", 0, 6, mux=1, comment="00h with a TCU (ABS bit 4), 0Fh without"),
          S("ObdLvPl11", 0, 1, mux=2, comment="lv_pl bit 11 (OBD variants only)"),
          S("ObdLvDc", 1, 1, mux=2, comment="lv_dc (also in bit 2)"),
          S("ObdLvDc2", 2, 1, mux=2, comment="lv_dc"),
          S("ObdFreezeFrameSource", 3, 3, mux=2, comment="obd_ff_src, if obd_sf bit 4"),
          S("TorqueStandard", 0, 6, mux=3, a2l="tq_stnd"),
          S("CoolantTemp", 8, 8, a2l="tco", comment="0xFF: not valid"),
          S("AltitudeFactor", 16, 8, a2l="maf_fac_alti_mmv"),
          S("LvPl12", 24, 1, comment="lv_pl bit 12"),
          S("MafDiagFlag", 25, 1, comment="lv_cdn_diag_maf_dif_ch_int bit 11"),
          S("ConfMilFmySam", 26, 6, comment="conf_mil_fmy_sam"),
          S("Throttle", 40, 8, a2l="tps_can", comment="20h closed .. F5h maximum; 0xFF: not valid"),
      ]),
    F(0x545, "EMS_Ambient", 4, ECU, ["TCU", "TCS"], cycle=10, obj=11,
      comment="tx_ambient_frame", signals=[
          S("BusOffOrObdFault", 1, 1, comment="ERR bit 5 or obd_sf bits 14-15"),
          S("ImmobilizerConfigured", 2, 1, comment="lv_conf_imob"),
          S("AmbientPressure", 3, 5, a2l="amp_can"),
          S("FuelConsumption", 8, 16, a2l="fco_word_1_"),
          S("BatteryVoltage", 24, 8, a2l="vb"),
      ]),
    F(0x2A0, "EMS_Obd", 8, ECU, ["TCU", "TCS"], cycle=10, obj=10,
      comment="tx_obd_frame: intake air temperature and the IUMPR counters", signals=[
          S("IntakeAirTemp", 16, 8, a2l="tia", comment="0xFF: not valid"),
          S("StateDcRbm", 24, 7, comment="state_dc_rbm"),
          S("CatDiagInhibited", 31, 1, comment="lv_cat_diag_inh_1 bit 14"),
          S("IumprIgnitionCycles", 32, 16, a2l="ctr_igk_cyc_rbm"),
          S("IumprGeneralDenominator", 48, 16, a2l="ctr_cdn_obd_rbm"),
      ]),
    # ---- CAN1: received ----
    F(0x43F, "TCU_1", 8, "TCU", [ECU], obj=0, comment="rx_tcu", signals=[
        S("Gear", 0, 3, comment="tar_gc, can_gear_tcu"),
        S("TcuFlag3", 3, 1, comment="to ASR bit 5"),
        S("TcuFlag4", 4, 1, comment="to ABS bit 6"),
        S("TcuFlag5", 5, 1, comment="to ABS bit 7"),
        S("CruiseSwitch", 6, 2, comment="swi_cc"),
        S("GearSelectorDisplay", 8, 4, comment="g_sel_disp"),
        S("TcuFault", 12, 2, comment="f_tcu"),
        S("TcuObd", 16, 4, comment="tcu_obd: OBD status of the TCU (DTC P0700)"),
        S("TcuFlag20", 20, 1, comment="to ABS bit 3"),
        S("TorqueRequest", 24, 8, a2l="tqi_tcu_can", comment="to tqi_gs_req, " + TQ),
        S("GearboxOilTemp", 32, 8, a2l="toil_gb", comment="0xFF: not valid"),
        S("TurbineSpeed", 40, 16, a2l="n_tur_conv", div=4, comment="n_tur_conv x 4; 0xFFFF: not valid"),
    ]),
    F(0x1F0, "ABS_1", 8, "ABS", [ECU], obj=1, comment="the wheel speeds", signals=[
        S("WheelSpeedFL", 0, 8, a2l="wheel_fl_tcs"),
        S("WheelSpeedFR", 8, 8, a2l="wheel_fr_tcs"),
        S("WheelSpeedRL", 16, 8, a2l="wheel_rl_tcs"),
        S("WheelSpeedRR", 24, 8, a2l="wheel_rr_tcs"),
    ]),
    F(0x153, "TCS_1", 8, "TCS", [ECU], obj=2, comment="rx_tcs: the ASR and MSR torque requests", signals=[
        S("AsrRequest", 0, 1),
        S("MsrRequest", 1, 1, comment="used only if lc_inh_msr = 0"),
        S("TcsFlag7", 7, 1, comment="to ABS bit 5"),
        S("TcsFlag8", 8, 1, comment="to ABS bit 12"),
        S("Wheel", 16, 8, a2l="wheel"),
        S("TorqueRequestAsr", 24, 8, a2l="tqi_tcs_can", comment="to tqi_asr_req, " + TQ),
        S("TorqueRequestMsr", 32, 8, a2l="tqi_msr_can", comment="to tqi_msr_req, " + TQ),
        S("TorqueRequestAsrSlow", 40, 8, a2l="tqi_slw_tcs_can", comment="to tqi_asr_slw_req, " + TQ),
    ]),
    # ---- CAN2 (the same bus): CCP and KWP, raw payload ----
    F(0x6A0, "CCP_CRO", 8, "Tester", [ECU], bus="CAN2", comment="CCP command (CRO)"),
    F(0x6A1, "CCP_DTO", 8, ECU, ["Tester"], bus="CAN2", comment="CCP response and events (DTO)"),
    F(0x6A2, "CCP_DAQ_1", 8, ECU, ["Tester"], bus="CAN2", comment="CCP DAQ lists 1-4 (crankshaft synchronous)"),
    F(0x6A3, "CCP_DAQ_2", 8, ECU, ["Tester"], bus="CAN2", comment="CCP DAQ list 30 (10 ms)"),
    F(0x6A4, "CCP_DAQ_3", 8, ECU, ["Tester"], bus="CAN2", comment="CCP DAQ list 31 (10 ms)"),
    F(0x7E0, "DIAG_Request_Phys", 8, "Tester", [ECU], bus="CAN2", comment="KWP on ISO 15765, physical request"),
    F(0x7DF, "DIAG_Request_Func", 8, "Tester", [ECU], bus="CAN2", comment="KWP on ISO 15765, functional request"),
    F(0x7E8, "DIAG_Response", 8, ECU, ["Tester"], bus="CAN2", comment="KWP on ISO 15765, response"),
]


# ---- the A2L conversions -------------------------------------------------------------------
def measurement_convs():
    """-> {symbol: (factor, offset, unit)} for every LINEAR-converted ;@a2l MEASUREMENT."""
    paths = sorted(glob.glob(os.path.join(FW, "**", "*.inc"), recursive=True) +
                   glob.glob(os.path.join(FW, "**", "*.a66"), recursive=True))
    paths = [p for p in paths if ";@a2l" in open(p, encoding="utf-8", errors="replace").read()]
    objects, standalone = gen_a2l.scan(paths)
    convs = gen_a2l.Convs()
    for toks, where in standalone:
        if toks[0] == "CONV":
            convs.add(toks[1:], where)
    out = {}
    for sym, kind, toks, where in objects:
        if kind != "MEASUREMENT":
            continue
        _, keys = gen_a2l.kv(toks)
        sp = convs.spec.get(keys.get("conv"))
        if sp and sp[0] == "LINEAR":
            out[sym.lower()] = (sp[1], sp[2], sp[3])
    return out


# ---- the image check -----------------------------------------------------------------------
def image_frames(img, symbols):
    """-> ({can1 object: (id, dlc, transmit)}, {can2 id: transmit}) from the built image."""
    sym = {k.lower(): v for k, v in symbols.items()}

    for name in ("can1_obj_template", "can2_drv_desc", "can2_msg_tab", "can2_obj_data"):
        if name not in sym:
            raise DBCError("no symbol %s in the link" % name)

    def at(name):
        if name not in sym:
            raise DBCError("no symbol %s in the link" % name)
        return sym[name] - FLASH_BASE

    def w(off):
        return img[off] | img[off + 1] << 8

    can1 = {}
    base = at("can1_obj_template")
    for k in range(15):
        e = img[base + 16 * k:base + 16 * k + 16]
        if e[0] != 0x95 or e[1] != 0x55:          # MSGVAL reset: the object is not used
            continue
        ident = e[2] << 3 | e[3] >> 5
        can1[k] = (ident, e[6] >> 4, bool(e[6] & 0x08))

    # the message counts as comm_can2_drv.c calculates them (CAN2_N_MSG)
    can2 = {}
    tab = at("can2_msg_tab")
    page = (sym["can2_drv_desc"] & ~0x3FFF) - FLASH_BASE    # the DPP1 page of the descriptors
    for m in range((at("can2_obj_data") - tab) // 12):
        e = tab + 12 * m
        desc = page + (w(e + 10) - 0x4000)                   # POF desc + 4000H: a near pointer via DPP1
        enc = w(desc)
        ident = (enc & 0x1FFF) << 3 | enc >> 13
        can2[ident] = img[e + 1] == 3
    return can1, can2


def check_against_image(img, symbols):
    can1, can2 = image_frames(img, symbols)
    errs = []
    want1 = {f["obj"]: f for f in FRAMES if f["bus"] == "CAN1"}
    for k, (ident, dlc, tx) in sorted(can1.items()):
        f = want1.pop(k, None)
        if f is None:
            errs.append("CAN1 object %d (%03Xh) is in the image but not in gen_dbc.FRAMES" % (k, ident))
        elif (f["id"], f["dlc"], f["sender"] == ECU) != (ident, dlc, tx):
            errs.append("CAN1 object %d: image %03Xh DLC %d %s, FRAMES %03Xh DLC %d %s" % (
                k, ident, dlc, "tx" if tx else "rx", f["id"], f["dlc"],
                "tx" if f["sender"] == ECU else "rx"))
    for k, f in want1.items():
        errs.append("CAN1 object %d (%s) is not in the image" % (k, f["name"]))
    want2 = {f["id"]: f["sender"] == ECU for f in FRAMES if f["bus"] == "CAN2"}
    if want2 != can2:
        errs.append("CAN2: image %s, FRAMES %s" % (
            sorted("%03Xh %s" % (i, "tx" if t else "rx") for i, t in can2.items()),
            sorted("%03Xh %s" % (i, "tx" if t else "rx") for i, t in want2.items())))
    if errs:
        raise DBCError("; ".join(errs))


# ---- writing ---------------------------------------------------------------------------------
def num(f):
    f = Fraction(f)
    if f.denominator == 1:
        return str(f.numerator)
    return repr(float(f))


def q(s):
    return '"%s"' % s.replace('"', "'")


def resolve(sig, convs):
    s = dict(sig)
    if s["a2l"]:
        c = convs.get(s["a2l"].lower())
        if c is None:
            raise DBCError("%s: %s has no LINEAR ;@a2l measurement conversion" % (s["name"], s["a2l"]))
        s["factor"], s["offset"], s["unit"] = c[0] / s["div"], c[1], c[2]
        src = "%s (A2L)" % s["a2l"]
        s["comment"] = src + (": " + s["comment"] if s["comment"] else "")
    return s


def check_layout(f):
    used = {}
    for s in f["signals"]:
        if s["start"] + s["length"] > 8 * f["dlc"]:
            raise DBCError("%s.%s does not fit in %d bytes" % (f["name"], s["name"], f["dlc"]))
        for b in range(s["start"], s["start"] + s["length"]):
            for other, mux in used.get(b, []):
                if mux is None or s["mux"] is None or mux == "M" or s["mux"] == "M" or mux == s["mux"]:
                    raise DBCError("%s: %s and %s overlap at bit %d" % (f["name"], other, s["name"], b))
            used.setdefault(b, []).append((s["name"], s["mux"]))


def text(convs):
    nodes = [ECU, "TCU", "TCS", "ABS", "Tester"]
    out = ['VERSION ""\n\n', "NS_ :\n", "\tCM_\n\tBA_DEF_\n\tBA_\n\tVAL_\n\tBA_DEF_DEF_\n\n",
           "BS_:\n\n", "BU_: %s\n\n" % " ".join(nodes)]
    comments = ['CM_ "OPENGK01 CAN database, generated by tools/gen_dbc.py from the firmware. '
                'CAN1 (powertrain) and CAN2 (CCP, KWP) share one bus at 500 kbit/s.";\n']
    attrs = []
    for f in sorted(FRAMES, key=lambda f: f["id"]):
        check_layout(f)
        out.append("BO_ %d %s: %d %s\n" % (f["id"], f["name"], f["dlc"], f["sender"]))
        for sig in f["signals"]:
            s = resolve(sig, convs)
            raw_lo, raw_hi = ((-(1 << (s["length"] - 1)), (1 << (s["length"] - 1)) - 1) if s["signed"]
                              else (0, (1 << s["length"]) - 1))
            a, b = s["factor"] * raw_lo + s["offset"], s["factor"] * raw_hi + s["offset"]
            mux = "" if s["mux"] is None else (" M" if s["mux"] == "M" else " m%d" % s["mux"])
            out.append(" SG_ %s%s : %d|%d@1%s (%s,%s) [%s|%s] %s %s\n" % (
                s["name"], mux, s["start"], s["length"], "-" if s["signed"] else "+",
                num(s["factor"]), num(s["offset"]), num(min(a, b)), num(max(a, b)), q(s["unit"]),
                ",".join(s["recv"] or f["receivers"])))
            if s["comment"]:
                comments.append("CM_ SG_ %d %s %s;\n" % (f["id"], s["name"], q(s["comment"])))
        out.append("\n")
        if f["comment"]:
            comments.append("CM_ BO_ %d %s;\n" % (f["id"], q(f["comment"])))
        if f["cycle"]:
            attrs.append('BA_ "GenMsgCycleTime" BO_ %d %d;\n' % (f["id"], f["cycle"]))
    out += ["\n"] + comments
    out += ['BA_DEF_ BO_ "GenMsgCycleTime" INT 0 65535;\n', 'BA_DEF_ "BusType" STRING ;\n',
            'BA_DEF_DEF_ "GenMsgCycleTime" 0;\n', 'BA_DEF_DEF_ "BusType" "";\n',
            'BA_ "BusType" "CAN";\n'] + attrs
    return "".join(out)


def generate(output, img=None, symbols=None):
    """Write the DBC; with the image and the link's symbols, check the frames against it first."""
    if img is not None:
        check_against_image(img, symbols)
    data = text(measurement_convs())
    with open(output, "w", encoding="utf-8", newline="\n") as f:
        f.write(data)
    return {"messages": len(FRAMES), "signals": sum(len(f["signals"]) for f in FRAMES)}


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("-o", "--output", default=os.path.join(REPO, "build", "out", "opengk01.dbc"))
    args = ap.parse_args()
    try:
        st = generate(args.output)
    except (DBCError, gen_a2l.A2LError) as e:
        sys.exit("DBC FAILED: %s" % e)
    print("dbc   %s: %d messages, %d signals (not checked against an image: use tools/build.py)"
          % (os.path.relpath(args.output, os.getcwd()), st["messages"], st["signals"]))


if __name__ == "__main__":
    main()
