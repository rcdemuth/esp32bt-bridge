# Optional IMU / tilt module

Header-only drivers and math for survey-pole tilt support. Compiled into the firmware only when
`COMPILE_IMU` is defined (see `../../Imu.ino`). Design notes, wiring, upstream reuse and test
instructions: [docs/hardware/IMU_DRIVER.md](../../../../docs/hardware/IMU_DRIVER.md).
Sensor selection: [docs/hardware/IMU_COMPARISON.md](../../../../docs/hardware/IMU_COMPARISON.md).

| File | Purpose |
|---|---|
| `ImuTypes.h` | Common types, NED convention, LE helpers |
| `ImuParsers.h` | Hipnuc HI91, WitMotion 0x55, BNO08x UART-RVC parsers |
| `St6AxisImu.h` | ST ISM330DHCX / ASM330LHH(X) / LSM6DSV16X I2C driver (Arduino) |
| `TiltMath.h` | Filter, calibration, mounting, pole-tip offset |
| `NmeaTilt.h` | GGA/GNS/RMC/GLL splice + byte-transparent stream filter |
| `ImuService.h` | ESP32 task, locking, NMEA hook (Arduino) |
| `ImuModule.h` | Include-all (portable parts) |
