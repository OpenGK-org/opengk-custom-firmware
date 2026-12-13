# How the firmware works

Explanations module by module. Each article answers one question a
reader comes with ("how is a KWP request dispatched?", "how do I add a CAN
message?") and covers the 3–6 module directories involved.

Doubts and suspected misnamings found while writing them go to
[findings.md](findings.md), not into the code directly.

| section | article | status |
|---|---|---|
| orientation | [architecture.md](architecture.md): reset to application, scheduler, interrupts | written |
| foundations | [maps-and-runtime.md](maps-and-runtime.md): calibration access, axes, interpolation, A2L layout | written |
| | `nvm-and-adaptations.md` | planned |
| engine position, sensors | `crank-cam-sync.md`, `air-path-and-load.md`, `ivvt.md` | planned |
| combustion | `fuel-injection.md`, `lambda-control.md`, `ignition-and-knock.md`, `torque-structure.md`, `idle-speed.md` | planned |
| emissions, OBD monitors | `evap-purge.md`, `catalyst-monitor.md`, `misfire-detection.md`, `dtc-manager.md` | planned |
| communication | [kwp-dispatcher.md](kwp-dispatcher.md) | written |
| | `kwp-transports.md`, `obd-services.md`, `can-bus.md`, `ccp.md` | planned |
| body, vehicle | `immobilizer.md`, `thermal.md`, `vehicle-inputs.md` | planned |
| bootloader | `bootloader.md` | planned |
| custom additions | `../airflow.md`, `../boost-estimate.md`, compressed KWP transfers | to move here |
