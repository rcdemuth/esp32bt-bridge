esp32bt-bridge
===========================================================

A serial <-> Bluetooth bridge for ESP32 boards, based on the [SparkFun BlueSMiRF v2](https://www.sparkfun.com/sparkfun-bluesmirf-v2.html)
firmware with the Bluetooth stack of [SparkFun RTK Everywhere](https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware) v3.5.

* **Bluetooth:** Classic SPP, BLE (Nordic UART Service), or both at once. ESP32 Arduino core 3.0.7.
  See [docs/BLUETOOTH.md](docs/BLUETOOTH.md).
* **Boards:** SparkFun BlueSMiRF v2 (primary), ESP32 DevKit, ESP32-S3, ESP32-C3, ESP32-C6 (the last three are BLE
  only). Pins in one table, overridable at runtime. See [docs/BOARDS.md](docs/BOARDS.md).
* **Same AT command interface** as the BlueSMiRF (`$$$`, `AT?`, `AT-Param=value`, ...), plus `ATH` (disconnect),
  `ATI` (status) and `ATK` (forget bonds).
* **Firmware updates** over WiFi (`ATU`) from this repository's [GitHub Releases](https://github.com/rcdemuth/esp32bt-bridge/releases),
  TLS-checked against pinned GitHub root CAs.
* **BLE** from maintained libraries (ESP32_BleSerial BleBufferedSerial on Bluedroid; optional NimBLE through BLE
  Serial - NUS). Experimental, unmaintained branches with in-house BLE code (backpressure instead of drops, works at
  MTU 23, pacing by controller buffers, a NimBLE adapter) are open to anyone who wants to take them on:
  [`experimental/blenus-serial`](https://github.com/rcdemuth/esp32bt-bridge/tree/experimental/blenus-serial),
  [`experimental/ble-nimble-wip`](https://github.com/rcdemuth/esp32bt-bridge/tree/experimental/ble-nimble-wip).

| Doc | Contents |
|---|---|
| [docs/BLUETOOTH.md](docs/BLUETOOTH.md) | Old vs new Bluetooth stack, design choices, modes, flow control, throughput |
| [docs/BOARDS.md](docs/BOARDS.md) | Pin maps per board and their sources, runtime pin settings, adding a board |
| [docs/UPSTREAMS.md](docs/UPSTREAMS.md) | Source and version of every part |
| [docs/TESTING.md](docs/TESTING.md) | What CI checks, on-hardware checklist, making a release |
| [CHANGELOG.md](CHANGELOG.md) | What changed |

## Build

One command, on Linux/macOS/WSL or in a GitHub Codespace (the devcontainer installs everything):

```
./build.sh                    # SparkFun BlueSMiRF v2 -> build/bluesmirf-v2/
./build.sh esp32c3-devkit     # one image: bluesmirf-v2, esp32-devkit, esp32s3-devkit, esp32c3-devkit, esp32c6-devkit,
                              #            or a NimBLE image: esp32-devkit-nimble ... esp32c6-devkit-nimble
./build.sh all                # every board + test sketches + host tests
./build.sh test               # host tests only
```

`build.sh` installs arduino-cli, the ESP32 core 3.0.7 and the pinned libraries on first use. Each board folder gets
the app image (`esp32bt-bridge_<board>_vX.Y.bin`, for `ATU` or flashing at 0x10000), a full image to flash at 0x0
(`..._FULL.bin`), the bootloader/partition files and `flash_args.txt` with the esptool offsets.
`make flash PORT=/dev/ttyUSB0 TARGET=bluesmirf-v2` flashes over USB without erasing settings.

Build on a case-sensitive file system (Linux, WSL, Codespaces): the NimBLE library's `BLESerial.h` and ESP32_BleSerial's
`BleSerial.h` differ only in case.

Arduino IDE (Bluedroid only): open `Firmware/BlueSMiRF-v2/BlueSMiRF-v2.ino` with core 3.0.7, JC_Button 2.1.2,
ArduinoJson 7.4.2 and ESP32_BleSerial 3.0.1;
for the BlueSMiRF choose "ESP32 Dev Module", Flash Size 8MB, PSRAM enabled, and copy
`Firmware/BlueSMiRF_Partitions.csv` into the sketch folder as `partitions.csv`.

## Releases

Push a tag `vMAJOR.MINOR` (or run the "Release Firmware" workflow) to publish per-board binaries and the update
manifest. Devices check `https://github.com/rcdemuth/esp32bt-bridge/releases/latest/download/esp32bt-bridge-ota.json`.

---

The rest of this README is SparkFun's original product description of the BlueSMiRF v2 hardware.

SparkFun BlueSMiRF v2
===========================================================

<table class="table table-hover table-striped table-bordered">
  <tr align="center">
   <td><a href="https://www.sparkfun.com/sparkfun-bluesmirf-v2.html"><img src="https://cdn.sparkfun.com/r/600-600/assets/parts/2/4/4/3/8/24113-BlueSMiRF-ESP32-NoHeaders-Feature-NEW.jpg" alt="Product thumbnail of PTH variant"></a></td>
   <td><a href="https://www.sparkfun.com/sparkfun-bluesmirf-v2-headers.html"><img src="https://cdn.sparkfun.com/r/600-600/assets/parts/2/3/4/8/3/23287-BlueSMiRF-ESP32-WithHeaders-Feature-NEW.jpg" alt="Product thumbnail of header variant"></a></td>
   <td><a href="https://www.sparkfun.com/sparkfun-bluesmirf-v2-jst.html"><img src="https://cdn.sparkfun.com/r/600-600/assets/parts/3/2/3/2/2/30414-BlueSMiRF-V2-Feature.jpg" alt="Product thumbnail of JST variant"></a></td>
	</a>
  </tr>
  <tr align="center">
    <td><a href="https://www.sparkfun.com/sparkfun-bluesmirf-v2.html">SparkFun BlueSMiRF v2 (WRL-24113)</a></td>
    <td><a href="https://www.sparkfun.com/sparkfun-bluesmirf-v2-headers.html">SparkFun BlueSMiRF v2 - Headers (WRL-23287)</a></td>
    <td><a href="https://www.sparkfun.com/sparkfun-bluesmirf-v2-jst.html">SparkFun BlueSMiRF v2 - JST (WRL-30414)</a></td>
  </tr>
</table>



The [SparkFun BlueSMiRF v2](https://www.sparkfun.com/sparkfun-bluesmirf-v2.html), [SparkFun BlueSMiRF v2 - Headers](https://www.sparkfun.com/sparkfun-bluesmirf-v2-headers.html), and [SparkFun BlueSMiRF v2 - JST](https://www.sparkfun.com/sparkfun-bluesmirf-v2-jst.html) are wireless Bluetooth® serial links. These boards work as a wireless serial UART pipe and are a great wireless replacement for serial cables. Simply pair, connect, and transmit serial data between your TX/RX lines! Any serial stream from 2400 to 921600 baud can be passed seamlessly between two devices.

Duplex transmissions up to 921600bps are supported. What does this mean? You can throw a book at each BlueSMiRF, which will correctly buffer, transmit, and deliver the data streams, byte perfect, to both radios.

BlueSMiRF v2 has a multitude of exciting improvements over the original. The BlueSMiRF pinout is the same as previous Bluetooth Mates and USB-to-serial converters (i.e., FTDI, CH340, etc.), making it extremely easy to hook up to many common Arduino development boards and GNSS breakout boards.  The board can be connected directly with an Arduino Pro, Pro Mini, or any board with a standard 6-pin serial connector. We broke out the pins to the 1x6 header for this version of the board. You'll need to either solder a 1x6 female header or striped wires to the PTHs before being able to connect to another device. The SparkFun BlueSMiRF v2 is perfect for short-range applications up to 100ft (33m) indoors that require easy to setup, point-to-point communication.

A BlueSMiRF can be connected to a phone or computer to view data or remote control easily. Two BlueSMiRFs can also be easily connected using the onboard PAIR button. If needed, this button can be disabled by cutting the jumper on the back of the board.

We've designed the BlueSMiRF to be remotely configured from a phone using a serial terminal app. Changing the settings, such as the baud rate, flow control, and LED mode, is easily done using the simple AT command set. Additionally, Over The Air (OTA) updates using WiFi allow easy in-field firmware updates as new features are released.

The BlueSMiRF v2 has an on-board voltage regulator to power between 3.3V and 5V. Logic level shifting circuitry is included on all pins to be 3.3V to 5V tolerant. Note that you will need an RS232 to TTL converter for higher voltages. A jumper on the top of the board is also included to bypass the voltage regulator. Two built-in LEDs indicate when the BlueSMiRF is connected and when there is serial UART traffic.

**Note:** Bluetooth® classic (Serial Port Profile or SPP) is primarily supported. This Bluetooth protocol is supported on Android phones, most desktops, and laptops. BlueSMiRF also supports the BLE protocol, available on all Apple phones.

This repo houses the [BlueSMiRF v2 Hookup Guide](https://docs.sparkfun.com/SparkFun_BlueSMiRF-v2) and the firmware that runs on the SparkFun BlueSMiRF v2 product line including:

- [SparkFun BlueSMiRF v2 - PTH Pins](https://www.sparkfun.com/sparkfun-bluesmirf-v2.html)
- [SparkFun BlueSMiRF v2 - Male Header Pins](https://www.sparkfun.com/sparkfun-bluesmirf-v2-headers.html)
- [SparkFun BlueSMiRF v2 - JST-GH Connector](https://www.sparkfun.com/sparkfun-bluesmirf-v2-jst.html)


Compiled binaries of this fork are on the [esp32bt-bridge Releases page](https://github.com/rcdemuth/esp32bt-bridge/releases). (SparkFun's own binaries: [SparkFun BlueSMiRF ESP32 Firmware Binaries](https://github.com/sparkfun/SparkFun_BlueSMiRF-v2_Binaries).)



Repository Contents
-------------------

- **/.github/workflows** - YAML files used for GitHub Actions and GitHub Pages/mkdocs
- **/docs** - Online documentation files
  - **/assets** - Folder containing all the file assets used for product documentation
    - **/3d_model** - Exported 3D models from KiCad
    - **/board_files** - Copy of design files used for product documentation
    - **/component_documentation** - Datasheets and manuals for hardware components
    - **/img** - Images for product documentation
  - **/github** - Files stating how to contribute and filing issues for product
  - **/javascript** - Folder containing custom javascript used for product documentation
  - **/stylesheet** - Folder containing CSS files used forproduct documentation
- **/Firmware** - Source code for SparkFun BlueSMiRF firmware as well as various feature unit tests
- **/Hardware** - KiCad design files (.kicad_pcb, .kicad_sch)
  - **/Production** - Production panel files (.kicad_pcb)
- **/overrides** - Customization files used for product documentation
  - **/.icons** - Icons used for product documentation
  - **./partials** - Used for product documentation



Documentation
--------------

- **[Hookup Guide](http://docs.sparkfun.com/SparkFun_BlueSMiRF-v2/)** - Hookup guide for the BlueSMiRF v2
- **[Firmware Binaries](https://github.com/sparkfun/SparkFun_BlueSMiRF-v2_Binaries)** - Compiled binaries of the firmware



Repository Branch Structure
---------------------------
This repository has two long-term branches: `main` and `release_candidate`.

With respect to the firmware, `main` is a branch where only changes that are appropriate for all users are applied. Thus, following `main` means updating to normal releases, and perhaps bugfixes to those releases.

In contrast, `release_candidate` is where new code is added as it is developed.

The documentation source code is in docs/ on `main`.  It is built automatically on push and stored in the branch `gh-pages`, from which it is served at the above URL. Documentation changes are pushed directly to main.



Release Process
---------------
A release is made by merging `release_candidate` back to `main`, and then applying a tag to that commit on `main`.

A pre-release is often created using the latest stable release candidate. These binaries will have extra debug statements turned on that will not be present in a formal release, but should not affect the behavior of the firmware.

The command-line interface is also available. You’ll need to download the [RTK Firmware Binaries](https://github.com/sparkfun/SparkFun_RTK_Firmware_Binaries) repo. This repo contains the binaries but also various supporting tools including esptool.exe and the three binaries required along with the firmware (bootloader, partitions, and app0).



## Updating Firmware From CLI
Because it's much easier to use, we recommend the OTA firmware update process. If that fails for some reason, you can use the CLI method. For more information, check out the tutorial under the section [Firmware Update](https://docs.sparkfun.com/SparkFun_BlueSMiRF-v2/firmware_update/).



Product Versions
----------------

- [WRL-24113](https://www.sparkfun.com/sparkfun-bluesmirf-v2.html) - Initial release, PTH version
- [WRL-23287](https://www.sparkfun.com/sparkfun-bluesmirf-v2-headers.html) - Initial release, Header version
- [WRL-30414](https://www.sparkfun.com/sparkfun-bluesmirf-v2-jst.html) - Initial release, JST version



License Information
-------------------
This product is ***open source***!  Please feel free to [contribute](https://docs.sparkfun.com/SparkFun_BlueSMiRF-v2/github/contribute/) to both the firmware and documentation.

Various bits of the code have different licenses applied. Anything SparkFun wrote is beerware; if you see me (or any other SparkFun employee) at the local, and you've found our code helpful, please buy us a round!

Please use, reuse, and modify these files as you see fit. Please maintain attribution to SparkFun Electronics and release anything derivative under the same license.

Distributed as-is; no warranty is given.

- Your friends at SparkFun.
