# Bluetooth stack

This page explains what the Bluetooth stack was before this change, what it is now, and why each piece was chosen.
Sources and versions of every part are in [UPSTREAMS.md](UPSTREAMS.md). Pins are in [BOARDS.md](BOARDS.md).
How to check it on hardware is in [TESTING.md](TESTING.md).

Nothing on this page has been verified on hardware yet. Every target compiles in CI and the host tests pass. The
throughput figures below are arithmetic bounds from protocol parameters, not measurements.

## Summary

| | Before (main @ 8fb0a49) | Now |
|---|---|---|
| ESP32 Arduino core | 2.0.11 (failed on 3.x: 18 errors) | **3.0.7** (ESP-IDF 5.1), the core SparkFun RTK Everywhere v3.5 builds with |
| Classic SPP | SparkFun's BlueSMiRF copy of BluetoothSerial (core 2.0.x era, 1,215 lines) | **RTK Everywhere v3.5 copy** of BluetoothSerial (core 3.0.7 based) + 4 small patches |
| BLE | ESP32_BleSerial 1.0.4 (release) or 2.x/3.x after the partial port in a6f42ec | **BleNusSerial** (this repo): Nordic UART Service on the core BLE library |
| Radio modes | SPP **or** BLE (`AT-BluetoothType` 0/1) | SPP, BLE, off, **SPP + BLE at once** (0/1/2/3) |
| BLE connect/disconnect | Callbacks commented out; polled `connected()` every 100 ms | Callbacks from the stack + 100 ms reconciliation |
| BLE disconnect | No-op (line commented out) | Works (`ATH`, mode changes) |
| BLE LED | ESP32_BleSerial 2.0.1's `begin(name)` drove GPIO13 (the BlueSMiRF CONNECT LED) | Library never touches GPIOs |
| BLE MTU | Not set; ESP32_BleSerial sends nothing below MTU 50 | Local MTU 517; works from MTU 23 up |
| BLE flow control | ESP32_BleSerial BleBufferedSerial drops packets when its 10-packet queue is full | Writer waits for buffer space (backpressure to the UART and RTS) |
| Boards | BlueSMiRF only, pins hard-coded in `Begin.ino` | Board table: BlueSMiRF v2, ESP32 DevKit, ESP32-S3, ESP32-C3, ESP32-C6 |
| Firmware updates | `raw.githubusercontent.com/sparkfun/SparkFun_BlueSMiRF-v2_Binaries` | GitHub Releases of **rcdemuth/esp32bt-bridge**, per-board image, SHA-256 checked |

## The old stack

The SparkFun BlueSMiRF-v2 firmware (v1.1, last firmware change upstream 2026-09-22) was written for core 2.0.x. It
carried its own copy of the core's `BluetoothSerial` so it could size the SPP RX/TX queues at runtime and add connect
timeouts, and used ESP32_BleSerial 1.0.4 for BLE, one radio type at a time. SparkFun never moved it to core 3.x.

Commit a6f42ec (2026-10-18) started porting the BLE handling from RTK Everywhere v2.x: the ESP32_BleSerial v2 callback
removal, a polled `bluetoothUpdate()`, and SPP-only PIN setup. That part is kept (the polled reconciliation still exists
in `bluetoothUpdate()`), but the rest was not ported: the core 3.x BluetoothSerial, SPP + BLE dual mode, the BLE LED
fix, SDP and BleBufferedSerial. The main firmware did not build on core 3.x.

## The new stack

```
             UART (Serial0)                         Bluetooth
  host  <-->  serialReadTask  -> serialReceiveBuffer -> btWriteTask -> bluetoothWrite() --+--> SPP (BluetoothSerial)
              serialWriteTask <- serialTransmitBuffer <- btReadTask <- bluetoothRead()  <-+--> BLE (BleNusSerial)
```

The bridge tasks, buffers, escape sequences and AT command interface are the BlueSMiRF ones. Only the transports
under `bluetoothRead()` / `bluetoothWrite()` and the radio state machine (`Bluetooth.ino`) changed.

