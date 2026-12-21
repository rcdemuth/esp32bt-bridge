# Low-cost multi-band RTK GNSS for an ESP32 UART-Bluetooth bridge (Dec 2026)

> Part of the hardware research set. Start with [SUMMARY.md](SUMMARY.md). Research date 2026-12-21; prices are as of that date and exclude shipping, tax and tariffs.


Prepared 2026-12-21 for a DIY survey platform built on `rcdemuth/esp32bt-bridge` (a transparent UART to Bluetooth SPP/BLE bridge forked from SparkFun BlueSMiRF v2 firmware).

**Access date:** every URL below was accessed on 2026-12-21 unless a different date is shown. Prices are list prices seen on that date. They exclude shipping, VAT and tariffs, and AliExpress prices change daily. Anything marked **UNVERIFIED** could not be confirmed from a primary or vendor source.

---

## 1. Bottom line

| Rank | Pick | Why | Cheapest price seen for a module or board |
|---|---|---|---|
| 1 | **Quectel LG290P** | Quad-band L1/L2/L5/E6. Galileo HAS supported officially from firmware v2.01. Has a SparkFun RTK Everywhere driver and an Arduino library. Cheapest E6 board on the market. | Waveshare breakout about $89.99 (Nov 2025 report). SparkFun Flex module $99.95. Bare module $119.99 at SparkFun. |
| 2 | **Unicore UM980** | Triple-band plus E6. HAS through `CONFIG PPP ENABLE E6-HAS` on firmware 11833 or later. Has an RTK Everywhere driver and an Arduino library. Very mature, with a large community. | Module €140 (gnss.store). AliExpress module about $143. Boards from €170 or 223€. |
| 3 | Unicore UM960E | Smaller and cheaper NebulasIV part. Unicore's spec lists E6, but **HAS support is UNVERIFIED**. The SparkFun Unicore library says it "should work". | No verified US price |
| 4 | u-blox ZED-X20P | Best documented all-band part. HAS from firmware 2.10 (May 2026). **Costs more than $150**: the module alone is $186.98 and the SparkFun breakout is $299.95. | Over budget |
| Ref | u-blox ZED-F9P | L1/L2 only. No E6 and no HAS. | SparkFun breakout $259.95 |

**For the ESP32 bridge specifically:** the LG290P and UM980 both accept RTCM3 corrections in-band on the same UART that sends NMEA. A transparent SPP bridge therefore works with a phone NTRIP client (for example SW Maps or Lefebure) without any GNSS code in the bridge. In SparkFun's drivers, `pushRawData()` simply writes the correction bytes to the same `serialGNSS` UART (GNSS_UM980.ino line ~1537, GNSS_LG290P.ino line ~1951).

The one practical trap is baud rate. The LG290P defaults to **460800**, while the UM980 and BlueSMiRF default to **115200**. Either reconfigure the GNSS or set the bridge's UART speed to match.

---

## 2. Comparison table

Key: Y = yes, N = no, "fw" = firmware version required.

