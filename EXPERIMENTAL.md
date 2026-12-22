# Experimental branch: experimental/blenus-serial

**Status: builds and passed CI as PR #4 (2026-12-22, merge 9aa5fc9); unmaintained.** Not tested on hardware.
Kept so anyone can pick it up. Main switched to the ESP32_BleSerial library (BleBufferedSerial) because the project
does not maintain in-house BLE code.

This is the PR #4 firmware with `src/BleNus/BleNusSerial`, a Nordic UART Service serial port written for this repo on
the core's Bluedroid BLE library. Compared with ESP32_BleSerial 3.0.1 BleBufferedSerial it offers:

* backpressure instead of drops: `write()` waits for TX buffer space (configurable, `AT-BleWriteTimeoutMs`) and the
  bridge holds data in its serial buffer / RTS, instead of a 10-packet queue that drops when full;
* works at the default ATT MTU of 23 (BleBufferedSerial sends nothing below MTU 50); local MTU 517;
* pacing by controller buffers (`esp_ble_get_cur_sendable_packets_num`) and GATT congestion events instead of a fixed
  20 ms per notification;
* connection parameters inside Apple's guidelines, LE data length 251, 2M PHY on Bluetooth 5 chips;
* working disconnect and link statistics in `ATI`.

For a NimBLE version of the same design see experimental/ble-nimble-wip (unfinished).
