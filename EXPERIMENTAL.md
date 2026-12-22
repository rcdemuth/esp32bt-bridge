# Experimental branch: experimental/ble-nimble-wip

**Status: unfinished, not compiled, unmaintained.** Snapshot of work in progress on 2026-12-22, kept so anyone can
pick it up. Main does not use this code (project rule: BLE comes from maintained libraries, not in-house code).

What is here, on top of main @ 9aa5fc9 (PR #4):

* `src/BleNus/BleSerialBase` - stack-independent Nordic UART Service serial port: RX/TX stream buffers, `write()` with
  backpressure (waits for buffer space instead of dropping), one TX task that sends MTU-3 byte notifications and
  retries what the stack refuses, link statistics.
* `src/BleNus/BleNusSerial` - Bluedroid adapter (pacing by controller buffers and GATT congestion events, works at
  MTU 23, local MTU 517, connection parameters inside Apple's guidelines, DLE 251, 2M PHY on BT5 chips).
* `src/BleNus/BleNimbleSerial` - NimBLE adapter (h2zero NimBLE-Arduino 2.6.1): pacing by NimBLE's own flow control
  (no mbuf / BLE_HS_ENOMEM = retry), same service, name and behaviour.
* `src/BridgeCore/BleStackConfig.h`, `AT-BleStack` (0 Bluedroid, 1 NimBLE, BLE-only mode, applied at boot),
  settings layout 3 with layout 2 migration, `-nimble` build targets in `build.sh`, per-stack OTA ids and a `Stack`
  field in the release manifest (tools/make_ota_manifest.py + tests).

Known gaps when this snapshot was taken: not compiled yet; docs, CI matrix, release workflow and web configurator not
updated for the NimBLE targets; no review; nothing tested on hardware.

Link experiment that motivated it (done before the snapshot): on core 3.0.7 the core's Bluedroid (BLE +
BluetoothSerial) and NimBLE-Arduino 2.6.1 link into one ESP32 image without duplicate symbols when NimBLE is used from
its own .cpp file; the only overlap is TinyCrypt, used in libbt.a only by ESP BLE Mesh. See also
experimental/blenus-serial for the PR #4 state with BleNusSerial alone.
