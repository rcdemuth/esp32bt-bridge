# Bluetooth stack

What the Bluetooth stack was before this fork's work, what it is now, and why each piece was chosen.
Sources and versions of every part: [UPSTREAMS.md](UPSTREAMS.md). Pins: [BOARDS.md](BOARDS.md).
How to check it on hardware: [TESTING.md](TESTING.md).

**Project rule (Robert, 2026-12-22): no in-house BLE library.** BLE comes from existing, maintained libraries used as
normal pinned dependencies (installed by `build.sh`, never copied into `src/` or edited). This repository only adapts
them to the bridge (`bluetoothSelect.h`, `bluetoothNimble.cpp`). Earlier in-house BLE code is kept on experimental
branches, see [the end of this page](#experimental-branches).

Nothing on this page has been verified on hardware yet. Every target compiles in CI and the host tests pass.
Throughput figures are arithmetic from protocol and library parameters, not measurements.

## Summary

| | SparkFun BlueSMiRF-v2 v1.1 (this repo before PR #4) | Now |
|---|---|---|
| ESP32 Arduino core | 2.0.11 (failed on 3.x) | **3.0.7** (ESP-IDF 5.1), the core SparkFun RTK Everywhere v3.5 builds with |
| Classic SPP | SparkFun's BlueSMiRF copy of BluetoothSerial (core 2.0.x era) | **RTK Everywhere v3.5 copy** of BluetoothSerial (core 3.0.7 based) + small patches |
| BLE (default, Bluedroid) | ESP32_BleSerial 1.0.4 `BleSerial` | **ESP32_BleSerial 3.0.1 `BleBufferedSerial`**, wired as RTK Everywhere v3.5 does |
| BLE (optional, NimBLE) | none | **NimBLE-Arduino 2.6.1 `NimBLEStreamServer`** (the library's own stream class), BLE-only mode |
| Radio modes | SPP **or** BLE (`AT-BluetoothType` 0/1) | SPP, BLE, off, **SPP + BLE at once** (0/1/2/3) |
| BLE LED | ESP32_BleSerial 2.0.1's `begin(name)` drove GPIO13 (the BlueSMiRF CONNECT LED) | `led_pin` -1 (as RTK Everywhere since v2.1) |
| BLE disconnect | No-op | Works (`ATH`), through the libraries' public API |
| Boards | BlueSMiRF only | Board table: BlueSMiRF v2, ESP32 DevKit, ESP32-S3, -C3, -C6 (+ NimBLE images) |
| Firmware updates | `raw.githubusercontent.com/sparkfun/...` without certificate checks | GitHub Releases of **rcdemuth/esp32bt-bridge**, pinned root CAs, per-board and per-stack image, SHA-256 checked |

## The old stack

The SparkFun BlueSMiRF-v2 firmware (v1.1, last firmware change upstream 2026-09-22) was written for core 2.0.x with
its own copy of the core's `BluetoothSerial` (runtime SPP queue sizes, connect timeouts) and ESP32_BleSerial for BLE,
one radio type at a time. SparkFun never moved it to core 3.x. Commit a6f42ec (2026-10-18) started porting the BLE
handling from RTK Everywhere v2.x (polled `bluetoothUpdate()`, SPP-only PIN setup); that part is kept.

## The new stack

```
             UART (Serial0)                         Bluetooth
  host  <-->  serialReadTask  -> serialReceiveBuffer -> btWriteTask -> bluetoothWrite() --+--> SPP: BluetoothSerial (RTKE copy)
              serialWriteTask <- serialTransmitBuffer <- btReadTask <- bluetoothRead()  <-+--> BLE: BleBufferedSerial (Bluedroid)
                                                                                           |    or NimBLEStreamServer (NimBLE)
```

The bridge tasks, buffers, escape sequences and AT command interface are the BlueSMiRF ones. Only the transports
below `bluetoothRead()` / `bluetoothWrite()` and the radio state machine (`Bluetooth.ino`) changed.

### ESP32 Arduino core 3.0.7

RTK Everywhere v3.5 (released 2026-12-07, its latest release) builds with core 3.0.7. Its BluetoothSerial copy matches
that core's Bluedroid binaries. Newer cores exist (4.0.0), but they change ESP-IDF and the BLE library; that is a
separate step after RTK Everywhere makes it.

### Classic Bluetooth (SPP): RTK Everywhere's BluetoothSerial

`src/BluetoothSerial/` is RTK Everywhere v3.5's copy (core 3.0.7's library plus SparkFun's runtime queue sizes, PSRAM
queues, ACL tracking, `memrelease(mode)`). Patches, all marked `esp32bt-bridge` in the file header: BlueSMiRF
connect/scan timeouts; `log_e` instead of `Serial.printf` for "RX Full" (Serial is the bridged UART); a server
security setter for pairing mode 1; an initialized bond count in `deleteAllBondedDevices()`; not compiled in
NimBLE-only images. SPP is not BLE, so the "no in-house BLE" rule does not apply to it; it is RTK Everywhere's code.

### BLE on Bluedroid (default): ESP32_BleSerial BleBufferedSerial

Used exactly as RTK Everywhere v3.5 `bluetoothSelect.h` does: `BTLESerial` derives from `BleBufferedSerial`,
`begin(name, service, rx, tx, -1)` with the Nordic UART Service UUIDs and `led_pin` -1, the library's default queue
(10 packets), TX timeout (200 ms) and notify delay (20 ms). RTK Everywhere installs `sparkfun/ESP32_BleSerial` from git
without a version; that fork's code is identical to **ESP32_BleSerial 3.0.1** on the Arduino Library Manager
(upstream merged SparkFun's changes), which `build.sh` pins.

Wiring details (all through public API, the library is not modified):
* Connect/disconnect: the library's `setConnectCallback()`, plus the 100 ms `connected()` poll in `bluetoothUpdate()`.
* `ATH`: the library has no disconnect call; `BleSerialServer::getInstance().Server` (public) is the Arduino
  `BLEServer`, and `disconnect(getConnId())` drops the client.
* `ATI` shows what the library exposes: connected or not, and its packet size (`maxBleTransferSize()`, peer MTU - 5).

**Known limits of BleBufferedSerial 3.0.1, and why they are fine at GNSS data rates:**

| Limit | Effect |
|---|---|
| A 10-packet send queue; when it is full, `flush()` logs "BLE queue full, dropping packet" and the packet is lost. `write()` still reports every byte as written. | Bursts larger than 10 packets that arrive faster than the queue drains are lost (10 x 180 B = 1.8 KB at iOS's usual MTU 185). There is no backpressure to the UART/RTS on BLE. |
| `write()` sends nothing until the peer MTU is 55 or more (it checks MTU - 5 >= 50). | A central that never asks for a larger MTU receives nothing. iOS (185) and SW Maps/nRF Connect on Android (247 or more) negotiate larger MTUs. The firmware counts such bytes as "not accepted" in `ATI`. |
| After each notification the send task waits 20 ms. | At most one packet per 20 ms: 9,000 B/s at MTU 185, about 12,100 B/s at MTU 247, 25,600 B/s at MTU 517. |
| The packet size is cached and reset only in the library's disconnect handler, and the Arduino BLE server removes the client after that handler runs. A write running while a client leaves can cache the old client's size again; the next client then gets packets sized for the old MTU, which the Arduino BLE library truncates. | Needs a phone to disconnect in the middle of a write. The adapter writes one packet at a time and stops as soon as the library's disconnect callback has run, which narrows the window for the bridge's writes; the library's own send task can still hit it, and the adapter cannot reset the private cache. If a session ever delivers garbled data, disconnecting (`ATH`) resets it. Worth reporting upstream. |
| The TX characteristic also has the "write without response" property. | RTK Everywhere removes it with a `sed` on the installed library ("remove the BLE multiple write characteristics"); this repo does not edit libraries. Apps that write corrections to the RX characteristic (the NUS rule) are not affected. |

GNSS NMEA output is a few hundred bytes per epoch: roughly 250 B/s at 1 Hz for GGA+RMC+GSA+VTG, 1.2 KB/s at 1 Hz with
full multi-constellation GSV, 6 KB/s at 5 Hz with everything. That is well inside 9-12 KB/s. Full GSV output at
10 Hz (about 12 KB/s) is at the limit: reduce GSV, use SPP, or use the NimBLE option. RTCM corrections go the other way
(phone -> bridge), which these limits do not affect.

### BLE on NimBLE (optional, BLE-only mode): NimBLE-Arduino's NimBLEStreamServer

For BLE-only operation the firmware can use NimBLE instead of Bluedroid. The only library is **NimBLE-Arduino 2.6.1**
(h2zero, Apache-2.0, tag dated 2026-12-20), pinned in `build.sh` and used unmodified. Its own **`NimBLEStreamServer`**
class (`src/NimBLEStream.h/.cpp`) does the serial part (Robert's choice, 2026-12-22: it ships with NimBLE-Arduino
itself, so no extra wrapper library). The class is new: it first shipped in NimBLE-Arduino 2.4.0 (2026-03-20), and
2.5.0 to 2.6.1 changed it only slightly (Arduino header detection, the `availableForWrite()` signature). This
repository has not seen it tested on hardware with GNSS apps; TESTING.md step 4N does that.

**How the Nordic UART Service is built** (`bluetoothNimble.cpp`, NimBLE-Arduino calls only):

| Attribute | UUID | Properties | Stream attached |
|---|---|---|---|
| Service | `6E400001-B5A3-F393-E0A9-E50E24DCCA9E` | | |
| RX (phone -> bridge UART) | `6E400002-B5A3-F393-E0A9-E50E24DCCA9E` | Write, Write Without Response | receive-only `NimBLEStreamServer`, `begin(rx, 0, 4096)` |
| TX (bridge UART -> phone) | `6E400003-B5A3-F393-E0A9-E50E24DCCA9E` | Notify (NimBLE adds the CCCD) | send-only `NimBLEStreamServer`, `begin(tx, 2048, 0)` |

The glue creates the service and both characteristics itself with `NimBLEServer::createService()` and
`createCharacteristic()`, then attaches one stream to each with `begin(NimBLECharacteristic*, txBufSize, rxBufSize)`.
It does not use `begin(svcUuid, chrUuid)`: that overload creates a single characteristic for both directions, which
is not the NUS layout GNSS apps look for (the library's example also uses 6E400002 for both).

Checked in the 2.6.1 source before relying on it:
* `begin(chr, txBufSize, rxBufSize)` creates an RX buffer only if the characteristic has Write or Write Without
  Response, and a TX buffer only if it has Notify. So the RX stream has no TX buffer and the TX stream no RX buffer.
* `ready()`: a receive-only stream is ready as soon as it has begun (no subscriber needed), so `pushRx()` stores every
  write from the phone. A send-only stream is ready only while a client is subscribed: `onSubscribe` stores the
  subscriber's connection handle and clears it on unsubscribe; on disconnect NimBLE reports the end of the
  subscription (`BLE_GAP_SUBSCRIBE_REASON_TERM`, from `ble_gatts_connection_broken()`) before it deletes the
  connection, and `ready()` also checks that the connection still exists (`ble_gap_conn_find()`). One subscriber at a
  time; the firmware allows one connection.
* `write()` returns the bytes copied into the TX buffer: 0 until a client subscribes, fewer than requested when the
  buffer is full. The NimBLE host task sends the buffer as notifications of the **negotiated** MTU - 3 (so it works
  at MTU 23). When NimBLE is out of buffers (`BLE_HS_ENOMEM`, or 2 or fewer free mbufs) it keeps the data and retries
  after 5 ms. Data the stack refuses for another reason stays queued until the next write.
* `pushRx()` calls the overflow callback when a write from the phone does not fit. The ring buffer lock is a FreeRTOS
  recursive mutex, so the callback can read `available()`.
* `NimBLEStreamServer::flush()` is not called from the bridge tasks: it sends from the calling task while the
  library's drain event may send from the NimBLE host task, which could send the same bytes twice. The glue's
  `flush()` (used before `ATH`) waits until the TX buffer is empty instead, up to `AT-BluetoothTimeout`. The library's
  `flush()` is called once, in the disconnect callback (NimBLE host task, when the stream can no longer send), to
  discard data queued for a client that left so the next one does not start with stale GNSS data.
* While the stream is full, the bridge retries every 5 ms, the library's own retry interval.

**Buffer sizes and RX overflow policy:**
* **TX 2,048 bytes** (bridge UART -> phone): four of the bridge's 512-byte frames, about eight full notifications at
  MTU 247, and one epoch of full multi-constellation NMEA at 1 Hz (about 1.2 KB). Whatever the stream does not accept
  stays in the bridge's own `serialReceiveBuffer` and is retried while the client is subscribed
  (`bluetoothBleWrite()`), so the UART side gets **backpressure instead of drops**, and with `AT-FlowControl=1` RTS.
  A larger stream buffer would only add latency.
* **RX 4,096 bytes** (phone -> bridge UART, RTCM corrections): the same size as ESP32_BleSerial's receive buffer on
  Bluedroid. `btReadTask` moves it to the UART buffers continuously, so it only has to absorb a burst of corrections.
* **RX overflow: drop the oldest buffered bytes** (`setRxOverflowCallback` returning `DROP_OLDER_DATA`). That is what
  ESP32_BleSerial's ring buffer does on Bluedroid, newer corrections are worth more than older ones, and an overflow
  breaks an RTCM frame either way (the receiver discards it on its CRC). The library default (`DROP_NEW_DATA`) would
  drop the whole new write instead. Dropped bytes are counted and shown by `ATI`.

**Same behavior as the Bluedroid mode:**

| | Bluedroid (BleBufferedSerial) | NimBLE (NimBLEStreamServer glue) |
|---|---|---|
| Device name | Broadcast name (`...-BLE`), in the scan response | Same |
| Advertising | NUS UUID and connection interval range 0x12-0x40; restarts after a disconnect | Same |
| Pairing | None (`AT-BluetoothPairingMode` applies to SPP) | None: NimBLE defaults, no bonding, no MITM, no I/O (Just Works if a phone asks) |
| MTU offered | 517 (ESP-IDF 5.1 Bluedroid default local MTU, `GATT_MAX_MTU_SIZE` in `gatt_main.c` at the IDF commit core 3.0.7 is built from) | 515 (`CONFIG_BT_NIMBLE_ATT_PREFERRED_MTU` in `build.sh`) |
| Largest packet | 512 bytes (the library caps packets at `ESP_GATT_MAX_ATTR_LEN`) | 512 bytes both ways (MTU 515 - 3). NimBLE rejects writes longer than 512 bytes, the attribute size limit, so a phone at MTU 517 writing 514 bytes without response would lose them silently; offering 515 keeps every write within the limit |
| Data below MTU 55 | None | Yes, MTU - 3 per notification |
| Connection state, CONNECT LED | Library connect callback | `NimBLEServerCallbacks::onConnect` / `onDisconnect` |
| `ATH` | Arduino `BLEServer::disconnect()` | `NimBLEServer::disconnect()` |
| `ATI` | Connected, packet size | Connected, subscribed, MTU, TX queued, RX waiting, RX bytes dropped |
| TX buffer full | Packet dropped (`write()` reports every byte) | `write()` returns fewer bytes; the bridge retries (backpressure) |
| RX buffer | 4,096 bytes, overwrites the oldest | 4,096 bytes, drops the oldest |

Libraries considered and not used:
* **afpineda/NuS-NimBLE-Serial 4.2.1**: licensed Creative Commons Attribution 4.0, not a software license; not added
  (Robert, 2026-12-22). Its `write()` also chunks by `NimBLEDevice::getMTU()`, NimBLE's *preferred* MTU, not the
  negotiated one.
* **uutzinger "BLE Serial - NUS" 2.2.0** (MIT): an earlier revision of PR #5 used it; replaced by NimBLE-Arduino's
  own `NimBLEStreamServer` on Robert's direction (no wrapper library on top of NimBLE-Arduino).
* **senseshift/arduino-ble-serial 1.2.2** (MIT): `write()` sets the characteristic value without chunking; not a
  bridge transport.

#### Runtime or build-time choice

Tested on core 3.0.7: the core's Bluedroid (BLE library + BluetoothSerial) and NimBLE-Arduino 2.6.1 link into one
ESP32 image without duplicate symbols when NimBLE is only included from its own source file (their headers cannot be
combined in one file). The only symbols both define are TinyCrypt's, which `libbt.a` uses only for ESP BLE Mesh; the
firmware does not use Mesh, so those objects are never linked. So:

* **`bluesmirf-v2` image: both stacks, chosen at boot.** `AT-BleStack` (0 = Bluedroid, default; 1 = NimBLE) applies
  when `AT-BluetoothType=1` (BLE only), after `ATW` + `ATZ`. The 3.75 MB app slots have room (see sizes below).
* **4 MB boards: separate `-nimble` images** (`esp32-devkit-nimble`, `esp32s3-devkit-nimble`, `esp32c3-devkit-nimble`).
  They contain only NimBLE, so they are BLE only (no SPP even on the original ESP32). A dual-stack image would not
  fit next to two OTA slots there.
* **ESP32-C6: no NimBLE image.** On the C6, core 3.0.7's Bluetooth library supplies NimBLE's operating-system layer
  (`CONFIG_BT_LE_CONTROLLER_NPL_OS_PORTING_SUPPORT`), and NimBLE-Arduino 2.6.1 sizes its mutex pool at 4
  (`na_npl_freertos_mempool_init()` in `npl_os_freertos.c`). The NimBLE host takes 3 or 4 of them (`ble_hs_mutex`,
  `ble_hs_hci_mutex`, `preempt_done_mutex`, `adv_list_lock`) and every `NimBLEStreamServer` buffer needs one more, so
  the two NUS streams cannot start (the library's own single two-way stream needs two as well). Changing that count
  means editing the library, which this repository does not do. The C6 runs BLE on Bluedroid; `AT-BleStack=1` is
  refused there with a pointer to this section. The ESP32, S3 and C3 use plain FreeRTOS mutexes and are not
  affected. Found by reading the source and the linked C6 image; not seen on hardware.

Mode rules (refuse, with a message):
* `AT-BleStack=1` while `AT-BluetoothType` is not 1: refused, "NimBLE runs only in BLE-only mode. Set
  AT-BluetoothType=1 first, then AT-BleStack=1."
* `AT-BluetoothType=0` or `3` while `AT-BleStack=1`: refused, "SPP needs the Bluedroid stack. Set AT-BleStack=0 first."
* A NimBLE-only image refuses `AT-BluetoothType=0/3` and `AT-BleStack=0` ("install the standard image").
* A stored combination that cannot run (for example restored from an older image) starts on Bluedroid, and `ATI` says
  `AT-BleStack=1 (NimBLE) is ignored`.

Firmware updates keep the stack: NimBLE-only images update from the manifest entry `<board>-nimble`, the others from
`<board>`, and each manifest entry also names its stacks (`Stack`: `Bluedroid`, `NimBLE`, `Bluedroid+NimBLE`), which
the updater checks. The release tooling refuses to write a `-nimble` entry for an image with Bluedroid or the reverse.

#### Should NimBLE be the default on S3/C3?

Those chips are BLE only, so NimBLE loses nothing there. The `-nimble` images are smaller (table below) and leave more
RAM. It is not the default: Robert decides after the hardware test (TESTING.md step 4N). The C6 has no NimBLE image
(above).

### Sizes (core 3.0.7, DebugLevel none)

App image (the `.bin` used for updates, in bytes, and share of the app slot) and static RAM (`.data` + `.bss`, as
reported by the build), from `build/<image>/size.txt` of the build for this change. Heap used at runtime by each
stack can only be measured on hardware (`ATI` prints free heap; TESTING.md).

| Board | Image | BLE stacks | App image (of app slot) | Static RAM (bytes) |
|---|---|---|---|---|
| BlueSMiRF v2 | `bluesmirf-v2` | Bluedroid + NimBLE | 2,041,408 (52%) | 73,044 |
| ESP32 DevKit | `esp32-devkit` | Bluedroid | 1,921,696 (95%) | 66,388 |
| ESP32 DevKit | `esp32-devkit-nimble` | NimBLE | 1,372,656 (68%) | 61,784 |
| ESP32-S3-DevKitC-1 | `esp32s3-devkit` | Bluedroid | 1,677,728 (83%) | 68,468 |
| ESP32-S3-DevKitC-1 | `esp32s3-devkit-nimble` | NimBLE | 1,275,712 (63%) | 53,752 |
| ESP32-C3-DevKitM-1 | `esp32c3-devkit` | Bluedroid | 1,850,832 (91%) | 61,564 |
| ESP32-C3-DevKitM-1 | `esp32c3-devkit-nimble` | NimBLE | 1,375,312 (68%) | 46,844 |
| ESP32-C6-DevKitC-1 | `esp32c6-devkit` | Bluedroid | 1,942,576 (96%) | 65,620 |

For the BlueSMiRF, single-stack builds of the same code (measurement only, not published) are 1,937,232 bytes /
66,452 bytes static RAM (Bluedroid only) and 1,391,168 / 61,864 (NimBLE only): carrying NimBLE as a runtime option
costs 104,176 bytes of flash and 6,592 bytes of static RAM in the 8 MB image. On the 4 MB boards the NimBLE images are
402,016 (S3) to 549,040 (ESP32) bytes smaller and use 4,604 (ESP32) to 14,720 (C3) bytes less static RAM. On top of
that, the NimBLE glue allocates its two stream buffers (6 KB) from the heap once at start.

### Radio modes

`AT-BluetoothType` keeps the SparkFun values and adds one:

| Value | Mode | Chips |
|---|---|---|
| 0 | SPP only (Android, Windows, Linux, macOS serial ports) | ESP32 (Bluedroid images) |
| 1 | BLE only, name gets `-BLE` suffix as before (iOS, Android BLE apps). Bluedroid, or NimBLE with `AT-BleStack=1` | all |
| 2 | Off | all |
| 3 | SPP + BLE at the same time, one name for both, Bluedroid | ESP32 (Bluedroid images) |

Default: **3 (SPP + BLE)** on ESP32 boards (as RTK Everywhere; Robert confirmed for the BlueSMiRF), **1 (BLE)** on
ESP32-S3/C3/C6 and NimBLE-only images. Units upgraded from v1.x keep their stored type. Mode changes apply after `ATW`
and `ATZ`.

The running mode (`ATI` shows it) can differ from the setting:
* No Classic Bluetooth on the chip or in the image: 0 and 3 are refused by the command and run as BLE if stored.
* SPP + BLE on a unit that is pairing (`ATP`, PAIR button) or paired to another bridge runs SPP only: bridge-to-bridge
  links are Classic. Pairing from SPP + BLE reboots into it.

In SPP + BLE, both clients can be connected at once. Data from either goes to the UART (BLE read first, as RTK
Everywhere); UART data goes to both. SPP sets the pace; BLE takes what BleBufferedSerial accepts.

### SDP and the Apple accessory record (not ported, on purpose)

RTK Everywhere publishes an Apple iAP2 SDP record with `esp_sdp_*`. Those functions are not in the stock core 3.0.7
`libbt.a`; RTK Everywhere replaces the core's `libbt.a` and mbedTLS libraries with its own prebuilt copies. The record
is only useful with an Apple MFi authentication coprocessor (SparkFun's private libraries), which the BlueSMiRF does
not have. The SPP service's own SDP record is created by Bluedroid as before. iOS devices use BLE.

### Pairing and security

SPP (`AT-BluetoothPairingMode`): 0 (default) Secure Simple Pairing "Just Works" + legacy PIN `AT-BluetoothPin` for
pre-2.1 hosts, as before; 1 = numeric comparison, the code is printed on the UART and accepted only if the PAIR button
is pressed within 30 s (the SPP server requires an authenticated link). `ATK` deletes all stored Classic bonds.
BLE uses no pairing or encryption on either stack (as ESP32_BleSerial and RTK Everywhere).

### Flow control, buffers and throughput

* Every byte read from the UART goes into `serialReceiveBuffer`; `btWriteTask` sends 512-byte frames, or a partial
  frame once no new byte has arrived for `AT-PartialFrameTimeoutMs`. **Default 0 (send at once)** (Robert's decision
  2026-12-22): that is how SparkFun's v1.x actually behaved, because its timer was never updated. Units migrated from
  v1.x get 0; units that ran the PR #4 pre-release builds and still have that build's default 50 get 0; any other value
  someone set is kept. A larger value groups short messages into fewer packets at the cost of latency.
* SPP: `bluetoothWrite()` returns only when the SPP library took every byte or the link dropped, so a slow link fills
  `serialReceiveBuffer` and, with `AT-FlowControl=1`, de-asserts RTS.
* BLE on Bluedroid: one write per frame into BleBufferedSerial (limits above; no backpressure).
* BLE on NimBLE: `write()` returns the bytes the stream accepted; the rest of the frame is kept and retried while
  the client is subscribed (backpressure).
* Bytes a BLE library did not take are counted in `ATI` ("not accepted by the library").
* Flow control pins are GPIOs under firmware control (`AT-CtsPin`, `AT-RtsPin` on generic boards).

Buffer sizes (defaults sized for the BlueSMiRF's PSRAM; clamped without PSRAM): UART driver RX 500 KB (16 KB),
UART -> Bluetooth `AT-SerialReceiveBufferSize` 500 KB (32 KB), Bluetooth -> UART `AT-SerialTransmitBufferSize` 500 KB
(16 KB), SPP RX queue `AT-BluetoothRxSize` 10 KB (4 KB), SPP TX queue `AT-BluetoothTxSize` 10,240 packets (512). The
BLE libraries have their own buffers (BleBufferedSerial: 4 KB RX, 10 packets TX; NimBLEStreamServer as set up here: 4 KB RX,
2 KB TX); `AT-BluetoothRxSize` and `AT-BluetoothTxSize` apply to SPP only.
The serial buffer sizes apply at boot.

Maximum rates: `AT-SerialSpeed` accepts 300 to 5,000,000 baud. The sustained rate is set by the Bluetooth link.
SparkFun specifies the BlueSMiRF v2 for "duplex transmissions up to 921600bps" over SPP; not yet measured on this
firmware (TESTING.md). BLE on Bluedroid: see the BleBufferedSerial limits above. BLE on NimBLE: bounded by the phone's
connection interval and MTU (no fixed delay per notification); to be measured.

### Reconnects

SPP server and BLE advertising restart after a client leaves. A unit paired to another bridge reconnects to its mate
every 5 s after the link drops.

### LEDs

BlueSMiRF LED behaviour is unchanged (no BLE library drives a pin). Dev kits with one addressable RGB LED: CONNECT
blue, STATUS green.

## Firmware updates: pinned GitHub root CAs

Firmware is built and downloaded only on GitHub (Robert's decision, no self-hosting). The updater (`ATC`, `ATU`)
follows `github.com/rcdemuth/esp32bt-bridge/releases/latest/download/esp32bt-bridge-ota.json` and the asset redirect,
and every TLS connection must chain to a root pinned in
[`Firmware/BlueSMiRF-v2/certs/github-roots.pem`](../Firmware/BlueSMiRF-v2/certs/github-roots.pem). The firmware
header `src/Ota/GithubRoots.h` is generated from that file (`python3 tools/github_roots.py header`; the host tests fail
if they differ). One combined CA string serves every redirect hop (core 3.0.7's `WiFiClientSecure::setCACert` parses
all certificates in it). If the certificate check fails (mbedTLS `X509_CERT_VERIFY_FAILED`), nothing is installed and the unit
prints: "TLS certificate check failed ... Update over USB or wait for a release with new certificates". Other TLS
failures (handshake timeout, connection closed, out of memory) print "TLS connection failed (network or memory error,
not a certificate problem)" instead; nothing is installed either. The SHA-256 check from the manifest stays on top.
mbedTLS in core 3.0.7 does not check certificate dates (`MBEDTLS_HAVE_TIME_DATE` off), so no clock sync is needed.

Roots (checked with openssl and against the Mozilla store, certifi 2026.11.20, on 2026-12-28):

| Root | Used by | Why pinned |
|---|---|---|
| USERTrust ECC Certification Authority | none today (github.com until December 2026) | no longer in use; kept until GitHub's change has settled ([issue #6](https://github.com/rcdemuth/esp32bt-bridge/issues/6)) |
| ISRG Root X1 | github.com (Let's Encrypt YE2 -> ISRG Root YE -> ISRG Root X2, cross-signed by X1); release-assets.githubusercontent.com, the current asset host (Let's Encrypt YR2 -> ISRG Root YR, cross-signed by X1); objects.githubusercontent.com (earlier asset host, same chain as release-assets, still checked) | in use |
| ISRG Root X2 | none today | github.com's chain already passes through X2; if the cross-sign is dropped, the chain ends at X2 |
| Sectigo Public Server Authentication Root E46, R46 | none today | Sectigo's newer ECDSA and RSA roots, in case GitHub moves back to Sectigo |
| USERTrust RSA Certification Authority | none today (see below) | Sectigo's older RSA root, same reason |

github.com also has an RSA certificate (Sectigo DV R36 -> Root R46, cross-signed by USERTrust RSA). It is served only to
clients that offer no ECDSA. The firmware's TLS client offers ECDSA, and GitHub picks the ECDSA certificate in that case.

The four backups add about 6 KB of flash (all six about 9 KB). ISRG Root YE and YR are not in the Mozilla store yet, so they are not pinned; the weekly
check will report it if GitHub's chain starts ending at one of them.

**A unit in the field only gets new pins by updating.** If GitHub moves to a root that is not pinned before a unit
updates, that unit needs one USB flash (TESTING.md). [`.github/workflows/check-github-certs.yml`](../.github/workflows/check-github-certs.yml)
runs weekly: it follows the real redirect chains (manifest URL and a real release asset, so a new asset host is
caught), identifies each host's root by matching the top issuer against the Mozilla store, and compares with the
pinned set. No change: one log line. A change: it opens an issue (saying whether devices need a new release: only if
the pinned set grew), updates the PEM and `certs/github-hosts.json`, regenerates the header, builds every target and
runs the host tests, merges the update into main through a pull request and links it in the issue. A root no host
uses any more is reported but not removed automatically (one observation from one runner is not enough to drop a
pin units may still need). A recorded host that has left GitHub's redirect chains and no longer answers is reported,
not treated as an error. If any step fails, the run opens or comments on an issue with the run link. It never
publishes a release. Opening the pull request needs the repository setting "Allow GitHub Actions to create and
approve pull requests" (Settings > Actions > General); while it is off, the tested update stays on its
`certs/update-...` branch and the issue says how to merge it.

## Known limits and follow-ups

* Not verified on hardware. See TESTING.md.
* BLE on Bluedroid has the BleBufferedSerial limits above (drops when its queue is full, nothing below MTU 55,
  20 ms per packet). Fallback if it proves unworkable: plain `BleSerial` from the same library (used by SparkFun's
  F9P firmware, SparkFun_RTK_Firmware v4.4); only after asking Robert.
* BLE has no pairing/encryption option.
* NimBLE option: `NimBLEStreamServer` is new (NimBLE-Arduino 2.4.0, March 2026) and not yet tested on hardware with
  GNSS apps. When NimBLE runs out of buffers it retries every 5 ms (fixed in the library). Not available on the
  ESP32-C6 (see above).
* `BTSerialInterface::end()` exists for the interface, but the firmware never stops Bluetooth at runtime (settings
  changes reboot). SparkFun's unused `bluetoothStop()` was removed: it deleted the bridge tasks while they could hold
  library locks.
* Debug builds (`DEBUG_LEVEL=error` or higher) let library `log_e` messages reach UART0, which is the bridged UART.
  Release builds use `none`.
* Core 3.3+/4.x: later.

## Experimental branches

Two branches keep BLE code written for this repository before the "no in-house BLE library" rule. They are
**experimental and unmaintained**, will not be deleted, and are open to anyone who wants to take them on:

* [`experimental/blenus-serial`](https://github.com/rcdemuth/esp32bt-bridge/tree/experimental/blenus-serial): the
  PR #4 firmware with `BleNusSerial` (Bluedroid). Built and passed CI. Offers backpressure instead of drops, works at
  MTU 23, pacing by the controller's free buffers and GATT congestion instead of a fixed delay, Apple-compliant
  connection parameters, DLE 251, 2M PHY on Bluetooth 5 chips, and link statistics.
* [`experimental/ble-nimble-wip`](https://github.com/rcdemuth/esp32bt-bridge/tree/experimental/ble-nimble-wip): the
  same design split into a stack-independent base plus Bluedroid and NimBLE adapters (NimBLE option with pacing by
  NimBLE's own flow control). Unfinished, never compiled.
