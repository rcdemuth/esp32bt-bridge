# Changelog

Repo-level changes for esp32bt-bridge. Upstream SparkFun firmware history is in `Firmware/changelog.md`.

## 2026-12-21: Hardware research and optional IMU / tilt module

- `docs/hardware/`: IMU, GNSS (Galileo E6/HAS), IMU-integrated GNSS boards, WitMotion, BOM with cost estimates, IMU driver guide, and `SUMMARY.md`.
- `Firmware/BlueSMiRF-v2/src/Imu/` + `Imu.ino`: header-only Hipnuc HI91, WitMotion 0x55 and BNO08x UART-RVC parsers, an ST ISM330DHCX / ASM330LHH(X) / LSM6DSV16X I2C driver, tilt filter and pole-tip math, and a GGA/GNS/RMC/GLL tilt splice modelled on RTK Everywhere `Tilt.ino`. Compiled only with `-DCOMPILE_IMU`; `setup()` gains one `imuBegin()` call, which is empty by default.
- `build.sh`: optional `EXTRA_CPPFLAGS` environment variable.
- `tools/imu_host_test/` host unit tests and the `IMU module` workflow.

## 2026-12-21: Build fixes, upstream sync, Codespaces

### Firmware bug fixes (`Firmware/BlueSMiRF-v2`)
- **BLE mode took over the CONNECT LED (GPIO13).** `BleSerial::begin()` in ESP32_BleSerial v2 defaults `led_pin` to 13
  and drives it on connect/disconnect, fighting the LED task. Now passes `-1` to disable the library's LED handling.
- **BLE `disconnect()` did nothing** after the BleSerial v2 port, so `bluetoothStop()` could not drop a BLE client.
  It now disconnects through the `BleSerialServer` singleton's `BLEServer`.
- **Wrong escape character replayed on the Bluetooth link.** When a partial remote escape sequence (`+`) turned out to
  be data, `btReadTask()` re-inserted the local serial escape character (`$`), corrupting the stream. It now replays
  `btEscapeCharacter`.
- **Partial frames were written to the radio with no link.** `btWriteTask()` checked `BT_CONNECTED` for full 512-byte
  frames but not for the partial-frame flush. Both paths now check.
- **Duplicated "-BLE" in broadcast names.** Paired and connected names were built as
  `<name>-BLE` + `-BLE` + `-Paired`. They are now `<broadcastName>-Paired` / `-Connected`.
- **Null pointer on an invalid stored `btType`.** `bluetoothBegin()` logged "Unknown Bluetooth setting" and then
  dereferenced the null `bluetoothSerial`. It now returns.
- Broadcast-name buffers are sized for nickname plus suffix, which removes the `-Wformat-truncation` errors under
  `--warnings all`.
- Dependency header in `BlueSMiRF-v2.ino` now matches what is actually built (it listed core 2.0.17 and BleSerial 1.0.4).

### Build / CI fixes
- Firmware was built without `FlashSize=8M`. The 8MB partition table (app1 at 0x3D0000) was stamped into a 4MB image
  header, which breaks OTA into the second slot. `upload.maximum_size` was 3MB instead of the 3.9MB (0x3C0000) app
  partition.
- The custom partition table was installed by copying into the arduino-esp32 core directory, with a hard-coded core
  path. It is now passed in through the build path without touching the core.
- Removed `compile-release.yaml` and `compile-to-root.yaml`. They were invalid YAML fragments with no `on:` trigger
  and showed as broken workflows on every push. Removed `simple-compile.yaml`, which installed the latest (3.x)
  core with no libraries and compiled every sketch, so it could not pass.
- `release-firmware.yml` now builds through `build.sh`, so releases get the correct flash size, partitions and
  merged image.
- Added `ArduinoJson@7.4.2` as a pinned dependency (it was floating). esptool's `pyserial` requirement is
  handled automatically.

### Upstream sync (details and commit hashes in `docs/UPSTREAMS.md`)
- SparkFun_BlueSMiRF-v2 `main` @ `d04a9b8` (no tags upstream). Firmware was already at upstream v1.1 plus local
  changes. Imported `Firmware/changelog.md` and the missing `Hardware/PTH` and `Hardware/SMD` KiCad sources and
  production files.
- Reviewed SparkFun_RTK_Everywhere_Firmware v3.5, SparkFun_RTK_Firmware v4.4 and SparkFun_RTK_LoRa_Firmware v3.0.4.
  Library pins were aligned with RTK Everywhere v3.5 (JC_Button 2.1.2, ESP32-OTA-Pull 1.0.0, ArduinoJson 7.4.2).
  Core stays at 2.0.11, matching BlueSMiRF-v2 CI. RTK Everywhere's core 3.0.7 would need a port of the 2.x
  BluetoothSerial code.

### Developer experience
- `build.sh`: one command for all targets (`./build.sh`, `./build.sh all`, `./build.sh <target>`, `./build.sh web`).
  It writes the app `.bin`, a merged `_FULL.bin` to flash at 0x0, the support images and SHA256 sums to
  `build/<target>/`. Per-target settings are in `Firmware/<target>/build.conf`.
- `Makefile` wrapper (`make`, `make all-targets`, `make flash PORT=...`).
- `.devcontainer/` for GitHub Codespaces. It provides arduino-cli, Python/pyserial and Node 22, and installs the
  pinned core and libraries on create.
- New `Build Firmware` workflow. It builds all targets on core 2.0.11, compile-checks core 2.0.17 and builds the
  web app, and uploads the binaries as artifacts.
- Committed `package-lock.json` for reproducible web app builds.
