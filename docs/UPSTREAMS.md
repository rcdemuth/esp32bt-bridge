# Upstreams

Where each part of esp32bt-bridge comes from, at which version, and what was changed locally.
Checked 2026-12-22.

## Firmware source

| Part (path) | Source | Version | Local changes |
|---|---|---|---|
| Bridge firmware (`Firmware/BlueSMiRF-v2/*.ino`, `settings.h`) | [sparkfun/SparkFun_BlueSMiRF-v2](https://github.com/sparkfun/SparkFun_BlueSMiRF-v2) `Firmware/BlueSMiRF-v2` | main `d04a9b88b5efce55268d316aff8e03709c43f3ba` (2026-11-06); firmware last changed in `21329b716bf7cf05acca52f890d63939239e0961` (2026-09-22, firmware v1.1). No tags upstream. | Bluetooth layer rewritten (`Bluetooth.ino`, `bluetoothSelect.h`), board table, settings layout 2 with v1 migration, new AT settings/commands, OTA source, bug fixes. See [CHANGELOG.md](../CHANGELOG.md). |
| SPP library (`src/BluetoothSerial/`) | [sparkfun/SparkFun_RTK_Everywhere_Firmware](https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware) `Firmware/RTK_Everywhere/src/BluetoothSerial` | tag **v3.5** = `3a1bb8dd2f9cde4a4d5f8d1e21c23a816d7006c8` (2026-12-07); the folder last changed in `f8ab8de27f5a80598fa6a7cc64af2d4fc92cecdb` (2026-12-01) | Patches listed in the header of `BluetoothSerial.cpp` and in [BLUETOOTH.md](BLUETOOTH.md#classic-bluetooth-spp-rtk-everywheres-bluetoothserial); compiled only where Classic Bluetooth exists and Bluedroid is in the image. RTK Everywhere's copy is itself arduino-esp32 3.0.7's `libraries/BluetoothSerial` plus SparkFun's changes. |
| Bluetooth mode handling (`Bluetooth.ino`, `bluetoothSelect.h`) | RTK Everywhere v3.5 `Bluetooth.ino`, `bluetoothSelect.h` (same tag) | v3.5 | Pattern followed: `BTSerialInterface` with SPP and BLE implementations, `BTLESerial` deriving from `BleBufferedSerial` with `led_pin` -1 and the library's default settings, SPP + BLE dual mode, BLE read priority, write to all links, polled `bluetoothUpdate()`, reboot on mode change. Not taken: BLE command service, battery service, Apple accessory mode, SDP, the `sed` patch RTK Everywhere applies to the installed ESP32_BleSerial (see BLUETOOTH.md). |
| BLE on NimBLE adapter (`bluetoothNimble.h/.cpp`, `bluetoothInterface.h`) | Written for this repo: adapts the BLE Serial - NUS library below to `BTSerialInterface`. No BLE protocol code. | | |
| Pinned GitHub root CAs (`certs/github-roots.pem`, generated `src/Ota/GithubRoots.h`) | Mozilla root store via certifi 2026.11.20; chains checked with openssl 2026-12-22 | | `tools/github_roots.py` builds the PEM from certifi and generates the header; `tools/check_github_certs.py` (weekly workflow) keeps them current |
| Firmware update (`src/Ota/OtaGithub.h`) | Written for this repo. Manifest format of [mikalhart/ESP32-OTA-Pull](https://github.com/mikalhart/ESP32-OTA-Pull) (used by SparkFun BlueSMiRF v1.1, v1.0.0) | | ESP32-OTA-Pull (1.0.0 through the latest 1.0.2) does not follow HTTP redirects, so it cannot download GitHub release assets, and compares versions as strings. No longer a dependency. |
| Board table (`src/BridgeCore/BoardTable.h`) | Pins from SparkFun BlueSMiRF v2 firmware/schematic and Espressif dev kit user guides | | Sources per pin: [BOARDS.md](BOARDS.md) |

## Toolchain and libraries

All pinned in [`build.sh`](../build.sh) (CI and Codespaces use the same script).

| Item | Version | Why this version |
|---|---|---|
| arduino-esp32 core | **3.0.7** (ESP-IDF release/v5.1 `632e0c2a9f`, esp32-arduino-libs `idf-release_v5.1-632e0c2a`) | Same as RTK Everywhere v3.5 (`CORE_VERSION: 3.0.7`). Its BluetoothSerial copy matches this core. |
| arduino-cli | 1.6.1 | Current release; also used by the devcontainer |
| JC_Button | 2.1.2 | Same as BlueSMiRF-v2 and RTK Everywhere v3.5 |
| ArduinoJson | 7.4.2 | Same as RTK Everywhere v3.5. Parses the update manifest. |
| [ESP32_BleSerial](https://github.com/avinabmalla/ESP32_BleSerial) (Avinab Malla, MIT) | **3.0.1** = `c89ad13fba55d40f89cd3f717134bb934701b1a6` | BLE on Bluedroid (`BleBufferedSerial`). RTK Everywhere v3.5's Dockerfile installs [sparkfun/ESP32_BleSerial](https://github.com/sparkfun/ESP32_BleSerial) from git without a version (master `70895fb`); `src/` of that commit is byte-identical to 3.0.1 (upstream merged SparkFun's pull request #26), so 3.0.1 is the pinned equivalent. |
| [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) (h2zero, Apache-2.0) | 2.6.1 (2026-12-20) | NimBLE host for the optional BLE-only NimBLE mode (bluesmirf-v2 and `-nimble` images). Configured with its documented `CONFIG_BT_NIMBLE_*` defines in `build.sh` (peripheral only, 1 connection, 24 mbufs). |
| [BLE Serial - NUS](https://github.com/uutzinger/Arduino_BLESerial) (Urs Utzinger, MIT) | 2.2.0 (2026-12-19) | Nordic UART Service serial port on NimBLE. Requires UUtzinger_logger >= 2.2.1. |
| [UUtzinger_RingBuffer](https://github.com/uutzinger/RingBuffer) (MIT) | 2.1.1 | Dependency of BLE Serial - NUS |
| [UUtzinger_logger](https://github.com/uutzinger/logger) (MIT) | 3.0.0 | Dependency of BLE Serial - NUS (output sent to a null sink: Serial is the bridged UART) |
| ESP32-OTA-Pull | not used | Was 1.0.0; cannot follow GitHub's download redirects |

## Not taken from RTK Everywhere

* **Patched core libraries.** RTK Everywhere's Docker build replaces the core's `libbt.a`, `libmbedtls.a`,
  `libmbedtls_2.a`, `libmbedcrypto.a` and `libmbedx509.a` with prebuilt copies (`Firmware/RTK_Everywhere/Patch/`,
  23 MB `libbt.a`, last updated 2026-12-01 "BTC and BTU task stacks 8192 -> 4096 bytes"). They add the SDP API and
  Apple MFi pairing changes. This repo builds with the stock core so a Codespace or a plain `arduino-cli` install
  reproduces the binaries. See BLUETOOTH.md for SDP.
* **ESP32_BleSerial patch** (`sed` removing `setWriteNoResponseProperty` on the TX characteristic): libraries are used
  unmodified in this repo, so the TX characteristic keeps that extra property (see BLUETOOTH.md).

## Repo history notes

* In-house BLE code from PR #4 and the unfinished NimBLE work are kept on `experimental/blenus-serial` and
  `experimental/ble-nimble-wip` (unmaintained, never deleted).
* PR #1 and PR #2 (2026-12-21) were reverted by PR #3 (2026-12-22). From PR #1, these firmware fixes were re-applied
  here: `-BLE` suffix duplication, escape-character replay, partial frames without a link, null pointer on an invalid
  `btType`, broadcast name buffer sizes, `FlashSize=8M` / app size 0x3C0000. The `build.sh` / devcontainer approach
  was reused with core 3.0.7 and per-board targets. PR #2's IMU module was not restored (separate topic).