### ESP32 Arduino core 3.0.7

RTK Everywhere v3.5 (released 2026-12-07, the latest release) builds with core 3.0.7 (`CORE_VERSION: 3.0.7` in its
`compile-rtk-everywhere.yml`). Its BluetoothSerial copy is that core's library plus SparkFun's changes, so using the same
core keeps the copy in sync with the Bluedroid binaries it links against. Newer cores exist (4.0.0 is out), but moving
past 3.0.x changes ESP-IDF (5.3+), the Bluetooth host configuration and the BLE library, and RTK Everywhere has not done
that port yet. That is a separate step for later.

### Classic Bluetooth (SPP): RTK Everywhere's BluetoothSerial

`src/BluetoothSerial/` is RTK Everywhere v3.5's copy, which differs from the core 3.0.7 library by:
runtime RX/TX queue sizes, queue storage in PSRAM (`rtkMalloc`), ACL connection tracking, and `memrelease(mode)`.
This repo adds four patches, all marked `esp32bt-bridge` in the file header:

1. `connect(remoteName, scanTimeoutMs)` and `connect(address, ..., connectTimeoutMs)`. SparkFun BlueSMiRF had these;
   `AT-BluetoothConnectTimeoutMs` needs them.
2. `log_e` instead of `Serial.printf` for "RX Full". `Serial` is the bridged UART here, so the message would have been
   injected into the user's data stream.
3. `setServerSecurity()`: RTK Everywhere hard-codes `ESP_SPP_SEC_NONE` for the SPP server. Pairing mode 1 needs
   an authenticated (MITM) link.
4. `deleteAllBondedDevices()` passed an uninitialized count to `esp_bt_gap_get_bond_device_list()`.

It also compiles only where Classic Bluetooth exists (`CONFIG_BT_CLASSIC_ENABLED`).

Considered instead:
* **The core's own BluetoothSerial (3.0.7).** It has no runtime queue sizes (`AT-BluetoothRxSize` / `TxSize` would stop
  working) and allocates its queues in internal RAM, which is tight with WiFi + BT + BLE running.

### BLE: BleNusSerial (instead of BleBufferedSerial)

RTK Everywhere v3.5 uses `BleBufferedSerial` from SparkFun's fork of ESP32_BleSerial, installed from git without a
version. That fork's code is identical to ESP32_BleSerial **3.0.1** on the Arduino Library Manager (upstream merged
SparkFun's pull request #26). Reading it for use in a serial bridge:

| BleBufferedSerial 3.0.1 | Effect on a bridge |
|---|---|
| `flush()` puts a packet in a 10-entry queue and logs "BLE queue full, dropping packet" when full; `write()` still reports every byte as written | Silent data loss whenever the UART is faster than BLE for a moment |
| `write()` returns 0 while the peer MTU is below 50 | Centrals that never request an MTU exchange receive nothing |
| `delay(notifyDelay)` = 20 ms after every notification | Caps throughput at one packet per 20 ms (e.g. 20 bytes/20 ms = 1 KB/s at MTU 23) |
| Fixed 4 KB RX ring, one packet TX buffer | No room for a phone pushing corrections faster than the UART drains |
| `led_pin` defaults to 13 (2.0.1: both `begin()` overloads; 3.0.1: the overload with service UUIDs) | Drives the BlueSMiRF CONNECT LED (RTK Everywhere passes -1 since v2.1) |
| No disconnect API | `ATH` / mode changes cannot drop a BLE client |

So `src/BleNus/BleNusSerial` keeps the same idea (Nordic UART Service, buffered, thread-safe writes) and the same core
BLE library underneath, and changes the parts above:

* **Backpressure.** Writes go into a FreeRTOS stream buffer (`btTxSize`, default 10 KB; PSRAM when present). When it
  is full, `write()` waits up to `AT-BleWriteTimeoutMs` (250 ms) and returns what fit; the bridge keeps the rest in
  `serialReceiveBuffer`, which in turn de-asserts RTS when flow control is on. Nothing is dropped while the central is
  subscribed.
