# Hardware research summary for Robert (read this first)

Prepared overnight 2026-12-21 for `rcdemuth/esp32bt-bridge`. Prices are as of 2026-12-21 (USD unless marked, before shipping, tax and tariffs; AliExpress prices move daily). Every number in the detailed reports carries a source link; this page only summarises them.

| Report | What is in it |
|---|---|
| [IMU_COMPARISON.md](IMU_COMPARISON.md) | 15+ IMUs/AHRS under $75: noise, bias, tilt/heading accuracy, interface, price; how RTK Everywhere does tilt; register/protocol facts |
| [GNSS_COMPARISON.md](GNSS_COMPARISON.md) | Multi-band RTK chips/boards with E6/HAS focus, integration commands per receiver |
| [IMU_INTEGRATED_GNSS_BOARDS.md](IMU_INTEGRATED_GNSS_BOARDS.md) | GNSS boards with built-in tilt IMU under $200, how tilt is enabled/output |
| [WITMOTION.md](WITMOTION.md) | The WitMotion GNSS and GNSS+IMU lineup and what "M10/M20" is |
| [BOM.md](BOM.md) | Chargers, gauges, regulators, antennas, connectors, enclosures, pole hardware, radios; two priced rover BOMs |
| [IMU_DRIVER.md](IMU_DRIVER.md) | The IMU/tilt code added to the firmware: design, build flags, wiring, how it reuses SparkFun upstream code |

None of this hardware was covered in the repo before. There were no GNSS/IMU hardware docs and no GNSS- or IMU-specific code; `docs/UPSTREAMS.md` lists RTK Everywhere and RTK LoRa only as reference upstreams. Every item below is new to the repo.

## 1. Top recommendations

### GNSS receiver (E6 / Galileo HAS, under $150)
1. **Quectel LG290P**: L1/L2/L5/E6, Galileo HAS from firmware v2.01 (users report intermittent HAS dropouts on v2.01). Waveshare breakout about **$89.99** (Nov 2025 report), SparkFun Flex module **$99.95**, bare module **$119.99**, SparkFun Qwiic breakout $189.95. RTK Everywhere driver: `GNSS_LG290P.ino`. **Gotcha:** defaults to **460800** baud; the bridge defaults to 115200, so set one to match the other (`$PQTMCFGUART,W,115200*18`, then `$PQTMSAVEPAR`).
2. **Unicore UM980**: L1/L2/L5/E6, HAS on firmware 11833 or later with `CONFIG PPP ENABLE E6-HAS` + `CONFIG PPP DATUM WGS84`. Module €140 (gnss.store) / about $143 (AliExpress); boards €170 and up. RTK Everywhere driver: `GNSS_UM980.ino`. 115200 default.
3. Over budget or out: u-blox ZED-X20P ($186.98 module, $299.95 SparkFun board; HAS since fw 2.10, May 2026), ZED-F9P (no E6), Septentrio mosaic (€440+), ComNav K8 ($680+), Allystar TAU1312 (no E6, 5 Hz RTK). UM960E: E6 listed, HAS unverified.

Both top picks take RTCM on the same UART that outputs NMEA, so **the bridge works unmodified as a transparent SPP/BLE link with a phone NTRIP client** (SW Maps, Lefebure).

### IMU for tilt (under $75)
No sub-$75 IMU does tilt compensation on its own. They give roll/pitch; heading on a single-antenna pole must come from GNSS motion, which is what the IM19 and UM981S do internally. Magnetometer heading is not usable on a steel pole.
1. **Hipnuc CH040**: 0.1° typ / 0.2° max roll/pitch, 1.6 °/h bias instability, factory temperature calibrated, UART 115200. **Price unverified; needs a quote.** Driver added.
2. **Yesense YIS130**: 0.15° roll/pitch, **$61.79** AliExpress. Fallback if the CH040 quote is too high. No driver yet: its protocol is only documented in the vendor SDK.
3. **Best budget: ST ISM330DHCX** (Adafruit 4502, **$19.95**): 3 °/h, low noise, needs a 6-position accelerometer calibration (±10 mg bias ≈ 0.57°). Driver + calibration code added.
4. **Plug-and-play: WitMotion HWT901B-TTL**, **$62-75** (WitMotion store). Plan on about 0.1° real roll/pitch. Driver added.
5. **BNO085/BNO086** ($29.50 / $34.95): 1.5° static error, so electronic bubble only. UART-RVC driver added.
6. **If the budget can move: the IM19** ($199.95 SparkFun breakout) is the real answer (0.025° roll/pitch, GNSS-aided heading, already supported by RTK Everywhere `Tilt.ino` and `SparkFun_IM19_IMU_Arduino_Library`).

