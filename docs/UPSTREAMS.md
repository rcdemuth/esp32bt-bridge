# Upstream sources

This repo (esp32bt-bridge) is one piece of a DIY GNSS tool builder that builds on the SparkFun RTK ecosystem.
It holds several build targets (the BlueSMiRF-v2 bridge firmware, ESP32 test sketches, the React companion app)
plus hardware design files. Each part comes from, or is checked against, a specific SparkFun upstream.
This file records that mapping and the exact upstream point each part was last synced to.

Last sync: **2026-12-21** (branch `fix/build-upstream-sync-codespaces`).

## Mapping

| Part of this repo | Upstream repo | Synced to | Relationship |
|---|---|---|---|
| `Firmware/BlueSMiRF-v2/` (bridge firmware, except the items below) | [sparkfun/SparkFun_BlueSMiRF-v2](https://github.com/sparkfun/SparkFun_BlueSMiRF-v2) | `main` @ `d04a9b88b5efce55268d316aff8e03709c43f3ba` (2026-11-06). The repo publishes no tags or releases; last firmware change upstream is `061a11f` "Update ATX command" (firmware v1.1) | Direct fork. Identical to upstream except the local changes listed below |
| `Firmware/BlueSMiRF-v2/src/BluetoothSerial/` | SparkFun-modified copy of the arduino-esp32 **v2.0.11** `BluetoothSerial` library. Lineage: [SparkFun_RTK_Firmware](https://github.com/sparkfun/SparkFun_RTK_Firmware) → [SparkFun_RTK_Everywhere_Firmware](https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware) (`ad4dc399` "Update Bluetooth library to v2.0.11") → BlueSMiRF-v2 | Byte-identical to BlueSMiRF-v2 `d04a9b8` (BlueSMiRF adds connect-timeout and TX/RX buffer changes) | Kept at the 2.0.x version on purpose. RTK Everywhere v3.5 carries a core 3.x rewrite of this library (about 1,600 lines different) that does not build on core 2.0.x |
| `Firmware/BlueSMiRF-v2/bluetoothSelect.h` (`BTSerialInterface` SPP/BLE abstraction) | Pattern from SparkFun_RTK_Firmware `Firmware/RTK_Surveyor/bluetoothSelect.h`, extended in BlueSMiRF-v2 | RTK_Firmware **v4.4** (`4806c2f`) checked; BlueSMiRF-v2 `d04a9b8` is the base | BlueSMiRF's version is a superset (connect, discover, ...). Locally ported to the ESP32_BleSerial v2 API |
| `Firmware/Buttons/`, `Firmware/HardwareTest/`, `Firmware/SerialToSerialBT/` (test targets) | SparkFun_BlueSMiRF-v2 | `d04a9b8` | Identical |
| `Firmware/BlueSMiRF_Partitions.csv` | SparkFun_BlueSMiRF-v2 | `d04a9b8` | Identical. Used through `Firmware/BlueSMiRF-v2/build.conf` |
| `Firmware/changelog.md` | SparkFun_BlueSMiRF-v2 | `d04a9b8` | Imported, upstream firmware changelog |
| `Hardware/` (JST, PTH, SMD KiCad and production files) | SparkFun_BlueSMiRF-v2 | `d04a9b8` (hardware last changed upstream `6a4706d`, 2025-12-09) | Missing PTH/SMD sources and production files were imported. Existing files were already identical |
| `public/assets/` (3D models, board files used by the web app) | SparkFun_BlueSMiRF-v2 `docs/assets/` | Not re-synced (no upstream changes needed for the app) | Copied for the companion app |
| `src/`, `index.html`, `vite.config.ts`, `package.json` (React companion app / emulator) | None (original to this repo) | n/a | Emulates the BlueSMiRF-v2 AT command set |
| Toolchain: arduino-esp32 core | BlueSMiRF-v2 CI (`compile-bluesmirf.yml`) pins **2.0.11** | 2.0.11 (CI also compile-checks 2.0.17) | RTK Everywhere v3.5 uses core **3.0.7**, but this firmware (2.0.x BluetoothSerial, `esp_spp`/`esp_bt_gap` APIs) has not been ported to 3.x |
| Library: JC_Button | BlueSMiRF-v2 and RTK Everywhere v3.5 (`Firmware/Dockerfile`) | 2.1.2 | Same pin in both upstreams |
| Library: ESP32-OTA-Pull (+ ArduinoJson) | BlueSMiRF-v2 and RTK Everywhere v3.5 | 1.0.0 (+ ArduinoJson 7.4.2, as pinned in RTK Everywhere v3.5) | ArduinoJson was previously unpinned |
| Library: ESP32_BleSerial | Upstream BlueSMiRF uses 1.0.4. RTK Everywhere v3.5 uses SparkFun's fork for core 3.x | **2.0.1** (local choice) | Local customization (BleSerial v2 API). See "Local changes" |
| (reference only) [sparkfun/SparkFun_RTK_LoRa_Firmware](https://github.com/sparkfun/SparkFun_RTK_LoRa_Firmware) | STM32WL55 LoRa radio firmware for Facet FP / Torch | **v3.0.4** (`346dc08`) reviewed | No code in this repo comes from it, so nothing was synced. It is an STM32CubeIDE project, not an ESP32/Arduino target. If the builder adds a LoRa target, vendor it as its own `Firmware/<target>` with its own toolchain |
| `Firmware/BlueSMiRF-v2/src/Imu/`, `Imu.ino` (optional IMU / tilt module, off unless `COMPILE_IMU`) | None (original to this repo). The NMEA tilt splice mirrors RTK Everywhere v3.5 `Tilt.ino` (`nmeaApplyCompensation()` / `applyCompensationCommon()`, same GGA/GNS/RMC/GLL field indices and `outputTipAltitude` behaviour) | Checked against RTK Everywhere `main` on 2026-12-21 | No upstream code copied. See `docs/hardware/IMU_DRIVER.md` |
| (reference only) SparkFun_RTK_Everywhere_Firmware | Full RTK ESP32 firmware | **v3.5** (`3a1bb8dd`) reviewed | Used as the reference for library pins and the Docker/arduino-cli build approach. No RTK Everywhere source files are vendored here |

## Local changes kept on top of upstream (BlueSMiRF-v2)

* ESP32_BleSerial v2 port: polled BLE connect/disconnect (`bluetoothUpdate()`), classic-BT security setup only in SPP mode
  (Robert, 2026-10-18).
* Bug fixes from 2026-12-21, listed in `/CHANGELOG.md`.
* Build: one multi-target `build.sh` with per-target `build.conf`, plus a devcontainer and the `Build Firmware` workflow.

## How to re-sync

This repo was imported without shared git history, but the paths match upstream. Carry changes over as a patch:

```bash
git clone https://github.com/sparkfun/SparkFun_BlueSMiRF-v2 /tmp/bluesmirf
git -C /tmp/bluesmirf diff d04a9b88b5efce55268d316aff8e03709c43f3ba origin/main -- Firmware Hardware > /tmp/upstream.patch
git apply --3way /tmp/upstream.patch        # run in this repo; resolve any conflicts, keeping the local changes above
./build.sh all
```

Then update the "Synced to" column and the date at the top of this file.