* **Pacing by link state.** One TX task sends `MTU - 3` byte notifications as long as the controller has free buffers
  (`esp_ble_get_cur_sendable_packets_num`) and GATT is not congested (`ESP_GATTS_CONGEST_EVT`), the pattern of
  ESP-IDF's BLE throughput example. A refused notification is retried, not dropped.
* **MTU.** Local MTU 517 (`BLEDevice::setMTU`) so the negotiated MTU is whatever the central asks for (iOS typically
  185, Android up to 517). Before any exchange it sends 20-byte packets instead of nothing.
* **Link setup after connect.** Requests 15-30 ms connection interval, latency 0, 6 s supervision timeout (inside
  Apple's Accessory Design Guidelines, R32 Update 2, section 57.6, so iOS accepts it), LE Data Length 251, and on
  Bluetooth 5 chips (S3/C3/C6) the 2M PHY.
* **Subscription aware.** Data is held until the central enables notifications on TX. A central that connects but
  never subscribes cannot stall the bridge: once its buffer is full, further bytes for it are dropped and counted.
* **Callbacks and disconnect.** Connect/disconnect come from the stack (`BLEServerCallbacks`) and are applied by
  `bluetoothUpdate()`; `disconnect()` closes the GATT connection; advertising restarts after a disconnect.
* **No GPIO handling.** LEDs stay with `LED.ino`.

Service layout (Nordic UART Service, so nRF Connect, nRF Toolbox UART, Serial Bluetooth Terminal, Bluefruit Connect,
LightBlue and SW Maps work without setup):

| Characteristic | UUID | Properties | Direction |
|---|---|---|---|
| Service | `6E400001-B5A3-F393-E0A9-E50E24DCCA9E` | | |
| RX | `6E400002-B5A3-F393-E0A9-E50E24DCCA9E` | Write, Write Without Response | phone -> bridge -> UART |
| TX | `6E400003-B5A3-F393-E0A9-E50E24DCCA9E` | Notify | UART -> bridge -> phone |

RTK Everywhere also runs a second BLE service for its CLI and a battery service; a serial bridge needs neither.

Considered instead:
* **NimBLE-Arduino.** Smaller and faster BLE host, but it cannot run next to Bluedroid, and Classic SPP on the original
  ESP32 needs Bluedroid. SPP + BLE dual mode on the BlueSMiRF (the primary board) therefore rules it out there. Using
  NimBLE only on the BLE-only chips would mean two BLE implementations to keep identical. It is the first thing to try
  if flash on the 4 MB boards gets tight (see sizes below).
* **ESP-IDF GATT API directly.** BleNusSerial already calls `esp_ble_gatts_send_indicate` and the congestion events
  directly where it matters; the rest (service creation, advertising) is simpler through the core BLE library.

### Radio modes

`AT-BluetoothType` keeps the SparkFun values and adds one:

| Value | Mode | Chips |
|---|---|---|
| 0 | SPP only (Android, Windows, Linux, macOS serial ports) | ESP32 |
| 1 | BLE only, name gets `-BLE` suffix as before (iOS, Android BLE apps) | all |
| 2 | Off | all |
| 3 | SPP + BLE at the same time, one name for both | ESP32 |

Default: **3 (SPP + BLE)** on ESP32 boards (as RTK Everywhere), **1 (BLE)** on ESP32-S3/C3/C6. Units upgraded from
v1.x keep their stored type: an SPP BlueSMiRF stays SPP. A mode change is applied by `ATW` + `ATZ` (reboot).

The running mode (`ATI` shows it) can differ from the setting:
* ESP32-S3/C3/C6 have no Classic Bluetooth: 0 and 3 are refused by the command and run as BLE if stored.
* SPP + BLE on a unit that is pairing (`ATP`, PAIR button) or paired to another bridge (`AT-BluetoothPairedMac` /
  `AT-BluetoothPairedName`) runs SPP only: bridge-to-bridge links are Classic. Pairing from SPP + BLE reboots into it.

In SPP + BLE, both clients can be connected at once. Data from either goes to the UART (BLE read first, as RTK
Everywhere); UART data goes to both. SPP sets the pace; a BLE client that falls behind by more than its buffer loses
the excess (counted by `ATI`). With only one client connected, that client gets full backpressure.

### SDP and the Apple accessory record (not ported, on purpose)

RTK Everywhere calls `esp_sdp_init()` / `esp_sdp_create_record()` to publish an Apple iAP2 SDP record. Two things make
that unusable here:

1. **The SDP API is not in the stock core.** `libbt.a` in core 3.0.7 has no `esp_sdp_*` symbols
   (`CONFIG_BT_SDP_COMMON_ENABLED` is off). RTK Everywhere's Dockerfile replaces the core's `libbt.a` (and four mbedTLS
   libraries) with its own 23 MB prebuilt copies from `Firmware/RTK_Everywhere/Patch/`.
2. **The record is only useful with an Apple MFi authentication coprocessor**, which RTK Everywhere talks to through
   SparkFun's private Apple Accessory and Authentication libraries (`COMPILE_AUTHENTICATION`). Without the chip, iOS
   rejects iAP2. The BlueSMiRF has no such chip.

The SPP service's own SDP record is created by Bluedroid (`esp_spp_start_srv`), as before. iOS devices use BLE.
If a board with an MFi coprocessor is ever added, the RTK Everywhere `esp_sdp_callback()` code and the patched
`libbt.a` are the starting point.

### Pairing and security

SPP (`AT-BluetoothPairingMode`):

| Value | Behaviour |
|---|---|
| 0 (default) | Secure Simple Pairing "Just Works" (no prompt on modern hosts), legacy PIN `AT-BluetoothPin` (default 1234) for hosts older than Bluetooth 2.1. Same as before. |
| 1 | Numeric comparison. The host shows a 6-digit code; the bridge prints it on the UART and accepts only if the PAIR button is pressed within 30 s. The SPP server requires an authenticated (MITM) link, so a host cannot fall back to Just Works. Hosts with only a keyboard (no display) cannot pair in this mode. |

`ATK` deletes all stored Classic bonds.

BLE uses no pairing or encryption (as ESP32_BleSerial and RTK Everywhere). Anyone in range can connect while the
bridge is advertising. A bonding option for BLE is a possible addition.

### Flow control, buffers and throughput

* Every byte read from the UART goes into `serialReceiveBuffer`; `btWriteTask` sends 512-byte frames, or a partial
  frame once no new byte has arrived for `AT-PartialFrameTimeoutMs` (default 50 ms; 0 = send at once). The timeout
  was documented before but never took effect (the timer variable was never updated), so short messages now wait up
  to 50 ms by default.
* `bluetoothWrite()` returns only when the radio took every byte or the link dropped. A slow link fills
  `serialReceiveBuffer`; at `AT-RtsStopSendingPercent` free space RTS is de-asserted (with `AT-FlowControl=1`), and
  re-asserted at `AT-RtsStartSendingPercent`.
* Data toward the UART waits for CTS (with flow control on) in `serialTransmitBuffer`.
* Flow control uses GPIO pins under firmware control (the BlueSMiRF design), so any GPIO can be CTS/RTS on the
  generic boards (`AT-CtsPin`, `AT-RtsPin`). They are unassigned by default on dev kits.

Buffer sizes (defaults sized for the BlueSMiRF's PSRAM; clamped on boards without PSRAM):

| Buffer | Setting | Default (PSRAM) | Without PSRAM |
|---|---|---|---|
| UART driver RX | `uartReceiveBufferSize` (not an AT setting) | 500 KB | 16 KB |
| UART -> Bluetooth | `AT-SerialReceiveBufferSize` | 500 KB | 32 KB |
| Bluetooth -> UART | `AT-SerialTransmitBufferSize` | 500 KB | 16 KB |
| SPP RX queue / BLE RX buffer | `AT-BluetoothRxSize` | 10 KB | 4 KB |
| SPP TX queue (packets) / BLE TX buffer (bytes) | `AT-BluetoothTxSize` | 10,240 | 512 packets / 8 KB |

The serial buffer sizes now apply at boot. Before, `ATX` copied a new size into the settings without reallocating the
buffers, so a larger size made the ring-buffer code write past the end of the allocation.

How long the buffers carry the UART through a Bluetooth stall without flow control (8N1 = 10 bits per byte):

| | 115,200 baud (11,520 B/s) | 921,600 baud (92,160 B/s) |
|---|---|---|
| BlueSMiRF (PSRAM, 1,024,000 B on the UART -> BT side) | 88.9 s | 11.1 s |
| No PSRAM (49,152 B) | 4.3 s | 0.53 s |

Maximum rates:
* **UART:** `AT-SerialSpeed` accepts 300 to 5,000,000 baud (the ESP32 UART range). The previous list (2400 to 921600)
  is still accepted.
* **Sustained rate** is set by the Bluetooth link, not the UART. Above it, use RTS/CTS flow control, or the buffers
  above fill and the UART driver starts dropping bytes.
* **SPP:** SparkFun specifies BlueSMiRF v2 for "duplex transmissions up to 921600bps" (README). The SPP code path here
  is RTK Everywhere's; it has not been measured on this hardware yet (see TESTING.md for the test).
* **BLE upper bound** = packets per connection event x (MTU - 3) / connection interval. The number of packets per
  event is up to the phone. With the requested 15 ms interval:

  | MTU (payload) | 1 packet/event | 4 packets/event |
  |---|---|---|
  | 23 (20 B, no MTU exchange) | 1,333 B/s (~13 kbaud) | 5,333 B/s (~53 kbaud) |
  | 185 (182 B, typical iOS) | 12,133 B/s (~121 kbaud) | 48,533 B/s (~485 kbaud) |
  | 247 (244 B, typical Android) | 16,267 B/s (~163 kbaud) | 65,067 B/s (~651 kbaud) |

  At 30 ms (if the central picks the top of the range) halve these. For a BLE link, 115,200 baud is a safe sustained
  rate when the phone negotiates a large MTU; faster needs flow control or burst-only traffic.

### Reconnects

* SPP server and BLE advertising restart automatically after a client leaves.
* A unit paired to another bridge (`ATP` or PAIR button) reconnects to its mate every 5 s after the link drops, using
  the same steps as at power-up. Before, the master side stayed disconnected until a reboot.

### LEDs

The BlueSMiRF LED behaviour is unchanged. On dev kits with one addressable RGB LED, CONNECT shows blue and STATUS green.

### Flash use (core 3.0.7, DebugLevel none)

| Board | App image | App partition |
|---|---|---|
| bluesmirf-v2 | 1.92 MB | 3.75 MB (48%) |
| esp32-devkit | 1.91 MB | 1.94 MB (93%) |
| esp32s3-devkit | 1.66 MB | 1.94 MB (81%) |
| esp32c3-devkit | 1.84 MB | 1.94 MB (90%) |
| esp32c6-devkit | 1.93 MB | 1.94 MB (94%) |

The 4 MB boards keep two OTA slots so `ATU` works, which leaves little headroom. Options if a later change does not
fit: NimBLE on the BLE-only chips, or a single-slot layout without WiFi updates.

## Known limits and follow-ups

* Not verified on hardware (no flashing possible from CI). See TESTING.md.
* Firmware update TLS does not validate certificates (same as the previous updater); the SHA-256 in the release
  manifest protects against corrupted downloads, not against an attacker who can also rewrite the manifest.
* A notification the stack accepts but later fails (`ESP_GATTS_CONF_EVT` error) is not retried; BLE writes from the
  phone that overflow the RX buffer are dropped (counted as RX overruns in `ATI`).
* BLE has no pairing/encryption option yet.
* Core 3.3+/4.x and NimBLE on BLE-only chips are the next upgrades to evaluate.
