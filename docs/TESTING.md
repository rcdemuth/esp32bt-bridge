# Testing

## What is tested automatically

Every push and pull request runs [`.github/workflows/build-firmware.yml`](../.github/workflows/build-firmware.yml):

| Job | What it proves |
|---|---|
| Firmware (5 boards) | `bluesmirf-v2`, `esp32-devkit`, `esp32s3-devkit`, `esp32c3-devkit`, `esp32c6-devkit` compile on core 3.0.7 and fit their app partition; binaries are uploaded as artifacts |
| Firmware (tools) | The BlueSMiRF HardwareTest, Buttons and SerialToSerialBT sketches compile |
| Host tests | `tests/host/test_core.cpp`: every board pin is valid for its chip and not reused; BlueSMiRF pins unchanged; version comparison (2.10 > 2.9); the frozen v1 settings layout is still 280 bytes and migration keeps every v1 value. `tests/host/test_manifest.py`: the release manifest has the right URLs, SHA-256 and sizes and never points at SparkFun. |
| Companion web app | `npm run build` succeeds |
| Codespaces devcontainer | (pull requests) the devcontainer image builds and `./build.sh bluesmirf-v2` works inside it |

Run the same locally with `./build.sh all` (needs g++ for the host tests) or `./build.sh test`.

**Nothing here runs on hardware.** Bluetooth behaviour, timing, LEDs and throughput must be checked on a device.

## Hardware checklist (BlueSMiRF v2)

About an hour. You need: the BlueSMiRF, a USB-serial adapter wired to it (TXO/RXI/GND; CTS/RTS for the flow control
step), a PC with a serial terminal, an Android phone, an iPhone, and Python 3 with `pip install pyserial bleak` for
the scripted tests. Write down the firmware version you test (`ATV`).

### 0. Flash and first boot

* [ ] Before flashing, if the unit runs SparkFun v1.x: enter command mode (`$$$`), note `ATA` output, set something
      non-default (e.g. `AT-BluetoothNickname=MigTest`, `AT-SerialSpeed=57600`, `ATW`).
* [ ] Flash: `esptool.py --chip esp32 --baud 921600 write_flash 0x1000 bootloader.bin 0x8000 partitions.bin
      0xe000 boot_app0.bin 0x10000 esp32bt-bridge_bluesmirf-v2_vX.Y.bin` (or `make flash PORT=...`). Do not erase
      flash, so the settings migration is tested.
* [ ] Boot prints `BlueSMiRF-vX.Y` and `Settings migrated from firmware v1.x` once. `ATA` shows the old nickname and
      baud rate. An upgraded SPP unit stays `AT-BluetoothType=0`.
* [ ] `ATF`, `ATZ`: factory defaults now give `AT-BluetoothType=3` (SPP + BLE). `ATI` shows board `bluesmirf-v2`,
      `Classic BT + BLE`, PSRAM 2048 KB.

### 1. LEDs (factory defaults)

* [ ] Power-up: both LEDs on briefly, then CONNECT blinks at 1 Hz (waiting), STATUS off.
* [ ] A client connects: CONNECT solid. Serial traffic blinks STATUS (`AT-LedStyle=0`).
* [ ] BLE does **not** take over the CONNECT LED (it should not change on BLE connect except through the normal
      connected state).
* [ ] Command mode (`$$$`): both LEDs fade. `ATX` returns to the previous state.
* [ ] PAIR held 3 s: LEDs alternate at 2 Hz; 8 s: fast alternate, release = factory reset.

### 2. SPP from Android

* [ ] Pair "BlueSMiRF-XXXX" in Android Bluetooth settings (no PIN prompt). Open "Serial Bluetooth Terminal"
      (Kai Morich), Devices > Bluetooth Classic, connect.
* [ ] Type in the app: text appears on the PC terminal. Type on the PC: text appears in the app.
* [ ] `+++` from the app (no other traffic for 2 s, within 60 s of power-up): app shows `OK`, `ATI` works over
      Bluetooth, `ATX` returns to data mode.
* [ ] Disconnect in the app: CONNECT LED back to blinking, data from the PC is no longer echoed anywhere.

### 3. SPP from Windows

* [ ] Pair in Windows Settings > Bluetooth. Note the outgoing COM port (More Bluetooth options > COM Ports).
* [ ] Open the COM port in a terminal: same data both ways as above.
* [ ] With `AT-BluetoothType=0` (`ATW`, `ATZ`): the name changes to `BlueSMiRF-XXXX-Connected` while connected (old
      behaviour) and back after.
* [ ] Scripted byte-perfect test (wired port COM_A, Bluetooth COM_B):
      `python3 tools/bridge_test.py --wired COM_A --spp COM_B --baud 115200 --bytes 1000000`. Expect `OK` both ways.

### 4. BLE from iOS and Android