### Tilt-capable GNSS boards (under $200)
* **Only Unicore UM981S boards on AliExpress (about $181-193)** meet multi-band RTK + tilt under $200. Buy the **UM981S**, not the UM981 (that is vehicle-INS firmware). Tilt comes out in Unicore `SLANTAPA/B` logs, **not GGA**, so the bridge needs a small parser to splice it into GGA (the new `NmeaTilt.h` already does the splicing half).
* UM982 (€170-190, WitMotion WTRTK-982 $117.90 sale) and LG580P ($249.95) give **dual-antenna heading, not pole tilt**.
* LG290P + IM19 Flex module $249.95 works with RTK Everywhere today, but is over $200.

### WitMotion
* The "M10/M20" board is the **WitMotion WTRTK-M10 / M20 / M20D**, built on **Bynav** M10/M20/M20D modules (not u-blox). The M10 is $56.90-62.90 but GPS L1 only; the M20D lists L1/L2, no E6. **No IMU on any of them.**
* WTRTK-980/982/960 are Unicore UM980/UM982/UM960 boards: multi-band RTK, no IMU.
* WTGAHRS2/3/5 and WTGPS are metre-class, 1 Hz, **non-RTK** GNSS+AHRS (WTGAHRS3 $89.60). WitMotion does not name the GNSS chip.
* **No WitMotion product meets "multi-band RTK + tilt".** The repo now has a WitMotion 0x55-protocol parser, which also reads the WTGAHRS attitude frames. WTRTK boards need no code because they output NMEA at 115200.

### Rover BOMs (details and links in [BOM.md](BOM.md))
| Tier | Core parts | Total |
|---|---|---|
| Budget | AliExpress UM981S board + BlueSMiRF + Beitian antenna + TP4056 + 2×18650 + 2 m rod | **$447.38** ($42.00 of it estimated) |
| Recommended | SparkFun LG290P breakout + IM19 + BlueSMiRF JST + SPK6618H E6 survey antenna + BQ24074 power path + MAX17048 + Hammond IP68 box + 2 m rod | **$790.54** ($59.00 estimated) |

Other picks: use a BQ24074 power-path charger rather than a TP4056 (which has no power path) or an IP5306 (it auto-shuts off below about 45 mA). Use a MAX17048 fuel gauge ($5.95) and a Pololu S9V11F3S5 / S7V8F3 buck-boost ($5.95 / $9.95). Budget for at least 15 Wh for a field day. For correction radios, phone NTRIP is free. Holybro SiK V3 is $58.99 per radio. The SparkFun RTK LoRa firmware only applies to Torch / Facet FP radios. For 915 MHz LoRa, buy an FCC-certified radio.

## 2. Code added (branch `research/hardware-2026-12`)
* `Firmware/BlueSMiRF-v2/src/Imu/`: a self-contained, header-only module with these parts:
  * Hipnuc HI91, WitMotion 0x55 and BNO08x UART-RVC parsers
  * ST ISM330DHCX / ASM330LHH(X) / LSM6DSV16X I2C driver
  * complementary tilt filter, accelerometer calibration and pole-tip geometry
  * a GGA/GNS/RMC/GLL tilt splicer that mirrors RTK Everywhere `Tilt.ino`
  * an ESP32 task wrapper
* `Firmware/BlueSMiRF-v2/Imu.ino` plus one `imuBegin();` line in `setup()`. **All of it is behind `COMPILE_IMU`, so the default firmware is unchanged.**
* `tools/imu_host_test/`: host unit tests, all passing.
* `.github/workflows/imu-module.yml`: runs the host tests and builds the firmware with `build.sh` for each of the 4 IMU types. `build.sh` gained an optional `EXTRA_CPPFLAGS` variable for this.
* Build: with the new `build.sh` (core 2.0.11), the default firmware and all 4 IMU variants build locally (44% of the app partition). Core 2.0.17 was also checked. Enable the IMU with `EXTRA_CPPFLAGS="-DCOMPILE_IMU -DIMU_TYPE=1" ./build.sh`. See IMU_DRIVER.md for flags and pins.

## 3. Open questions for you
1. **GNSS choice:** LG290P (cheapest E6, HAS still maturing) or UM980 (mature, 115200 default)? Which receiver do you already have on the bench?
2. **Tilt path:**
   * (a) IM19, $199.95, works today with the RTK Everywhere approach.
   * (b) UM981S board, about $185; next step would be a `SLANTAPA` → GGA parser in this module.
   * (c) DIY: a sub-$75 IMU as an electronic bubble now, with GNSS-aided heading later (a real EKF project).
3. **Hipnuc CH040 price:** should I draft a quote request to Hipnuc?
4. **Target hardware:** a stock BlueSMiRF breaks out only TX/RX/CTS/RTS. Is it OK to repurpose CTS/RTS for the IMU UART, or are you moving to an ESP32 DevKit/PICO board with free pins?
5. **NMEA splice:** wire it into `Tasks.ino` once the other bug-fix/upstream-sync work has landed? It is deliberately not wired yet, to avoid conflicts.
6. **Bigger picture:** for a full rover (GNSS config, NTRIP, tilt, LoRa), running SparkFun RTK Everywhere on an ESP32 board may beat growing the BlueSMiRF bridge. Do you want a comparison of that route?
