# Testing

## What is tested automatically

Every push and pull request runs [`.github/workflows/build-firmware.yml`](../.github/workflows/build-firmware.yml):

| Job | What it proves |
|---|---|
| Firmware (8 images) | `bluesmirf-v2` (Bluedroid + NimBLE), `esp32-devkit`, `esp32s3-devkit`, `esp32c3-devkit`, `esp32c6-devkit` and the `-nimble` images of the ESP32, S3 and C3 dev kits compile on core 3.0.7, carry the right partition table (checked by `build.sh`) and fit their app partition; binaries are uploaded as artifacts |
| Firmware (tools) | The BlueSMiRF HardwareTest, Buttons and SerialToSerialBT sketches compile |
| Host tests | `tests/host/test_core.cpp`: every board pin is valid for its chip and not reused; BlueSMiRF pins unchanged; version comparison (2.10 > 2.9); settings layouts 1 (280 bytes) and 2 (292) are frozen and the current layout has its own size; migration keeps every value (partial-frame timeout rules included); BLE stack selection and update ids. `tests/host/test_manifest.py`: the release manifest has the right URLs, SHA-256, sizes and stacks, refuses a NimBLE id with a Bluedroid image and the reverse, and never points at SparkFun. `tests/host/test_certs.py`: the pinned roots equal the Mozilla store's copies and the firmware header matches `github-roots.pem`. |
| Companion web app | `npm run build` succeeds |
| Codespaces devcontainer | (pull requests) the devcontainer image builds and `./build.sh bluesmirf-v2` works inside it |
| Check GitHub certificates (weekly) | github.com and the release-asset host still chain to the pinned roots (see BLUETOOTH.md) |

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
* [ ] Boot prints `BlueSMiRF-vX.Y` and `Settings migrated from firmware v1.x` once (or `from firmware v2.0
      (layout 2)` on a unit that ran a PR #4 build). `ATA` shows the old nickname and baud rate. An upgraded SPP unit
      stays `AT-BluetoothType=0`. `AT-PartialFrameTimeoutMs` is 0, `AT-BleWriteTimeoutMs` no longer exists, and
      `AT-BleStack` is 0.
* [ ] `ATF`, `ATZ`: factory defaults give `AT-BluetoothType=3` (SPP + BLE), `AT-BleStack=0`,
      `AT-PartialFrameTimeoutMs=0`. `ATI` shows board `bluesmirf-v2`, `Classic BT + BLE`, PSRAM 2048 KB,
      `Image: BLE stacks Bluedroid + NimBLE (AT-BleStack), update id bluesmirf-v2`.
* [ ] Partial-frame timeout 0: type single characters on the wired terminal while a phone is connected; each one shows
      in the app at once (no 50 ms grouping).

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

### 4. BLE from iOS and Android (Bluedroid, ESP32_BleSerial BleBufferedSerial)

* [ ] iPhone: SW Maps (Bluetooth GNSS, BLE connection) or nRF Connect / LightBlue / Bluefruit Connect UART. The unit
      appears as `BlueSMiRF-XXXX` in SPP + BLE mode, `BlueSMiRF-XXXX-BLE` in BLE mode.
* [ ] Connect, enable notifications on TX (apps do this): PC -> phone and phone -> PC both work.
* [ ] The CONNECT LED follows the connection only (the library must not drive GPIO13).
* [ ] Feed NMEA from a GNSS (or replay a log) at the GNSS baud rate into the BlueSMiRF RX: SW Maps shows position.
* [ ] Android: same with SW Maps, nRF Connect or Serial Bluetooth Terminal (Devices > Bluetooth LE).
* [ ] `ATI` (wired side) while connected: `BLE (Bluedroid, ESP32_BleSerial 3.0.1 BleBufferedSerial): connected,
      packet size <n> bytes` (MTU - 5: about 180 on iOS, 242 or more on Android). After disconnect: `not connected`,
      and the phone can reconnect.
* [ ] Known library limit: an app that never negotiates an MTU of 55 or more receives nothing (ATI says so). Note any
      app where this happens.
* [ ] Scripted test from a PC with Bluetooth LE:
      `python3 tools/bridge_test.py --wired COM_A --ble-name BlueSMiRF-XXXX-BLE --baud 115200 --bytes 200000
      --label bluedroid --runs 3 --json-out ble.jsonl`. Expect `OK` at GNSS-like rates; see step 9 for bursts.

### 4N. BLE on NimBLE (NimBLE-Arduino 2.6.1 NimBLEStreamServer)

NimBLEStreamServer is new (March 2026) and this is its first test with GNSS apps. Use the `bluesmirf-v2` image (both
stacks) or an `esp32-devkit-nimble`, `esp32s3-devkit-nimble` or `esp32c3-devkit-nimble` image (no C6 NimBLE image).

* [ ] `AT-BleStack=1` while `AT-BluetoothType=3`: refused with "NimBLE runs only in BLE-only mode...".
      `AT-BluetoothType=1`, `AT-BleStack=1`, `ATW`, `ATZ`. `ATI` shows `BLE (NimBLE, NimBLE-Arduino 2.6.1 NimBLEStreamServer)`.
* [ ] `AT-BluetoothType=3` now: refused with "SPP needs the Bluedroid stack...".
* [ ] Same name (`BlueSMiRF-XXXX-BLE`) and same service in a scanner (nRF Connect): service 6E400001, RX 6E400002
      with Write and Write Without Response, TX 6E400003 with Notify.
* [ ] **SW Maps (or another GNSS app that uses the Nordic UART Service), data both ways**, on iPhone and Android:
      connect to `BlueSMiRF-XXXX-BLE` as a BLE GNSS receiver. GNSS -> phone: position and satellites appear and keep
      updating for at least 10 minutes. Phone -> GNSS: start the app's NTRIP client; the receiver reaches RTK float/fix
      (or its RTCM input counter rises), which shows corrections flowing through RX. Disconnect and reconnect in the
      app twice; data resumes each time.
* [ ] nRF Connect UART view: text both ways.
* [ ] `ATI` while connected: `connected, subscribed`, the MTU, `RX bytes dropped` 0. `ATH` drops the phone; it can
      reconnect.
* [ ] Throughput, 115200 baud: `python3 tools/bridge_test.py --wired COM_A --ble-name BlueSMiRF-XXXX-BLE --baud 115200
      --bytes 200000 --label nimble --runs 3 --json-out ble.jsonl`.
* [ ] Throughput, 921600 baud (`AT-SerialSpeed=921600`, `ATW`, `ATX`): same with `--baud 921600`, once without and
      once with flow control (`AT-FlowControl=1`, `--rtscts`). With flow control expect `OK` (NimBLE gives
      backpressure); compare the B/s with step 9's Bluedroid figures in `ble.jsonl`.
* [ ] Note free heap in `ATI` for Bluedroid (`AT-BleStack=0`) and NimBLE (`AT-BleStack=1`) in BLE-only mode: that is
      the RAM comparison the build cannot measure.
* [ ] ESP32, S3 and C3 dev kits: the same with their `-nimble` image (`ATI`: `Image: BLE stacks NimBLE only, update id
      <board>-nimble`). The C6 has no NimBLE image.
* [ ] Back to the default: `AT-BleStack=0`, `AT-BluetoothType=3`, `ATW`, `ATZ`.

### 5. Dual mode (SPP + BLE at once)

* [ ] With `AT-BluetoothType=3`: Android/Windows on SPP and iPhone on BLE at the same time. PC data reaches both;
      data from either reaches the PC.
* [ ] Disconnect one: the other keeps working, CONNECT LED stays solid until both are gone.
* [ ] `ATI` shows both links. Under heavy PC traffic BLE may report bytes not accepted by the library; SPP must not
      lose data (run the SPP scripted test while the iPhone is connected).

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
* [ ] BLE on Bluedroid at 115200 with `--ble-name ... --label bluedroid`: record B/s and the packet size. The library
      sends at most one packet per 20 ms (about 9 KB/s at MTU 185, 12 KB/s at MTU 247); a full 115200 baud stream is
      about 11.5 KB/s, so expect losses at full load on iOS (BleBufferedSerial drops when its 10-packet queue is full;
      flow control does not help on BLE with this library). GNSS-rate traffic must be loss-free.
* [ ] BLE on NimBLE: step 4N.
* [ ] `ATI` after each run: `overruns 0`.

### 10. Firmware update from GitHub Releases (pinned root CAs)

Needs a published release with `esp32bt-bridge-ota.json` (see below) and a 2.4 GHz WiFi network. While v2.0 is still a
draft, `ATC` reports "no release manifest yet (HTTP 404)"; that already proves the TLS check to github.com passed.

* [ ] `AT-WiFiSSID=...`, `AT-WiFiPassword=...`, `ATC`: prints the manifest URL on
      `github.com/rcdemuth/esp32bt-bridge`, the current and available versions (no TLS error).
* [ ] `ATU`: progress bar, "Firmware updated. Rebooting.", the unit boots the new version (`ATV`), settings kept.
      This download goes through the redirect to the release-asset host, so the certificate check runs on both hosts.
* [ ] A NimBLE image (`-nimble`) updates to the `-nimble` image of the new release, never to the Bluedroid one.
* [ ] TLS failure path: build a test image with an untrusted root,
      `EXTRA_CPPFLAGS="-DOTA_TLS_SELFTEST" ./build.sh bluesmirf-v2`, flash it, `ATC`: expect "TLS certificate check
      failed ... Nothing was installed" and no update. Flash the normal image again afterwards.
* [ ] Never contacts `sparkfun` (the URL printed by `ATC` is this repository).

### 11. Recovery over USB (needed if GitHub changes CA before a unit updates)

* [ ] With the unit on USB (BlueSMiRF: USB-serial adapter on TXO/RXI plus holding PAIR/GPIO0 low at power-up, or the
      dev kit's USB port): `esptool.py --chip esp32 --baud 921600 write_flash 0x1000 bootloader.bin 0x8000
      partitions.bin 0xe000 boot_app0.bin 0x10000 <new app .bin>` (offsets in each build's `flash_args.txt`;
      `make flash PORT=... TARGET=...`). Settings are kept (NVS is not erased).

## Other boards

Same checklist without SPP steps on S3/C3/C6 (BLE only). Dev kits use the USB port as the wired side; the RGB LED
shows blue for CONNECT and green for STATUS. For external wiring see BOARDS.md (`AT-UartTxPin` / `AT-UartRxPin`).

## Making a release

1. Make sure `main` is green.
2. Either push a tag (`git tag v2.0 && git push origin v2.0`), or run the "Release Firmware" workflow manually with
   `draft: true` to review the assets first, then publish the draft on GitHub. Running it again for an existing draft
   replaces the assets, moves the draft to the new commit and keeps it a draft. v2.0 stays a draft until this
   checklist is done.
3. The release must not be a pre-release for devices to see it: they read
   `https://github.com/rcdemuth/esp32bt-bridge/releases/latest/download/esp32bt-bridge-ota.json`.