| Chip (vendor) | Bands | E6 tracking | Galileo HAS | RTK | Max rate | Dual-antenna heading | Default UART baud | Protocols | RTK Everywhere driver | Module price | Board price examples |
|---|---|---|---|---|---|---|---|---|---|---|---|
| **LG290P (Quectel)** | GPS L1C/A, L1C*, L2C, L5. GLO L1/L2. GAL E1/E5a/E5b/E6. BDS B1I/B1C/B2a/B2b/B2I/B3I. QZSS incl. L6. NavIC L5 [Q1] | Y [Q1] | Y, fw **v2.01** or later (some PPP_TEMP betas also work) [S2] | Y | 20 Hz RTK, 10 Hz default [Q2] | N | **460800** [S5] | NMEA, PQTM proprietary, RTCM3 in/out on UART1-3 [Q3] | **Yes**: `GNSS_LG290P.ino/.h` [S1] | $119.99 SparkFun cut-tape [P1] | Waveshare about $89.99 [P2]. SparkFun Flex module $99.95 [P3]. SparkFun Qwiic breakout $189.95 [P4]. Amazon about $106 [P5]. AliExpress about $110.79 [P6] |
| **UM980 (Unicore)** | GPS L1C/A, L1C, L2C, L2P(Y), L5. BDS B1I/B3I/B1C/B2a/B2b. GLO G1/G2/G3. GAL E1/E5a/E5b/E6. QZSS incl. L6. NavIC L5 [U1] | Y (fw-dependent) [U2] | Y, fw **11833** or later, `CONFIG PPP ENABLE E6-HAS` [S3][S6] | Y | 50 Hz [W1] | N (UM982 has it) | 115200 [W1] (**UNVERIFIED** from a Unicore primary source) | NMEA 0183, Unicore ASCII/binary, RTCM 3.x [U5] | **Yes**: `GNSS_UM980.ino/.h` [S1] | €140 gnss.store [P7]. AliExpress about $142.88 [P8] | gnss.store boards €170 [P9]. ArduSimple simpleRTK3B Budget 223€ [P10]. ArduSimple Micro from 276€ [P11] |
| UM980C (Unicore, launched Oct 2025) | Same family plus L-band. Adds CLAS, MADOCA, B2b and HAS PPP [U3][U4] | Y | Y (vendor claim) [U3] | Y | n/a | N | n/a | Same as UM980 | Likely through the UM980 path (**UNVERIFIED**) | No price found | Unicore UM980C-EB evaluation board [U6] |
| UM981 / UM981S (Unicore, RTK+INS) | Same as UM980. Built-in IMU [U7][U8] | Y | Y (vendor claim) [U7][U8] | Y | 50 Hz RTK, 100 Hz IMU [U8] | N | n/a | Unicore plus INS/SLANT logs | **No** tilt driver. Base GNSS probably works with the Unicore library (**UNVERIFIED**) | n/a | See IMU report. AliExpress about $181-$193 [P6][P12] |
| UM982 (Unicore, heading) | Master: GPS L1/L2/L5, GAL E1/E5a/E5b/**E6**, BDS B1I/B3I/B1C/B2a/B2b*. Slave: L1/L2 only [U9] | Y on master [U9] | **UNVERIFIED**. gnss.store's copy omits E6 [P13] | Y | 20 Hz RTK+heading [U9] | **Y** | 115200 (WitMotion WTRTK-982) [W1] | NMEA, Unicore, RTCM3 [U9] | The library header says the family "should work". No dedicated driver [S4] | €140 [P13] | gnss.store €170-190 [P13]. WitMotion WTRTK-982 $117.90 sale [W1]. Holybro H-RTK UM982 $249.99 [P14] |
| UM960 / UM960E (Unicore) | UM960 R1.5: GPS L1/L2/L5, GAL E1/E5a/E5b/**E6**, BDS incl. B2b [U10]. UM960E: same incl. E6 [U11] | Y (newer docs) | **UNVERIFIED**: no HAS claim found in UM960/UM960E docs | Y | 20 Hz [U10] | N | 115200 (WitMotion WTRTK-960) [W1] | NMEA, Unicore, RTCM | Library "should work" [S4] | Not found | WitMotion WTRTK-960 (variant price not listed) [W1] |
| "UM960L" | **No such Unicore part found.** Only UM960 and UM960E exist on unicore.com [U10][U11] | | | | | | | | | | |
| UM680A / UM681A ("UM670A?") | **L1+L5 only** (dual-frequency, UC6580 SoC). UM681A adds a 6-axis IMU [U12][U13] | N | N | Y (cm-level per vendor) | n/a | N | n/a | NMEA, RTCM | No | Reels of 250 [U12] | AliExpress UM681A listings about $132 [P15]. No "UM670A" found |
| **ZED-X20P (u-blox)** | GPS L1C/A, L2C, L5. GAL E1/E5a/E6. BDS B1I/B1C/B2a/B3I. GLO L1/L2. QZSS incl. L6. NavIC [X1] | Y | Y, fw **HPG 2.10** (May 2026) [S7]. ZED-X20P-01B variant "with Galileo HAS" [X1] | Y | 25 Hz [X1] | N (ZED-X20D variant has it) | 38400 typical for u-blox (**UNVERIFIED** for X20P) | UBX, NMEA, RTCM3, SPARTN | **Yes**: `GNSS_ZED.ino` detects X20P [S7] | **$186.98** qty 1, DigiKey [P16]. **Not under $150** | SparkFun breakout $299.95 [P17]. Uputronics Pi HAT £276 [P18]. ArduSimple simpleRTK4 $371.48 [P16b] |
| ZED-F9P (u-blox), reference | L1/L2 (no L5 or E6) | N | N | Y | 20 Hz | N | 38400 | UBX, NMEA, RTCM3 | **Yes**: `GNSS_ZED.ino` | n/a | SparkFun GPS-RTK-SMA $259.95 [P17]. AliExpress F9P boards about $100 [P6] |
| LG580P (Quectel) | L1/L2/L5/L6. Dual-antenna heading [Q4][Q5] | Y | Vendor claims HAS [Q6]. SparkFun says HAS is "still under development" [P19] | Y | n/a | **Y** (0.1°) [P19] | 460800 [P19] | NMEA, PQTM, RTCM | **No** (only commented-out LG580P messages in `GNSS_LG290P.h`) [S1] | n/a | SparkFun Qwiic LG580P breakout $249.95 [P19] |
| LG680P (Quectel, 2025) | L1/L2/L5/L6. E6, QZSS L6, B2b, L-band* PPP [Q7] | Y | Vendor says HAS and RTKHOLD support is coming [Q6] | Y | 20 Hz [Q7] | N | n/a | NMEA, PQTM, RTCM | No | No price found | None found |
| Allystar TAU1312 | L1+L2 or L1+L5. GAL E1/E5a only [A1] | N | N | Y, **5 Hz max** [A1] | 5 Hz RTK | N | n/a | NMEA, RTCM | No | n/a | Older (CYNOSURE III). Not recommended |
| Allystar TAU951M-K2 | L1+L5, built-in IMU tilt [A2] | N | N | Y | n/a | N | n/a | n/a | No | n/a | Note for the IMU report |
| Bynav M20 (module) | Bynav lists GPS L1/L1C/L2/L5, GAL E1/E5a/E5b/**E6**, QZSS L6 [B1] | Y per Bynav | **UNVERIFIED** (Bynav lists PPP/PPP-RTK. HAS not named) | Y | 10 Hz (WitMotion board) [W2] | M20D: Y | 115200 (WitMotion) [W2] | NMEA (WitMotion) | No | n/a | gnss.store "M20 Mic" from €130 [P20]. **WitMotion WTRTK-M20D datasheet lists only L1/L2 and GAL E1/E5b, no E6** [W3] |
| Bynav M10 (WitMotion WTRTK-M10) | BDS B1I/B2I/B2a/B3I, GPS **L1CA only**, GAL E1/E5a/E5b [W2] | N | N | Y | 10 Hz | N | 115200 | NMEA-0183 | No | n/a | $56.90-$62.90 [W2] |
| Bynav C1 series | Board with full-constellation RTK and heading [B2] | n/a | n/a | Y | n/a | Y | n/a | n/a | No | n/a | No price found |
| ComNav (SinoGNSS) K803 / K803D / K823 | K803: GAL incl. E6 [C1]. K803D: E6c, Auto-IMU 60° tilt [C2]. K823: dual-antenna plus IMU, GAL E1/E5b only [C3] | K803/K803D: Y | **UNVERIFIED** | Y | n/a | K823: Y | n/a | NMEA, RTCM, ComNav binary | No | Alibaba list **$680-$1,880** [P21] | AliExpress "ComNav K922S" about $71 (bands **UNVERIFIED**) [P15] |
| CHC / Hi-Target OEM boards | **Not researched in depth**. No retail sub-$150 OEM listings were found | | | | | | | | | | |
| Septentrio mosaic-X5 / mosaic-G5 | All-band, AIM+ | Y | Y (Septentrio supports HAS, **UNVERIFIED** version) | Y | 100 Hz (X5) [SE1] | mosaic-H: Y | 115200 | SBF, NMEA, RTCM | **Yes**: `GNSS_Mosaic.ino` [S1] | n/a | mosaic-X5 devkit €1,195. mosaic-go G5 P3 €440. mosaic-go X5 €695 [SE2]. ArduSimple X5 starter 653€ [P22]. SparkFun Flex pHAT X5 $649.95 [P17]. **Far over $150** |

\* Marked with an asterisk by the vendor: firmware-dependent or future feature.

---

## 3. ESP32 UART bridge integration, per receiver

General wiring is GNSS TX to bridge RX and GNSS RX to bridge TX, at 3.3 V logic, with a common ground. The BlueSMiRF v2 / esp32bt-bridge default `SerialSpeed` is 115200 [S5]. Match the GNSS and bridge baud before anything else. All the GNSS parts below take RTCM3 bytes on their RX line with no framing, so the bridge stays transparent.

### 3.1 Quectel LG290P (recommended)
- **Default baud:** 460800 on all UARTs [S5]. Allowed values are 9600, 115200, 230400, 460800 and 921600 [Q3].
- **Protocol:** NMEA 0183 plus `$PQTM...` proprietary sentences with an NMEA checksum, and RTCM3 in and out on UART1-3 [Q3][Q8].
- **Key commands.** Checksums must be computed. These are verbatim from the Quectel spec and the SparkFun library [Q8][S8]:
  - Set this port to 115200: `$PQTMCFGUART,W,115200*18`. Set UART1 specifically: `$PQTMCFGUART,W,1,115200*05`.
  - Rover mode: `$PQTMCFGRCVRMODE,W,1*<cs>`. Base mode: `,W,2`. The SparkFun library saves and resets after changing mode [S8].
  - Fix rate: `$PQTMCFGFIXRATE,W,<ms>*<cs>`. Message rate, per port: `$PQTMCFGMSGRATE,W,<PortType>,<PortID>,<MsgName>,<Rate>*<cs>`, for example `$PQTMCFGMSGRATE,W,1,2,GGA,1*` [S8]. A shorter current-port form may exist but is **UNVERIFIED**.
  - Galileo HAS PPP: `$PQTMCFGPPP,W,2,<datum>,<timeout>,<horStd>,<verStd>*<cs>`, where mode 0 = off, 1 = B2b, 2 = E6 HAS [S2][S8]. A Quectel forum user reported the setting "(2,2,90,0.10,0.10)" [Q9]. Disable with `$PQTMCFGPPP,W,0*<cs>`.
  - Save to flash: `$PQTMSAVEPAR*<cs>` [S8].
- **RTCM input:** any UART [Q3]. In practice use the same UART the bridge is on.
- **Firmware:** RTK Everywhere enables HAS only when the version is v2.01 or later, or when a `PPP_TEMP` beta is present [S2]. Users report intermittent HAS dropouts on v2.01 and better results with the beta `LG290P03AANR01A06S_PPP_TEMP1107` [Q9]. Treat HAS as working but still maturing.
- **SparkFun support:** firmware driver `Firmware/RTK_Everywhere/GNSS_LG290P.ino` and `GNSS_LG290P.h`. The Arduino library is **`SparkFun_LG290P_GNSS_Arduino_Library`** (header `SparkFun_LG290P_GNSS.h`). Note that the repo name `SparkFun_LG290P_Quectel_GNSS_Arduino_Library` does **not** exist (GitHub API returned 404) [S8].

### 3.2 Unicore UM980 (and UM960/UM982 family, same command set)
- **Default baud:** 115200 [W1]. The RTK Everywhere allowed list is 9600 through 921600 [S3].
- **Protocol:** NMEA 0183, Unicore ASCII and binary logs (for example `BESTPOSB`), and RTCM 3.x [U5][S3].
- **Key commands.** These strings are used verbatim in the SparkFun Unicore library and firmware [S3][S4]:
  - `MODE ROVER` (the library builds `MODE %s`). RTK Everywhere uses `MODE ROVER SURVEY` [S3].
  - `CONFIG COM1 460800` (library: `CONFIG %s %ld`). Change the bridge baud immediately afterward.
  - `GPGGA COM1 1` (NMEA log at 1 Hz. Fractional periods work, for example `GPGGA COM2 0.2` = 5 Hz in Tilt) [S3].
  - `UNLOG COM1` stops output on a port. `UNLOG` stops all output.
  - Galileo HAS: `CONFIG PPP ENABLE E6-HAS` followed by `CONFIG PPP DATUM WGS84`. Disable with `CONFIG PPP DISABLE` [S3].
  - `SAVECONFIG`, `FRESET` (factory reset), `VERSIONA` / `VERSION`.
- **RTCM input:** RTK Everywhere writes RTCM to the same COM port the ESP32 reads NMEA from (COM3 on the Torch) [S3]. Any COM port should accept RTCM (**UNVERIFIED** against the Unicore manual).
- **Firmware:** HAS needs UM980 firmware **11833 or later**. RTK Everywhere checks for this and refuses HAS below it. Update with Unicore UPrecise [S3][S6].
- **SparkFun support:** `GNSS_UM980.ino` and `GNSS_UM980.h` (the files are `.ino`, not `.cpp`). The library is **`SparkFun_Unicore_GNSS_Arduino_Library`**. Its header comment says "same family should work: UM982, UM960, UM960L, etc." [S4]. That mention of "UM960L" is the only one found anywhere.

### 3.3 u-blox ZED-X20P / ZED-F9P
- **Protocol:** UBX binary plus NMEA. RTCM3 in on UART1/UART2. Configure with UBX-CFG-VALSET (no ASCII command set), so u-center 2 or a library is required. Better driven by an MCU than through a dumb bridge.
- **SparkFun support:** `GNSS_ZED.ino` handles both. The firmware notes "2.00 ZED-X20P released May 2025 ... 2.10 released May 2026" and "v2.10 officially supports E6 HAS" [S7].

### 3.4 Bynav M10/M20 (WitMotion WTRTK-M boards)
- **Default baud:** 115200. Output is NMEA-0183 at 10 Hz [W2]. The WitMotion manual uses RTKLIB `strsvr` to stream corrections, which implies RTCM input on the TTL UART [W3]. The command set is not published in the WitMotion manual. It references "UG016_Data Communication Interface Protocol.pdf" (**UNVERIFIED**) [W3].

---

## 4. Newer (2025-2026) releases noted
- **Unicore UM98XC series** (UM980C/UM982C), launched 2025-10-09: adds L-band (TruePoint REACH PPP-AR), CLAS, MADOCA, B2b and E6-HAS PPP [U4]. Unicore's catalog now lists the UM980 and UM960 among "Last Generation" products [U14]. Expect the UM980C to replace the UM980 over time (**UNVERIFIED** as a formal end-of-life).
- **Unicore UM981S** (survey/tilt variant of UM981). The product brief is dated 2026-04 [U8].
- **Quectel LG580P (03)** (heading, March 2025) and **LG680P (03)** (March 2025) [Q4][Q7]. Quectel added RTKHOLD, OSNMA and HAS to the LG290P/LG580P/LG680P (announced Oct 2025) [Q6].
- **u-blox ZED-X20P firmware 2.10** (May 2026) adds official E6 HAS [S7]. The ZED-X20P-00B is listed as "no longer available", and the -01B is current [X1].
- **SparkFun RTK Everywhere v3.5**, released 2026-12-07 [S9]. New platforms: Facet FP and SparkPNT TX2 (LG290P) [S1].

---

## 5. Sources
- [S1] SparkFun RTK Everywhere source tree (`GNSS_UM980.ino`, `GNSS_LG290P.ino`, `GNSS_ZED.ino`, `GNSS_Mosaic.ino`, `Tilt.ino`, `settings.h`, `Begin.ino`): https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware/tree/main/Firmware/RTK_Everywhere
- [S2] `GNSS_LG290P.ino` lines ~133-185 (PPP_TEMP detection and v2.01 HAS gate) and ~1498 (PPP mode menu): https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware/blob/main/Firmware/RTK_Everywhere/GNSS_LG290P.ino
- [S3] `GNSS_UM980.ino` lines ~1690-1750 (HAS commands, 11833 gate), ~2150-2170 (IM19 feed), ~2244 (allowed bauds): https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware/blob/main/Firmware/RTK_Everywhere/GNSS_UM980.ino
- [S4] SparkFun Unicore library: https://github.com/sparkfun/SparkFun_Unicore_GNSS_Arduino_Library/blob/main/src/SparkFun_Unicore_GNSS_Arduino_Library.cpp
- [S5] SparkFun LG290P breakout hookup guide ("default baud rate of the UART ports on the LG290P is 460800bps"; BlueSMiRF default 115200): https://docs.sparkfun.com/SparkFun_LG290P_Quadband_GNSS_RTK_Breakout/hardware_assembly/
- [S6] SparkFun UM980 firmware update guide (v11833): https://docs.sparkfun.com/SparkFun_RTK_Everywhere_Firmware/firmware_update_um980/
- [S7] `GNSS_ZED.ino` lines ~165-215: https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware/blob/main/Firmware/RTK_Everywhere/GNSS_ZED.ino
- [S8] SparkFun LG290P library: https://github.com/sparkfun/SparkFun_LG290P_GNSS_Arduino_Library/blob/main/src/SparkFun_LG290P_GNSS.cpp
- [S9] GitHub releases API, latest release v3.5, 2026-12-07: https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware/releases
- [Q1] Quectel LG290P module spec V1.3: https://www.quectel.com/content/uploads/2024/07/Quectel_LG290P03_GNSS_Module_Specification_V1.3.pdf
- [Q2] Quectel LG290P product page: https://www.quectel.com/product/gnss-lg290p/
- [Q3] Quectel LG290P hardware design V1.1 (UART1-3 support NMEA/PQTM/RTCM): https://www.quectel.com/content/uploads/2024/08/Quectel_LG290P03_Hardware_Design_V1.1.pdf
- [Q4] Quectel LG580P (03): https://www.quectel.com/product/gnss-lg580p-03/
- [Q5] Inside GNSS, LG580P launch (2025-03-10): https://insidegnss.com/quectel-unveils-lg580p-gnss-rtk-multi-constellation-multi-band-module-for-high-precision-navigation-applications/
- [Q6] Quectel RTKHOLD/OSNMA/HAS announcement: https://www.quectel.com/news-and-pr/gnss-rtkhold-galileo-osnma-high-accuracy-service-integration/
- [Q7] Quectel LG680P (03): https://www.quectel.com/product/lg680p-multi-band-gnss-module/
- [Q8] Quectel LG290P protocol spec V1.0 (PQTMCFGUART examples): https://quectel.com/content/uploads/2024/09/Quectel_LG290P03_GNSS_Protocol_Specification_V1.0.pdf
- [Q9] Quectel forum, "LG290p: Random Loss of Galileo HAS Corrections on Firmware 2.01" (Feb-Mar 2026): https://forums.quectel.com/t/lg290p-random-loss-of-galileo-has-corrections-on-firmware-2-01/55096/15
- [U1] Unicore UM980 product page: https://ar.unicore.com/products/um980/
- [U2] UM980 user manual R1.1 ("B2b, G3 and E6 are supported by specific firmware"): https://en.unicore.com/uploads/file/um980-user-manual-en-r1-1.pdf
- [U3] Unicore UM980C: https://en.unicore.com/products/UM980C/
- [U4] "Unicore Launches UM98XC Series" (2025-10-09): https://en.unicore.com/Unicore-Launches-UM98XC-Series.html
- [U5] Unicore UM960 (German page, data formats): https://de.unicore.com/products/multi-band-rtk-um960/
- [U6] UM980 Series EVB manual R1.2 (Oct 2026): https://en.unicore.com/uploads/file/UM980%20Series%20Evaluation%20Board_User%20Manual_EN_R1.2.pdf
- [U7] Unicore UM981: https://ar.unicore.com/products/um981/
- [U8] Unicore UM981S product page and brief: https://en.unicore.com/products/um981S/ and https://jp.unicore.com/uploads/file/UM981S_Product_Brief_En_mail.pdf
- [U9] Unicore UM982 product page (master/slave signal table, 20 Hz, 3 UART): https://en.unicore.com/products/um982/
- [U10] UM960 user manual R1.5: https://en.unicore.com/uploads/file/UM960_User%20Manual_EN_R1.5.pdf
- [U11] UM960E user manual R1.3: https://en.unicore.com/uploads/file/UM960E_User%20Manual_EN_R1.3.pdf
- [U12] Unicore UM680A: https://en.unicore.com/products/um680/
- [U13] Unicore UM681A: https://en.unicore.com/products/um681/
- [U14] Unicore historical products page: https://en.unicore.com/products/historical-products/
- [X1] u-blox ZED-X20P product page and product summary: https://www.u-blox.com/en/product/zed-x20p-module and https://content.u-blox.com/sites/default/files/documents/ZED-X20P_ProductSummary_UBXDOC-304424225-18238.pdf
- [A1] Allystar TAU1312 datasheet V1.2: https://285624.selcdn.ru/syms1/iblock/199/1993d616fb2ed5343f7d96f12b8de561/e8f5ade3da4cb05cf0cb07fd70485f4f.pdf
- [A2] Acal BFi, TAU951M-K2: https://www.acalbfi.com/de/technologien/kommunikation/wireless-connectivity/gnss-und-gps/tau951m-k2-l1-band-lga-module/
- [B1] Bynav M20: https://www.bynav.com/en/products/gnss-boards/m2.html
- [B2] Bynav C1: https://www.bynav.com/en/products/gnss-boards/c1.html
- [C1] ComNav K803 datasheet: https://www.comnavtech.com/sp/uploads/soft/20240530/e17361cc7d0801f76e359053fd704bb5.pdf
- [C2] ComNav K803D datasheet: https://www.comnavtech.com/uploads/soft/20251017/aac971034c3a96c86aa52cd34e33f02f.pdf
- [C3] ComNav K823: https://www.comnavtech.com/fr/product/oem/k823.html
- [SE1] Septentrio mosaic-X5: https://www.septentrio.com/en/products/gnss-receivers/gnss-receiver-modules/mosaic-x5
- [SE2] Septentrio shop: https://shop.septentrio.com/en/shop
- [W1] WitMotion WTRTK-982/980/960 page: https://witmotion-sensor.com/products/rtk-gps-gnss-modules-centimeter-level-um982-um980-um960
- [W2] WitMotion WTRTK-M10/M20/M20D page: https://witmotion-sensor.com/products/gnss-receiver-wtrtk-m10-full-constellation-full-frequency-module
- [W3] WitMotion WTRTK-M20D manual V251230: https://cdn.shopify.com/s/files/1/0601/1712/3269/files/WTRTK-M20D_Manual.pdf
- [P1] SparkFun LG290P module: https://www.sparkfun.com/quectel-lg290p-gps-gnss-module-quadband-cut-tape.html
- [P2] CNX Software, Waveshare LG290P breakout $89.99 (2025-11-25. **Current price UNVERIFIED**): https://www.cnx-software.com/2025/11/25/waveshare-low-cost-lg290p-gnss-rtk-breakout-board-rtc-battery-support/
- [P3] SparkPNT GNSS Flex Module LG290P: https://www.sparkfun.com/sparkpnt-gnss-flex-module-lg290p.html
- [P4] SparkFun Quadband LG290P breakout: https://www.sparkfun.com/sparkfun-quadband-gnss-rtk-breakout-lg290p-qwiic.html
- [P5] Amazon TUOPUONE LG290P: https://www.amazon.com/LG290P-GNSS-Module-RTK-Centimeter-Level/dp/B0G3VTY2FY (price via https://www.cloudspress.com/quectels-lg290p-rtk-bundle-simplifies-high-accuracy-gnss-development/)
- [P6] AliExpress search "rtk enabled gnss board": https://www.aliexpress.com/w/wholesale-rtk-enabled-gnss-board.html
- [P7] gnss.store UM980 collection: https://gnss.store/collections/um980-gnss-modules
- [P8] AliExpress search "rtk gnss gps modules": https://www.aliexpress.com/w/wholesale-rtk-gnss-gps-modules.html
- [P9] gnss.store ELT0223: https://gnss.store/products/elt0223
- [P10] ArduSimple simpleRTK3B Budget: https://www.ardusimple.com/product/simplertk3b-budget/
- [P11] ArduSimple simpleRTK3B Micro Unicore: https://www.ardusimple.com/product/simplertk3b-micro-unicore/
- [P12] AliExpress search "imu integrated": https://www.aliexpress.com/w/wholesale-imu-integrated.html
- [P13] gnss.store UM982: https://gnss.store/products/um982 and https://gnss.store/collections/um982-gnss-modules
- [P14] Holybro H-RTK UM982: https://holybro.com/products/h-rtk-unicore-um982
- [P15] AliExpress search (TH) "Gps GLONASS galileo beidou": https://th.aliexpress.com/w/wholesale-Gps-GLONASS-galileo-beidou.html
- [P16] DigiKey ZED-X20P-01B: https://www.digikey.com/en/products/detail/u-blox/ZED-X20P-01B/29719087
- [P16b] DigiKey ArduSimple simpleRTK4 Optimum: https://www.digikey.com/en/products/detail/ardusimple/AS-RTK4-X20P-L1256-NH/28167967
- [P17] SparkFun ZED-X20P breakout and catalog: https://www.sparkfun.com/sparkfun-allband-gnss-rtk-breakout-zed-x20p-qwiic.html
- [P18] Uputronics ZED-X20P HAT: https://store.uputronics.com/products/ublox-zed-x20p-expansion-for-raspberry-pi
- [P19] SparkFun LG580P breakout: https://www.sparkfun.com/sparkfun-quadband-gnss-rtk-with-heading-breakout-lg580p-qwiic.html
- [P20] gnss.store Bynav collection: https://gnss.store/collections/bynav-gnss-modules
- [P21] ComNav Alibaba store: https://comnavtech.m.en.alibaba.com/
- [P22] ArduSimple mosaic-X5 starter kit: https://www.ardusimple.com/product/simplertk3b-basic-starter-kit/
