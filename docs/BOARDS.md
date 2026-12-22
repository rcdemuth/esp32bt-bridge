# Boards

All pins are defined once, in [`Firmware/BlueSMiRF-v2/src/BridgeCore/BoardTable.h`](../Firmware/BlueSMiRF-v2/src/BridgeCore/BoardTable.h).
`./build.sh <target>` selects the board (`-DBRIDGE_BOARD=...`) and the matching chip, flash size and partition table.
The host tests check every entry (pins exist on the chip, are not flash/PSRAM pins, can drive outputs, are not reused).

| Target | Board | Chip | Bluetooth | Flash layout | Binary |
|---|---|---|---|---|---|
| `bluesmirf-v2` | SparkFun BlueSMiRF v2 (WRL-24113, WRL-23287, WRL-30414) | ESP32 (ESP32-PICO-MINI-02, 8 MB flash, 2 MB PSRAM) | SPP + BLE | 8 MB, `BlueSMiRF_Partitions.csv` (2 x 3.75 MB app) | `esp32bt-bridge_bluesmirf-v2_vX.Y.bin` |
| `esp32-devkit` | ESP32 DevKit (ESP32-DevKitC with WROOM-32/32E, and clones) | ESP32 | SPP + BLE | 4 MB, `Bridge_Partitions_4MB.csv` (2 x 1.94 MB app) | `esp32bt-bridge_esp32-devkit_vX.Y.bin` |
| `esp32s3-devkit` | ESP32-S3-DevKitC-1 | ESP32-S3 | **BLE only** | 4 MB layout (runs on 4/8/16 MB) | `esp32bt-bridge_esp32s3-devkit_vX.Y.bin` |
| `esp32c3-devkit` | ESP32-C3-DevKitM-1 / DevKitC-02 | ESP32-C3 | **BLE only** | 4 MB | `esp32bt-bridge_esp32c3-devkit_vX.Y.bin` |
| `esp32c6-devkit` | ESP32-C6-DevKitC-1 | ESP32-C6 | **BLE only** | 4 MB layout (board has 8 MB) | `esp32bt-bridge_esp32c6-devkit_vX.Y.bin` |
| `<board>-nimble` | Same boards (`esp32-devkit`, `esp32s3-devkit`, `esp32c3-devkit`; none for the C6, see below) | same | **BLE only, NimBLE** | same as the board | `esp32bt-bridge_<board>-nimble_vX.Y.bin` |

