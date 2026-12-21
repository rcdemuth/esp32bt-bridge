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


For compiled binaries of the firmware, please see [SparkFun BlueSMiRF ESP32 Firmware Binaries](https://github.com/sparkfun/SparkFun_BlueSMiRF-v2_Binaries).



esp32bt-bridge: what this repo adds
-----------------------------------
This repo is part of a DIY GNSS tool builder built on the SparkFun RTK ecosystem. It is based on the SparkFun BlueSMiRF v2 firmware and hardware, with local changes and a React companion app. Each part comes from a specific SparkFun upstream. The mapping, and the upstream commit or tag each part is synced to, is in **[docs/UPSTREAMS.md](docs/UPSTREAMS.md)**. Repo-level changes are in **[CHANGELOG.md](CHANGELOG.md)**.

Building the firmware
---------------------
### GitHub Codespaces (no local install)
1. On GitHub: **Code -> Codespaces -> Create codespace on main**. The devcontainer installs arduino-cli, the pinned
   ESP32 core (2.0.11) and the pinned libraries, which takes a few minutes the first time.
2. In the terminal run:
   ```bash
   make                 # same as ./build.sh -> build/BlueSMiRF-v2/
   ```
3. Right-click `build/BlueSMiRF-v2/BlueSMiRF_Firmware_v1.1_FULL.bin` and choose **Download** to get it onto your computer for flashing.

### Locally (Linux, macOS, WSL or Git Bash)
Requirements: bash, curl and python3. `build.sh` installs arduino-cli into `.tools/` if it is not on your PATH.
```bash
./build.sh                  # default target: BlueSMiRF-v2 bridge firmware
./build.sh all              # every firmware target under Firmware/
./build.sh --list           # BlueSMiRF-v2, Buttons, HardwareTest, SerialToSerialBT, web
./build.sh HardwareTest     # one target
./build.sh web              # React companion app -> dist/ (needs Node 20+)
FIRMWARE_VERSION_MAJOR=1 FIRMWARE_VERSION_MINOR=2 ./build.sh   # stamp a version
```
Every GitHub push also runs the **Build Firmware** workflow. Download the binaries from the run's **Artifacts** section.

### Build outputs (`build/<target>/`)
| File | Flash address | Use |
|---|---|---|
| `BlueSMiRF_Firmware_vX.Y_FULL.bin` | `0x0` | Merged image (bootloader, partitions, boot_app0, app). **Easiest: one file.** |
| `BlueSMiRF_Firmware_vX.Y.bin` | `0x10000` | App only (OTA or update-in-place) |
| `bootloader.bin` / `partitions.bin` / `boot_app0.bin` | `0x1000` / `0x8000` / `0xe000` | Individual images |

Target settings (board, 8MB flash, PSRAM, the custom `Firmware/BlueSMiRF_Partitions.csv`) are in `Firmware/<target>/build.conf`. To add a new target, create `Firmware/<Name>/<Name>.ino` and, if needed, a `build.conf`.

Flashing
--------
Flashing needs a computer connected to the board's 6-pin serial header through a USB-to-serial adapter (FTDI, CH340 and similar). A Codespace cannot reach your USB ports. To enter the ESP32 bootloader, hold the PAIR button (GPIO0) while applying power, then release it.

* **Browser (no install):** open https://espressif.github.io/esptool-js/ in Chrome or Edge, connect, and add
  `BlueSMiRF_Firmware_vX.Y_FULL.bin` at address `0x0`. Then click Program.
* **esptool (any OS):**
  ```bash
  pip install esptool
  esptool.py --chip esp32 --port COM5 --baud 921600 write_flash 0x0 build/BlueSMiRF-v2/BlueSMiRF_Firmware_v1.1_FULL.bin
  ```
  (Use `/dev/ttyUSB0` or similar on Linux/macOS. `make flash PORT=/dev/ttyUSB0` does the same after a build.)
* **Arduino IDE / VS Code task:** see `.vscode/tasks.json`. Use the settings from `Firmware/BlueSMiRF-v2/build.conf`.

> **OTA note:** the `ATC`/`ATU` over-the-air update commands pull SparkFun's official BlueSMiRF binary
> (`OTA_FIRMWARE_JSON_URL` in `BlueSMiRF-v2.ino`), which replaces this repo's custom firmware. Flash over USB to stay on this firmware.

Repository Contents
-------------------

- **/.devcontainer** - GitHub Codespaces / devcontainer definition (arduino-cli, ESP32 core, Node)
- **/.github/workflows** - `build-firmware.yml` (build every push, upload artifacts), `release-firmware.yml` (tagged releases). `*.yml.txt` are upstream SparkFun workflows kept for reference (disabled)
- **/build.sh**, **/Makefile** - one-command multi-target builder
- **/docs/UPSTREAMS.md** - which part of the repo comes from which SparkFun upstream, and the synced commit/tag
- **/Firmware** - Firmware build targets: `BlueSMiRF-v2` (bridge firmware), plus the `Buttons`, `HardwareTest` and `SerialToSerialBT` test sketches. Also `BlueSMiRF_Partitions.csv` and the upstream `changelog.md`
- **/Hardware** - KiCad design files (.kicad_pcb, .kicad_sch) for the JST, PTH and SMD (headers) variants
  - **/Production** - Production panel files (.kicad_pcb, Gerbers, drill)
- **/src**, **/public**, **index.html** - React companion app / emulator (see [README_WEBAPP.md](README_WEBAPP.md))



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
