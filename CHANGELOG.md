# Changelog

Repo-level changes for esp32bt-bridge. SparkFun's firmware history before this fork: v1.0 initial release, v1.1
(exit command over Bluetooth fixed, larger RX/TX buffers).

## v2.0 (2026-12-22): Bluetooth stack v2, generic ESP32 boards

Details: [docs/BLUETOOTH.md](docs/BLUETOOTH.md), [docs/BOARDS.md](docs/BOARDS.md), [docs/UPSTREAMS.md](docs/UPSTREAMS.md),
[docs/TESTING.md](docs/TESTING.md). Not yet verified on hardware.

### Bluetooth
- ESP32 Arduino core **2.0.11 -> 3.0.7** (the core SparkFun RTK Everywhere v3.5 uses).
- SPP library replaced with **RTK Everywhere v3.5's BluetoothSerial** (core 3.0.7 based, PSRAM queues), plus the
  BlueSMiRF connect/scan timeouts.
- New BLE transport **BleNusSerial** (Nordic UART Service) replacing ESP32_BleSerial: no packet drops (backpressure),
  works without an MTU exchange, local MTU 517, congestion-paced notifications, connection parameters inside Apple's
  guidelines, data length 251, 2M PHY on Bluetooth 5 chips, working disconnect and callbacks, no LED/GPIO handling.
- **SPP + BLE at the same time** (`AT-BluetoothType=3`), default on ESP32 boards. Units upgraded from v1.x keep their
  stored type.
- `AT-BluetoothPairingMode=1`: numeric-comparison pairing confirmed with the PAIR button (MITM-protected link).
- New commands: `ATH` (disconnect all clients), `ATI` (board/link/UART/buffer status), `ATK` (forget bonded hosts).
- New settings: `AT-BleWriteTimeoutMs`, pin overrides (`AT-UartTxPin`, `AT-UartRxPin`, `AT-CtsPin`, `AT-RtsPin`,
  `AT-StatusLedPin`, `AT-ConnectLedPin`, `AT-RgbLedPin`, `AT-PairButtonPin`).
- A unit paired to another bridge reconnects automatically after the link drops.
- SDP / Apple iAP2 record from RTK Everywhere intentionally not ported (needs a patched core library and an Apple
  authentication chip; see BLUETOOTH.md).

### Boards
- Board table (`src/BridgeCore/BoardTable.h`): SparkFun BlueSMiRF v2 (unchanged pins), ESP32 DevKit, ESP32-S3-DevKitC-1,
  ESP32-C3-DevKitM-1, ESP32-C6-DevKitC-1. S3/C3/C6 build BLE only.
- RGB LED support on dev kits (blue = CONNECT, green = STATUS).
- `AT-SerialSpeed` accepts 300 to 5,000,000 baud; baud rate and UART pins apply on `ATX` without a reboot.
- Buffers clamp automatically on boards without PSRAM.

### Firmware updates
- `ATC` / `ATU` use **GitHub Releases of rcdemuth/esp32bt-bridge** (`releases/latest/download/esp32bt-bridge-ota.json`)
  instead of SparkFun's binaries repository. Per-board image, numeric version compare, SHA-256 checked before the new
  image is marked bootable. Replaces ESP32-OTA-Pull, which cannot follow GitHub's redirects.

### Fixes
- Settings are migrated from the v1 layout instead of being reset to defaults on any layout change.
- `AT-SerialReceiveBufferSize` / `AT-SerialTransmitBufferSize` changed by `ATX` were used with the old allocation
  (memory overrun). Sizes now apply at boot.
- `bluetoothConnected()` tested a macro that is never defined (`BT_COMPILE`) and always returned false.
- `AT-PartialFrameTimeoutMs` never took effect (timer never updated): partial frames now wait for the timeout.
- Escape characters received over Bluetooth that turned out to be data were replayed as `$` instead of `+`.
- Partial frames were handed to the radio without a link; duplicated `-BLE` in paired/connected names; null pointer
  on an invalid stored `btType` (these three were also fixed in reverted PR #1).
- Bluetooth RX/TX size settings above 65,535 were silently truncated (16-bit storage); now refused.
- `AT-RtsStopSendingPercent` was written as 8 bits into a 16-bit setting.
- Exiting pairing with the button cleared only the first byte of the paired MAC.
- `stringMac()` leaked memory on every call.
- The "serialTransmitBuffer overflow" message was written into the user's UART data; now only with `AT-DebugSerial=1`.
  UART overflows are counted and shown by `ATI`.
- `esp_read_mac()` needed `esp_mac.h` on core 3.x; Bluetooth MAC read with `ESP_MAC_BT` on every chip.

### Build and CI
- `./build.sh` builds any board, the test sketches, host tests and the web app with pinned versions; `make` wraps it.
- Codespaces devcontainer.
- GitHub Actions: every board, the test sketches, host tests, web app, devcontainer; binaries uploaded as artifacts.
- Release workflow: tag `vX.Y` -> GitHub Release with per-board images, full-flash images, SHA256SUMS and the update
  manifest.
- Removed the invalid `compile-release.yaml` and `compile-to-root.yaml`, and `simple-compile.yaml` (installed no
  libraries, could not pass).
- Host tests (`tests/host`) and a bridge byte-perfect/throughput test tool (`tools/bridge_test.py`).

### Web app
- Configurator: board selector, SPP + BLE option, SPP options disabled on BLE-only chips with an explanation, pairing
  mode, pin settings, wider baud rate list. Emulator knows `ATH`, `ATI`, `ATK` and the new settings.
