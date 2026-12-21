# IMU / tilt module for esp32bt-bridge: design, wiring, and upstream reuse

> Part of the hardware research set. Start with [SUMMARY.md](SUMMARY.md). Written 2026-12-21.

## 1. What was added

| Path | What it is |
|---|---|
| `Firmware/BlueSMiRF-v2/src/Imu/ImuTypes.h` | Shared types (`Attitude`, `InertialSample`, `ImuType`), little-endian helpers. NED angle convention. |
| `Firmware/BlueSMiRF-v2/src/Imu/ImuParsers.h` | Byte-at-a-time parsers: **Hipnuc HI91** (CH040/CH0X0/HI14, CRC-16/XMODEM), **WitMotion 0x55** (WT901C/HWT901B/HWT905/WTGAHRS), **BNO08x UART-RVC**. |
| `Firmware/BlueSMiRF-v2/src/Imu/St6AxisImu.h` | I2C driver for **ST ISM330DHCX / ASM330LHH(X) / LSM6DSV16X** (WHO_AM_I autodetect, 104/120 Hz, ±4 g, ±250 dps). |
| `Firmware/BlueSMiRF-v2/src/Imu/TiltMath.h` | Complementary roll/pitch filter with gyro-bias tracking, 6-position accel calibration, sensor-mounting map, pole-tip NED offset, WGS84 offset application, `solveTilt()`. |
| `Firmware/BlueSMiRF-v2/src/Imu/NmeaTilt.h` | Rewrites lat/lon/alt in **GGA, GNS, RMC, GLL** (same sentence set and field indices as RTK Everywhere `Tilt.ino`), recomputes the checksum, preserves the receiver's precision; plus a streaming filter that passes RTCM/binary bytes through untouched. |
| `Firmware/BlueSMiRF-v2/src/Imu/ImuService.h` | ESP32 runtime: owns UART2 or I2C, FreeRTOS reader task, spinlock-protected latest attitude (same pattern as upstream `tiltPositionGet()`), NMEA splice hook. |
| `Firmware/BlueSMiRF-v2/Imu.ino` | Thin glue: `imuBegin()`, `imuTiltDeg()`, `imuIsLevel()`, `imuFramesDecoded()`, `imuNmeaSetSink()`, `imuNmeaFeed()`. Everything is behind `COMPILE_IMU`; without it `imuBegin()` is an empty function. |
| `Firmware/BlueSMiRF-v2/BlueSMiRF-v2.ino` | One added line at the end of `setup()`: `imuBegin();` |
| `tools/imu_host_test/` | Host unit tests (parsers incl. the CEVA datasheet example frame, CRC check value, pole geometry, filter convergence, NMEA splice/checksums, byte-transparent streaming). `tools/imu_host_test/run.sh` |
| `.github/workflows/imu-module.yml` | Runs the host tests and builds the firmware with `build.sh` for each `IMU_TYPE` (1-4). The default IMU-off build is already covered by `build-firmware.yml`. |
| `build.sh` | New optional `EXTRA_CPPFLAGS` environment variable, appended to the compiler defines. |

The headers are header-only and free of Arduino dependencies except `St6AxisImu.h` and `ImuService.h` (both `#ifdef ARDUINO`). Nothing changes in the default build: with `COMPILE_IMU` undefined the firmware has the same feature set as before (only the empty `imuBegin()` is added).

## 2. Building with the IMU

Use the repo builder (`build.sh`, pinned core 2.0.11, settings from `Firmware/BlueSMiRF-v2/build.conf`):

```bash
EXTRA_CPPFLAGS="-DCOMPILE_IMU -DIMU_TYPE=1 -DIMU_UART_RX=16 -DIMU_UART_TX=17 -DIMU_POLE_LENGTH_M=1.8" ./build.sh
EXTRA_CPPFLAGS="-DCOMPILE_IMU -DIMU_TYPE=3" make      # same, through the Makefile
```

`IMU_TYPE`: 1 Hipnuc, 2 WitMotion, 3 ST 6-axis (I2C), 4 BNO08x UART-RVC. Pins default to an ESP32 DevKit (UART2 16/17, I2C 21/22).

Local results on 2026-12-21 (`./build.sh BlueSMiRF-v2`, 3,932,160-byte app partition):

| Core | IMU off | Hipnuc | WitMotion | ST 6-axis | BNO08x RVC |
|---|---|---|---|---|---|
| 2.0.11 (pinned) | 1,711,681 B | 1,735,389 B | 1,735,613 B | 1,740,213 B | 1,735,393 B |
| 2.0.17 (CI check) | 1,759,369 B | - | - | 1,787,477 B | - |

No compiler warnings come from the new code (also checked with `--warnings all`).

### Pins on a stock BlueSMiRF v2