* [ ] iPhone: SW Maps (Bluetooth GNSS > "Generic NMEA (BLE)" or similar) or nRF Connect / LightBlue / Bluefruit Connect
      UART. The unit appears as `BlueSMiRF-XXXX` in SPP + BLE mode, `BlueSMiRF-XXXX-BLE` in BLE mode.
* [ ] Connect, enable notifications on TX (apps do this): PC -> phone and phone -> PC both work.
* [ ] Feed NMEA from a GNSS (or replay a log) at the GNSS baud rate into the BlueSMiRF RX: SW Maps shows position.
* [ ] Android: same with nRF Connect or Serial Bluetooth Terminal (Devices > Bluetooth LE).
* [ ] `ATI` (from the wired side) while connected: `BLE: connected, subscribed, MTU <n>` (iOS usually 185, Android
      up to 517). After disconnect: `not connected`, and the phone can reconnect.
* [ ] Scripted test from a PC with Bluetooth LE:
      `python3 tools/bridge_test.py --wired COM_A --ble-name BlueSMiRF-XXXX --baud 115200 --bytes 200000`.

### 5. Dual mode (SPP + BLE at once)

* [ ] With `AT-BluetoothType=3`: Android/Windows on SPP and iPhone on BLE at the same time. PC data reaches both;
      data from either reaches the PC.
* [ ] Disconnect one: the other keeps working, CONNECT LED stays solid until both are gone.
* [ ] `ATI` shows both links. Under heavy PC traffic, a slow BLE client may show `TX dropped` > 0, SPP must not lose
      data (run the SPP scripted test while the iPhone is connected).

### 6. Disconnect commands

* [ ] `ATH` from the wired side: every client is dropped (SPP and BLE), the app shows disconnected, the bridge
      advertises again.
* [ ] `ATH` from Bluetooth command mode (`+++`, `ATH`): the app receives `OK`, then the link drops.
* [ ] `ATK`: reports the number of bonds removed; the phone/PC must pair again.

### 7. Pairing two bridges (if you have two ESP32 units)

* [ ] Unit A: hold PAIR 3 s (or `ATP`). Unit B: same within a few seconds. One finds `BlueSMiRF-XXXX-Pairing`, they
      connect, both CONNECT LEDs solid, serial data passes A <-> B.
* [ ] Power-cycle both: they reconnect by themselves.
* [ ] Power-cycle only the slave (the unit that was discoverable): the master reconnects within ~5-10 s.
* [ ] A stock SparkFun BlueSMiRF (v1.1) pairs with this firmware the same way.

### 8. Pairing mode 1 (numeric comparison)

* [ ] `AT-BluetoothPairingMode=1`, `ATW`, `ATZ`. Pair from Android/Windows: the host shows a 6-digit code, the wired
      terminal prints the same code. Press PAIR within 30 s: pairing completes. Do nothing: pairing fails.
* [ ] Set back to 0 afterwards.

### 9. Throughput and flow control

* [ ] SPP at 921600: `AT-SerialSpeed=921600`, `ATW`, `ATX` (the new rate applies on `ATX`; reconnect the terminal at
      921600). `python3 tools/bridge_test.py --wired COM_A --spp COM_B --baud 921600 --bytes 2000000`. Record the
      B/s figures. Expect `OK`.
* [ ] With flow control: wire CTS/RTS, `AT-FlowControl=1`, run with `--rtscts`. Expect `OK` even when the
      Bluetooth side is slower than the UART.
* [ ] BLE at 115200 and 460800 with `--ble-name`: record B/s and the MTU. At rates above the BLE figure, expect
      loss without `--rtscts` and none with it.
* [ ] `ATI` after each run: `overruns 0`, BLE `RX overruns 0`.

### 10. Firmware update from GitHub Releases

Needs a published release with `esp32bt-bridge-ota.json` (see below) and a 2.4 GHz WiFi network.

* [ ] `AT-WiFiSSID=...`, `AT-WiFiPassword=...`, `ATC`: prints the manifest URL on
      `github.com/rcdemuth/esp32bt-bridge`, the current and available versions.
* [ ] `ATU`: progress bar, "Firmware updated. Rebooting.", the unit boots the new version (`ATV`), settings kept.
* [ ] Never contacts `sparkfun` (the URL printed by `ATC` is this repository).

## Other boards

Same checklist without SPP steps on S3/C3/C6 (BLE only). Dev kits use the USB port as the wired side; the RGB LED
shows blue for CONNECT and green for STATUS. For external wiring see BOARDS.md (`AT-UartTxPin` / `AT-UartRxPin`).

## Making a release

1. Make sure `main` is green.
2. Either push a tag (`git tag v2.0 && git push origin v2.0`), or run the "Release Firmware" workflow manually with
   `draft: true` to review the assets first, then publish the draft on GitHub.
3. The release must not be a pre-release for devices to see it: they read
   `https://github.com/rcdemuth/esp32bt-bridge/releases/latest/download/esp32bt-bridge-ota.json`.
