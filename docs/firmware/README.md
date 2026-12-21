# How the firmware works

These articles describe the firmware, one subject at a time.
Each article gives the answer to one question.
Examples: "How does the firmware send a KWP request to a service?" and "How do I add a CAN message?".
Each article covers 3 to 6 module directories.

The articles use ASD-STE100 Simplified Technical English.

While we write an article, we examine the code.
The open findings (possible errors, open questions, decisions for the owner) are in [findings.md](findings.md).
We do not change the code before we record the problem there.

| section | article | status |
|---|---|---|
| orientation | [architecture.md](architecture.md): from reset to the application, scheduler, interrupts | written |
| | [io-map.md](io-map.md): the pins, drivers and connector pins: used and free, for your own devices | written |
| foundations | [maps-and-runtime.md](maps-and-runtime.md): calibration access, axes, interpolation, A2L layout | written |
| | [nvm-and-adaptations.md](nvm-and-adaptations.md): the NVM in the flash, power-down write, the data of each module | written |
| engine position, sensors | [crank-cam-sync.md](crank-cam-sync.md): the 60−2 wheel, synchronisation, speed, limp-home | written |
| | [air-path-and-load.md](air-path-and-load.md): MAF, manifold model, load, throttle, engine states | written |
| | [ivvt.md](ivvt.md): the intake cam phaser: states, set point, position, OCV, diagnosis | written |
| combustion | [fuel-injection.md](fuel-injection.md): base time, corrections, wall film, outputs, cut-off | written |
| | [lambda-control.md](lambda-control.md): front sensor, closed loop, adaptation, heaters, diagnosis | written |
| | [ignition-and-knock.md](ignition-and-knock.md): angle chain, coils, knock windows and retard | written |
| | [torque-structure.md](torque-structure.md): requests, interventions, set point, air and ignition paths | written |
| | [idle-speed.md](idle-speed.md): set point, torque-based controller, idle actuator, adaptation | written |
| emissions, OBD monitors | [evap-purge.md](evap-purge.md): canister purge and leak diagnosis | written |
| | [catalyst-monitor.md](catalyst-monitor.md): catalyst heating, temperature model, efficiency monitor | written |
| | [misfire-detection.md](misfire-detection.md): roughness, threshold, misfire rate | written |
| | [dtc-manager.md](dtc-manager.md): descriptors, records, debounce, fault memory, readiness, MIL | written |
| communication | [kwp-dispatcher.md](kwp-dispatcher.md) | written |
| | [kwp-transports.md](kwp-transports.md): K-Line (ISO 14230) and CAN (ISO 15765) | written |
| | [can-bus.md](can-bus.md): CAN1 and CAN2, the messages, how to add a message | written |
| | [ccp.md](ccp.md): commands, security, memory access, DAQ, calibration pages | written |
| | [obd-services.md](obd-services.md): OBD modes 01–09, the KWP fault memory services | written |
| body, vehicle | [immobilizer.md](immobilizer.md): SMARTRA authentication, states and key data, key learning, limp-home code, KWP routines | written |
| | [virginization.md](virginization.md): make a used ECU virgin: the vehicle data, the reset methods, the immobiliser off | written |
| | [thermal.md](thermal.md): coolant, thermostat, oil, fan, A/C, fuel pump | written |
| | [vehicle-inputs.md](vehicle-inputs.md): vehicle speed, gear, wheel speeds, VIN, ambient temperature | written |
| bootloader | [bootloader.md](bootloader.md): start-up, security, programming, flash protection, memory services | written |
| | [cstart.md](cstart.md): the reset code, its self-tests and RAM tests, the start-up magic words (`A55Ah C956h` shortcut, header, signature) | written |
| custom additions | [custom-airflow.md](custom-airflow.md): MAF range to 2048 kg/h | written |
| | [custom-boost-estimate.md](custom-boost-estimate.md): boost estimate | written |
| | compressed KWP transfers, fast K-Line: see the top-level [README](../../README.md#k-line-performance) | in the README |