The BlueSMiRF only breaks out TX/RX/CTS/RTS (`Begin.ino`: CTS = GPIO19, RTS = GPIO22). With flow control disabled, CTS/RTS can be repurposed as the IMU UART (`-DIMU_UART_RX=19 -DIMU_UART_TX=22`); `beginBoard()` sets RTS as a GPIO output, but `updateRTS()` only writes it when `settings.flowControl` is true, and `imuBegin()` runs last in `setup()` so UART2 takes the pins over. Check the BlueSMiRF schematic (level shifters on those lines) before doing this. On an ESP32 DevKit or the RTK Postcard-style ESP32-PICO board, use free GPIOs instead.

## 3. What the module does today, and what it does not

* **Works now:** reading attitude from the three UART AHRS families and the ST raw IMUs; electronic bubble (`imuIsLevel()`, `imuTiltDeg()`); vertical pole reduction that is exact at any tilt (`L·cos(tilt)`, which needs no heading); full horizontal compensation **when a trusted heading is supplied** (`ImuService::setHeading()`), e.g. from a dual-antenna UM982/LG580P or GNSS course.
* **Not done:** GNSS-aided heading ("rock the pole" initialisation) for a single-antenna rover. That is the core of what the IM19 and UM981S do in silicon; a DIY version needs an EKF fusing GNSS velocity with the IMU and is a project of its own. Until then use E-bubble mode or buy an IM19/UM981S (see SUMMARY).
* **Not wired by default:** the NMEA splice into the UART -> Bluetooth path. The bridge stays byte-transparent unless you add the hook (section 4), because a separate effort is currently changing `Tasks.ino`.
* **Verify on hardware:** axis signs per sensor (`ImuMounting`), LSM6DSV16X bit fields marked "verify" in `St6AxisImu.h`, WitMotion baud switch.

## 4. Hooking the NMEA splice into the bridge (when ready)

In `Tasks.ino`, `serialReadStandardMode()` copies each UART byte into `serialReceiveBuffer`. To splice (sketch only: the real hook must respect the buffer free-space and RTS logic already in that function):

```cpp
// once, e.g. in imuBegin() or setup():
imuNmeaSetSink([](const uint8_t *data, size_t length) {
    for (size_t i = 0; i < length; i++)
        { serialReceiveBuffer[serialRxHead] = data[i]; serialRxHead = (serialRxHead + 1) % settings.serialReceiveBufferSize; }
});
// in serialReadStandardMode(), instead of storing `incoming` directly:
imuNmeaFeed(incoming);
```

The streaming filter only holds bytes that start with `$` and are printable, up to 128 bytes; RTCM (0xD3...), Unicore binary and command replies pass through immediately. Sentences longer than 120 characters are passed through unmodified.

## 5. How this reuses the SparkFun upstreams

| Upstream | What we reuse / mirror | Where |
|---|---|---|
| **RTK Everywhere** `Tilt.ino` (IM19) | Same architecture: GNSS NMEA is intercepted on the ESP32 and lat/lon/alt are spliced into GGA/GNS/RMC/GLL so the data collector needs no tilt support; spinlock copy between the IMU owner and the GNSS task; `outputTipAltitude` semantics (tip height vs ARP-as-if-plumb). | `NmeaTilt.h`, `ImuService.h`, `TiltConfig::outputTipAltitude` |
| **RTK Everywhere** `GNSS_UM980.ino`, `GNSS_LG290P.ino`, `GNSS_ZED.ino` + `SparkFun_Unicore_GNSS_Arduino_Library`, `SparkFun_LG290P_GNSS_Arduino_Library` | Not vendored. The bridge stays protocol-agnostic and the GNSS is configured once (commands in [GNSS_COMPARISON.md](GNSS_COMPARISON.md) section 3). If the project later grows into a full rover firmware, move to RTK Everywhere itself (it already supports UM980, LG290P, ZED-X20P, mosaic-X5) rather than porting those drivers into the BlueSMiRF code base. | docs |
| **SparkFun_IM19_IMU_Arduino_Library** | Recommended path for real tilt. Not added as a dependency here (it would add a library install to every CI workflow); `ImuType` reserves room for an `Im19` adapter that wraps `IM19::begin()/update()/getNaviLatitude()...` and the `AT+` setup sequence from `beginTilt()` (listed in [IMU_COMPARISON.md](IMU_COMPARISON.md) section 2). | future |
| **SparkFun_RTK_LoRa_Firmware** (STM32WL55, Torch / Facet FP) | Correction radio: RTCM over LoRa between two units running the same firmware, data on UART (`AT+DPRT`, `AT+SAVE`, `AT+ATTR`). It runs on the radio MCU, not the ESP32; for this project it only matters if Robert uses Torch/Facet FP radios or an STM32WL board. Off-the-shelf alternatives are in [BOM.md](BOM.md) section 9. | docs |
| **SparkFun_RTK_Firmware** (legacy, ZED-F9P products) | Nothing new needed: its tilt support does not exist; the F9P has no E6. | n/a |

## 6. Testing

```bash
tools/imu_host_test/run.sh          # needs g++ or clang++ (CXX=... to override)
```

Output on 2026-12-21: `All IMU host tests passed`.