The `bluesmirf-v2` image contains both BLE stacks (Bluedroid default, NimBLE with `AT-BleStack=1` in BLE-only mode).
On the 4 MB boards a second image per board carries NimBLE only, because both stacks do not fit next to two OTA slots.
A `-nimble` image is BLE only even on the original ESP32 (no Bluedroid, so no SPP), and it updates only from
`-nimble` releases. The ESP32-C6 has no NimBLE image: NimBLE-Arduino's streams cannot start there on core 3.0.7. See
[BLUETOOTH.md](BLUETOOTH.md#ble-on-nimble-optional-ble-only-mode-nimble-arduinos-nimblestreamserver).

**BLE only:** Classic Bluetooth (BR/EDR, so SPP) exists only on the original ESP32. ESP32-S3, -C3 and -C6 are
Bluetooth 5 LE only (Espressif datasheets [D2], [D3], [D4]; the ESP-IDF Bluetooth API for those chips has no Classic
section [F2]). Those builds run BLE automatically, `AT-BluetoothType=0` and `=3` are refused with a message, and the
web configurator greys them out. Android and iOS apps that speak the Nordic UART Service work; Windows "COM port over
Bluetooth" (SPP) does not.

## Pin maps

`-` = not used. CTS is an input (the host drives it low when the bridge may send); RTS is an output (the bridge drives
it low when the host may send). Both are only used with `AT-FlowControl=1`.

### SparkFun BlueSMiRF v2 (`bluesmirf-v2`)

| Function | GPIO | Notes |
|---|---|---|
| UART TX (TXO) | 1 | U0TXD, through the level shifter |
| UART RX (RXI) | 3 | U0RXD |
| CTS | 19 | External pull-up on the board |
| RTS | 22 | |
| STATUS LED | 8 | 14 when the build runs on a module without PSRAM (WROOM dev board), as in SparkFun's firmware |
| CONNECT LED | 13 | |
| PAIR button | 0 | Can be disabled with the BTN jumper |

Source: SparkFun BlueSMiRF-v2 firmware `Begin.ino` (main `d04a9b8`) and the board schematic
(`public/assets/board_files/schematic-*.pdf`). Pins are wired to level shifters/connectors, so the pin settings below
are refused on this board.

### ESP32 DevKit (`esp32-devkit`)

| Function | GPIO | Notes |
|---|---|---|
| UART TX | 1 | U0TXD, to the USB-UART bridge [A1][A2] |
| UART RX | 3 | U0RXD, to the USB-UART bridge |
| CTS / RTS | - / - | Assign with `AT-CtsPin` / `AT-RtsPin` (e.g. 18 / 19) |
| CONNECT LED | 2 | Espressif's DevKitC has no user LED [A1]; GPIO2 is the blue LED on most clones and free on the official board |
| PAIR button | 0 | BOOT button [A1] |

Out of the box the bridge talks to the PC through the USB port, which is the quickest way to test. To wire a GNSS or
other device instead, move the UART to free pins, for example `AT-UartTxPin=17`, `AT-UartRxPin=16` (free on WROOM,
used by PSRAM on WROVER [A1]). Do not use GPIO6-11 (SPI flash [A1]); GPIO34-39 are input only [A5].

### ESP32-S3-DevKitC-1 (`esp32s3-devkit`)

| Function | GPIO | Notes |
|---|---|---|
| UART TX | 43 | U0TXD, to the USB-UART bridge ("UART" USB port) [B1][B3] |
| UART RX | 44 | U0RXD [B1] |
| CTS / RTS | - / - | Assign with `AT-CtsPin` / `AT-RtsPin` |
| RGB LED | 38 | v1.1 boards [B1]. **v1.0 boards use GPIO48** [B2]: set `AT-RgbLedPin=48`. Blue = CONNECT, green = STATUS. |
| PAIR button | 0 | BOOT button (schematic [B3], silkscreen [B4]; the user guide does not name it) |

Build: `PSRAM=opi` (DevKitC-1 modules are N8R8 / N16R8 with octal PSRAM [B1][B2]; boards without PSRAM still boot),
USB CDC on boot disabled so `Serial0` is the USB-UART port. Do not use GPIO26-32 (flash) or GPIO33-37 (octal
PSRAM [B1][B5]). The native USB port (GPIO19/20) is not used by the bridge. N32R16V modules (octal flash) need a
different flash mode and are not covered by this build.

### ESP32-C3-DevKitM-1 (`esp32c3-devkit`)

| Function | GPIO | Notes |
|---|---|---|
| UART TX | 21 | U0TXD, to the USB-UART bridge [C1][C2] (same on DevKitC-02 [C4]) |
| UART RX | 20 | U0RXD |
| CTS / RTS | - / - | Assign with `AT-CtsPin` / `AT-RtsPin` |
| RGB LED | 8 | [C1]. GPIO8 is also a strapping pin; driving it after boot is fine. |
| PAIR button | 9 | BOOT button (schematic [C2]; strapping pin [D3]) |

4 MB flash in the package [C1]. Do not use GPIO12-17 (SPI flash). Single core: all bridge tasks run on core 0.

### ESP32-C6-DevKitC-1 (`esp32c6-devkit`)

| Function | GPIO | Notes |
|---|---|---|
| UART TX | 16 | U0TXD, to the USB-UART bridge [E1][E2] |
| UART RX | 17 | U0RXD |
| CTS / RTS | - / - | Assign with `AT-CtsPin` / `AT-RtsPin` |
| RGB LED | 8 | [E1]. Strapping pin. |
| PAIR button | 9 | BOOT button (schematic [E2]) |

8 MB flash, no PSRAM [E1]; built with the 4 MB layout. Do not use GPIO24-30 (SPI flash). The second USB-C port
(native USB, GPIO12/13 [E1]) is not used by the bridge. Single core.

## Runtime pin settings (generic boards)

| Setting | Meaning |
|---|---|
| `AT-UartTxPin`, `AT-UartRxPin` | Bridge UART pins. Applied when command mode is left (`ATX`), no reboot. |
| `AT-CtsPin`, `AT-RtsPin` | Flow control pins. Applied at reboot. |
| `AT-StatusLedPin`, `AT-ConnectLedPin` | Plain LEDs (active high). Applied at reboot. |
| `AT-RgbLedPin` | Addressable RGB LED data pin. Applied at reboot. |
| `AT-PairButtonPin` | PAIR button (active low, internal pull-up). Applied at reboot. |

Values: a GPIO number, `254` = not used, `255` = board default. Pins that do not exist, are flash/PSRAM pins, or
cannot drive an output (for outputs) are refused. `ATI` shows the pins in use. `AT-SerialSpeed` (300 to 5,000,000
baud) is also applied on `ATX`. Remember `ATW` to keep the settings after a reboot.

## Adding a board

1. Add a `BRIDGE_BOARD_*` number and a `BOARDS[]` entry in `BoardTable.h` (pins from the vendor's documentation).
2. Add the chip check in `boards.h` and a case in `board_config()` in `build.sh` (FQBN, partitions, flash size).
3. Add the target to `BOARD_TARGETS` in `build.sh` and to the matrix in `.github/workflows/build-firmware.yml`.
4. `./build.sh test` checks the new pins.

## Sources

Espressif documentation (checked 2026-12-22):

* [A1] ESP32-DevKitC V4 user guide: https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32/esp32-devkitc/user_guide.html
* [A2] ESP32-DevKitC V4 schematic: https://dl.espressif.com/dl/schematics/esp32_devkitc_v4_sch.pdf
* [A5] ESP-IDF GPIO (ESP32): https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/gpio.html
* [B1] ESP32-S3-DevKitC-1 v1.1 user guide: https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html
* [B2] ESP32-S3-DevKitC-1 v1.0 user guide: https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.0.html
* [B3] ESP32-S3-DevKitC-1 v1.1 schematic: https://dl.espressif.com/dl/schematics/SCH_ESP32-S3-DevKitC-1_V1.1_20221130.pdf
* [B4] ESP32-S3-DevKitC-1 v1.1 PCB layout: https://dl.espressif.com/dl/schematics/PCB_ESP32-S3-DevKitC-1_V1.1_20220429.pdf
* [B5] ESP-IDF GPIO (ESP32-S3): https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/gpio.html
* [C1] ESP32-C3-DevKitM-1 user guide: https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32c3/esp32-c3-devkitm-1/user_guide.html
* [C2] ESP32-C3-DevKitM-1 schematic: https://dl.espressif.com/dl/schematics/SCH_ESP32-C3-DEVKITM-1_V1_20200915A.pdf
* [C4] ESP32-C3-DevKitC-02 user guide: https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32c3/esp32-c3-devkitc-02/user_guide.html
* [E1] ESP32-C6-DevKitC-1 user guide: https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32c6/esp32-c6-devkitc-1/user_guide.html
* [E2] ESP32-C6-DevKitC-1 schematic: https://dl.espressif.com/dl/schematics/esp32-c6-devkitc-1-schematics_v1.4.pdf
* [D2] ESP32-S3 datasheet: https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf
* [D3] ESP32-C3 datasheet: https://www.espressif.com/sites/default/files/documentation/esp32-c3_datasheet_en.pdf
* [D4] ESP32-C6 datasheet: https://www.espressif.com/sites/default/files/documentation/esp32-c6_datasheet_en.pdf
* [F2] ESP-IDF Bluetooth API index (compare esp32 with esp32s3/esp32c3/esp32c6): https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/bluetooth/index.html

SparkFun: BlueSMiRF v2 hookup guide, hardware overview (ESP32-PICO-MINI-02, 8 MB flash, 2 MB PSRAM):
https://docs.sparkfun.com/SparkFun_BlueSMiRF-v2/
