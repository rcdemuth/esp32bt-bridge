# GNSS boards with integrated IMU / tilt (under $200), Dec 2026

> Part of the hardware research set. Start with [SUMMARY.md](SUMMARY.md). Research date 2026-12-21; prices are as of that date and exclude shipping, tax and tariffs.


Prepared 2026-12-21. **All URLs were accessed on 2026-12-21.** Prices are list prices on that date, excluding shipping, VAT and tariffs. AliExpress prices fluctuate. **UNVERIFIED** marks claims without primary confirmation.

---

## Part A: Tilt-compensated multi-band RTK under $200

### A.1 Bottom line
- **Only one product class clearly meets "multi-band RTK plus tilt under $200": Unicore UM981S boards on AliExpress**, at about $181-$193 [P1][P2]. The UM981S has an on-module IMU and Unicore tilt firmware. Unicore rates tilt accuracy at 10 mm + 0.7 mm/° and better than 2.5 cm within 30° [U1][U2]. European UM981 boards from gnss.store start at €230-245 [P3][P4], and ArduSimple's UM981 Micro starts at 276€ [P5], so both are over $200.
- **The catch for an ESP32 transparent bridge:** UM981S tilt results come out in a Unicore log (`SLANTAPA`/`SLANTAPB`), **not** in NMEA GGA [U3]. Whether the UM981S also writes a tilt-compensated GGA is **UNVERIFIED**. Field apps such as SW Maps and QField read GGA, so you would need one of two things: (a) bridge firmware that parses SLANTAP and splices it into GGA, as SparkFun's `Tilt.ino` does for the IM19 [S1], or (b) a data collector that understands Unicore logs.
- **The SparkFun/IM19 route works but costs more than $200.** Options: LG290P + IM19 Flex module $249.95 [P6], Flex pHAT LG290P + IM19 $274.95 [P7], or an IM19 breakout ($199.95) [P8] plus any LG290P board ($90-190). RTK Everywhere already handles IM19 tilt for the LG290P, UM980, mosaic-X5 and ZED-X20P [S1].
- **Dual-antenna heading (UM982, LG580P) is not pole-tilt compensation.** It gives yaw (and pitch along the baseline) from two antennas. That suits vehicle or boom setups, not a single-antenna survey pole.

### A.2 Candidates

| Product | GNSS | IMU / tilt | Tilt output | RTK Everywhere support | Price (date 2026-12-21) | Meets spec (<$200, multi-band RTK, tilt)? |
|---|---|---|---|---|---|---|
| AliExpress "UM981S RTK GNSS Receiver Tilt Compensation ... INS Integrated IMU Board" | UM981S (L1/L2/L5/E6, E6-HAS) [U1] | Built in. `CONFIG INS SLANTMEAS` [U3] | `SLANTAPA`/`SLANTAPB`, `SLANTSTATUSA` [U3] | **No** (no UM981 tilt code) [S1] | $192.99, $180.89 (sale), $206.29 [P1][P2] | **Yes** on price and hardware. Firmware integration work needed |
| AliExpress "Unicore UM980 UM981S ... Bluetooth BLE SPP RS232" board | UM980/UM981S | Variant-dependent | n/a | No | $211.19 [P9] | Slightly over |
| gnss.store UM981 InCase PIN board (ELT0260/0261), UM981S or UM981-02 | UM981S / UM981-02 | Built in | As above | No | €245 [P3][P4]. Collection "from €230" [P10] | Over $200 |
| gnss.store UM981S tilt rover (ELT0284) | UM981S | Built in | As above | No | from €485 [P10] | Over |
| ArduSimple simpleRTK3B Micro (UM981) | UM981 | Built in | As above | No | from 276€ [P5] | Over |
| ArduSimple simpleRTK3B Fusion (UM981) | UM981 (vehicle INS) | Built in | INS (vehicle-oriented) | No | price not captured [P11] | **UNVERIFIED** |
| SparkPNT GNSS Flex Module LG290P + IM19 | LG290P | FMI IM19 | IM19 NAVI binary (RTK Everywhere) or `GPFMI` NMEA [P8] | **Yes** (`Tilt.ino`) [S1] | $249.95 [P6] | Over |
| SparkFun GNSS Flex pHAT LG290P + IM19 | LG290P | IM19 | same | Yes | $274.95 [P7] | Over |
| SparkFun 9DoF IMU Breakout - IM19 (SEN-30381) + LG290P board | LG290P (or UM980) | IM19 | `GPFMI` NMEA from IM19 [P8] | Yes (logic in `Tilt.ino`) | $199.95 + ~$90-190 [P8] | Over (about $290+) |
| ArduSimple Tilt Compensation Plugin (IM19) | add-on | IM19 | IM19 | n/a | 276€ [P12] | Over |
| SparkFun GNSS Flex pHAT ZED-X20P + IM19 | ZED-X20P | IM19 | IM19 | Yes | $449.95 [P13] | Over |
| SparkFun RTK Torch | UM980 | IM19 | GGA spliced by firmware | Yes | Listed at $2,149.95. **Retired, no longer for sale** [P14] | No |
| SparkFun RTK Postcard | LG290P + ESP32-PICO | **None** | n/a | Yes (stock firmware) | $219.95 [P15] | No tilt |
| SparkFun RTK Facet (L-band/F9P) | ZED-F9P | None | n/a | (legacy firmware line) | $739.95 [P16] | No |
| SparkFun Facet FP (RTK_FACET_FP) | Detected at runtime [S2] | IM19 (`GNSS_CARD=OEM`, tilt flag true) [S3] | spliced GGA | Yes | **UNVERIFIED**. A "SparkPNT FPM" listing at $1,950 was seen but may not be the same product [P16] | No |
| SparkPNT TX2 (Torch X2) | LG290P [S2] | **No tilt** (housing tilt flag false) [S3] | n/a | Yes | $1,249.95 [P16] | No |
| Holybro H-RTK UM982 | UM982 dual antenna | Heading only, no IMU tilt | `HEADING`/`THS` | No | $249.99 [P17] | No (heading, over $200) |
| gnss.store UM982 boards | UM982 | Heading only | | No | €170-190 [P18] | Heading only |
| SparkFun LG580P breakout | LG580P dual antenna | Heading 0.1° | | No | $249.95 [P19] | Heading only |
| WitMotion WTRTK-982 | UM982 | Heading only. "The product does not have an internal IMU" [W1] | | No | $117.90 sale [W1] | Heading only |
| Allystar TAU951M-K2 | **L1+L5 only** | Built-in tilt [A1] | n/a | No | no price found | No (no L2/E6) |
| ComNav K803D | Full band incl. E6c | "Auto-IMU for 60° tilt" [C1] | ComNav | No | Alibaba K803 listings $680-$1,880 [P20] | Over |
| Unicore UM681A | **L1+L5 only** + 6-axis IMU [U4] | INS (automotive) | | No | ~$132 AliExpress [P21] | No |

### A.3 How tilt is enabled and output

**Unicore UM981S** (from Unicore's "UM981S Tilt Compensation" R1.1 instructions and the Reference Commands Manual R1.2) [U3][U5]:
1. Firmware must be the tilt-capable build. Check it with `VERSIONA` on COM1.
2. Lever arm, once: `CONFIG IMUTOANT OFFSET -0.025 0.031 0.040 0.010 0.010 0.010` (module center to antenna phase center, meters, plus uncertainties). Then `SAVECONFIG`.
3. If the module is not mounted flat: `CONFIG INS ANGLE <x> <y> <z>`.
4. **Every power-up:** `CONFIG INS SLANTMEAS` (enable tilt), then `CONFIG ANTENNADELTAHEN 2.190` (pole height in meters, phase center to tip).
5. Monitor `SLANTSTATUSA 1`. States are WAITING, STATIC, RTKNOFIX, MOVING, INSBIGERR and CONVERGENCE. Rock the pole until it reports CONVERGENCE.
6. Output: `SLANTAPA ONCHANGED` (ASCII) or `SLANTAPB ONCHANGED` (binary, Message ID 514). This gives the pole-tip lat/lon/height, standard deviations, **slant angle** and **slant azimuth**.
7. Disable with `CONFIG INS DISABLE`. Reset with `CONFIG INS RESET`.

The UM981 (non-S, agriculture/automotive) firmware instead uses INS logs such as `INSPVAX`/`INSPVAXA` and `CONFIG INS ATTITUDE ...` for vehicle navigation, not pole tilt [U6][U7]. **Buy the UM981S, not the UM981, for survey tilt.** The UM981S has 50 Hz RTK and 100 Hz IMU raw output [U1].

**IM19 (FMI) route, as implemented in SparkFun RTK Everywhere `Tilt.ino`** [S1]:
- The GNSS feeds IM19 UART2 at **115200 baud** ("It looks like the IM19 only supports 115200 baud"):
  - UM980: `BESTPOSB COM2 0.2`, `PSRVELB COM2 0.2`, `GPGGA COM2 0.2` (5 Hz) and `CONFIG COM2 115200` (GNSS_UM980.ino ~2155-2165).
  - LG290P: GGA, RMC and GST at 5 Hz or faster from UART3.
  - mosaic-X5: GGA, RMC and GST at 5 Hz from UART4.
  - ZED-X20P: from UART1.
- IM19 setup commands sent by the firmware: `LOAD_DEFAULT`, `GNSS_PORT=PHYSICAL_UART2`, `NAVI_OUTPUT=UART1,ON`, `LEVER_ARM=...` (or `LEVER_ARM2=` and `INSTALL_ANGLE=0,180,0` on the FP), `CLUB_VECTOR=0,0,<pole length>`, `GNSS_CARD=UNICORE` / `GNSS_CARD=OEM`, `WORK_MODE=408`, `HIGH_RATE=DISABLE`, `MEMS_OUTPUT=UART1,OFF`, `SET_PPS_EDGE=RISING`, `AHRS=ENABLE` and `MAG_AUTO_SAVE=ENABLE` (Tilt.ino ~407-473). They are sent as `AT+...` commands.
- The IM19 outputs a binary NAVI message on UART1 to the ESP32. The firmware **splices the compensated lat/lon/alt into the outgoing NMEA GGA** (`tiltApplyCompensationGGA()`), so the data collector "does not know anything is being tilt-compensated" [S1].
- Tilt-enabled housings in `settings.h`: Torch (`GNSS_CARD=UNICORE`) and Facet FP (`GNSS_CARD=OEM`). TX2, Postcard, EVK and Facet mosaic have no tilt [S3].
- The IM19 needs at least 5 Hz location data plus Doppler velocity. It is rated at 1 cm up to 30° and 2 cm up to 60° [P8][I1].
- The SparkFun IM19 breakout README says that with GGA, GST and RMC at 5 Hz plus PPS, the IM19 outputs a proprietary `GPFMI` NMEA sentence with the pole-tip position and roll/pitch/yaw [P8].

**Implication for esp32bt-bridge:** a pure transparent bridge cannot do the GGA splice. To use a UM981S or IM19 with stock field apps, add a small parser to the bridge that reads `SLANTAPA` or IM19 NAVI/`GPFMI` and rewrites the lat/lon/alt fields of `$GxGGA` before the sentence goes out over SPP/BLE. `Tilt.ino` is a working reference for the IM19 path. Treat this as engineering advice, not a sourced claim.

---


See also [WITMOTION.md](WITMOTION.md) for the WitMotion lineup.

## Sources
- [S1] SparkFun RTK Everywhere `Tilt.ino` (header comments lines 1-36, IM19 config ~407-473): https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware/blob/main/Firmware/RTK_Everywhere/Tilt.ino. IM19 feed in `GNSS_UM980.ino` ~2150-2170: https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware/blob/main/Firmware/RTK_Everywhere/GNSS_UM980.ino
- [S2] `Begin.ino` platform setup (RTK_TORCH, RTK_POSTCARD, RTK_FACET_FP, RTK_TORCH_X2): https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware/blob/main/Firmware/RTK_Everywhere/Begin.ino
- [S3] `settings.h` `productHousingPropertiesTable` (tilt flags, LEVER_ARM, GNSS_CARD): https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware/blob/main/Firmware/RTK_Everywhere/settings.h
- [U1] Unicore UM981S product page: https://en.unicore.com/products/um981S/
- [U2] UM981S product brief: https://jp.unicore.com/uploads/file/UM981S_Product_Brief_En_mail.pdf
- [U3] Unicore "UM981S Tilt Compensation" R1.1: https://cdn.shopify.com/s/files/1/0991/6262/0236/files/UM981S_Instructions_for_Tilt_Compensation_EN_R1.1.pdf?v=1773302181
- [U4] Unicore UM681A: https://en.unicore.com/products/um681/
- [U5] UM981S Reference Commands Manual R1.2: https://cdn.shopify.com/s/files/1/0991/6262/0236/files/UM981S_Reference_Commands_Manual_EN_R1.2.pdf?v=1773302181
- [U6] UM981 Reference Commands Manual R1.1: https://cdn.shopify.com/s/files/1/0991/6262/0236/files/UM981_Reference_Commands_Manual_EN_R1.1.pdf?v=1773302181
- [U7] UM981-Auto Reference Commands Manual (ArduSimple mirror): https://www.ardusimple.com/wp-content/uploads/2024/09/UM981-Auto_Reference-Commands-Manual_EN_R1.0.pdf
- [U8] Unicore UM982: https://en.unicore.com/products/um982/
- [I1] FMI IM19 Product Integration Guide v1.4.1: https://cdn.sparkfun.com/assets/6/c/c/a/0/IM19_Product_Integration_Guide_v1.4.1.pdf
- [A1] Acal BFi, Allystar TAU951M-K2: https://www.acalbfi.com/de/technologien/kommunikation/wireless-connectivity/gnss-und-gps/tau951m-k2-l1-band-lga-module/
- [C1] ComNav K803D datasheet: https://www.comnavtech.com/uploads/soft/20251017/aac971034c3a96c86aa52cd34e33f02f.pdf
- [B1] Bynav M20: https://www.bynav.com/en/products/gnss-boards/m2.html
- [W1] WitMotion WTRTK-982/980/960 product page: https://witmotion-sensor.com/products/rtk-gps-gnss-modules-centimeter-level-um982-um980-um960
- [W2] WitMotion WTRTK-M10/M20/M20D product page: https://witmotion-sensor.com/products/gnss-receiver-wtrtk-m10-full-constellation-full-frequency-module
- [W3] WitMotion WTRTK-M20D Data Sheet & User Manual V251230: https://cdn.shopify.com/s/files/1/0601/1712/3269/files/WTRTK-M20D_Manual.pdf
- [W4] wit-motion.com RTK listing: https://wit-motion.com/RTKPositioning.html and M20D page https://wit-motion.com/RTKPositioning/95.html
- [W5] wit-motion.com GNSS positioning listing: https://wit-motion.com/GNSSPositioning.html and WTGAHRS3 page https://wit-motion.com/GNSSPositioning/25.html
- [W6] WTGAHRS2 manual and datasheet (Amazon-hosted PDFs): https://m.media-amazon.com/images/I/C16mFVhxxES.pdf and https://m.media-amazon.com/images/I/81shBU19PDL.pdf
- [W7] WTGAHRS3-TTL manual v23-0214 (default 9600 baud, GPS 1 Hz fixed): https://cdn.shopify.com/s/files/1/0672/9409/files/WTGAHRS3-TTL_Manual.pdf?v=1725814939
- [W8] WitMotion RTK & GNSS collection: https://witmotion-sensor.com/collections/rtk-gnss
- [W9] Amazon WTGAHRS2 listing: https://www.amazon.com/-/es/industrial-Aceler%C3%B3metro-Giroscopio-Precisi%C3%B3n-Magnet%C3%B3metro/dp/B072ZZ83JZ
- [W10] DealBurn (Amazon used) WTGAHRS2: https://www.dealburn.fr/reconditionne/beidou-de-qualit-industrielle-gps-ahrs-imu-wtgahrs2-mpu9250-acclromtre-10-axes-gyroscope-angle-prcision-xy-005-magntomtre-pression-atmosphrique-latitude-longitude-vitesse-au-sol/?token=YzNhCoTEnh0Bw_wyYswwSTSn5b9eMmDUZebhrbyUUz4noTu20DAOM0b1HBPQIF2og
- [W11] WitMotion GPS-IMU & INS collection: https://witmotion-sensor.com/collections/gps-imu-ins
- [W12] WitMotion WT61 protocol (0x55 frame, checksum): https://wit-motion.gitbook.io/witmotion-sdk/wt61-protocol/wt61-communication-protocol
- [W13] WitMotion Python SDK quick start (0x55 / 0xFF 0xAA): https://wit-motion.gitbook.io/witmotion-sdk/wit-standard-protocol/sdk/python_sdk-quick-start
- [W14] WitMotion BLE 5.0 protocol: https://wit-motion.gitbook.io/witmotion-sdk/ble-5.0-protocol/bluetooth-5.0-communication-protocol
- [W15] WTGAHRS1/2 shared manual (Amazon-hosted): https://m.media-amazon.com/images/I/C1DUv30JG3S.pdf
- [P1] AliExpress search "imu integrated": https://www.aliexpress.com/w/wholesale-imu-integrated.html
- [P2] AliExpress search (JA) "tilt compensation": https://ja.aliexpress.com/w/wholesale-tilt-compensation.html and https://www.aliexpress.com/w/wholesale-rtk-enabled-gnss-board.html
- [P3] gnss.store ELT0260: https://gnss.store/products/elt0260
- [P4] gnss.store ELT0261: https://gnss.store/products/elt0261
- [P5] ArduSimple simpleRTK3B Micro Unicore: https://www.ardusimple.com/product/simplertk3b-micro-unicore/
- [P6] SparkPNT GNSS Flex Module LG290P & IM19: https://www.sparkfun.com/sparkpnt-gnss-flex-module-lg290p-im19-imu.html
- [P7] SparkFun GNSS Flex pHAT LG290P & IM19: https://www.sparkfun.com/sparkfun-gnss-flex-phat-lg290p-im19-imu.html
- [P8] SparkFun 9DoF IMU Breakout - IM19: https://www.sparkfun.com/sparkfun-9dof-imu-breakout.html and README https://github.com/sparkfun/SparkFun_IM19_IMU_Breakout
- [P9] AliExpress search "Unicore UM980": https://www.aliexpress.com/w/wholesale-Unicore-UM980.html
- [P10] gnss.store UM981 collection: https://gnss.store/collections/unicore-um981
- [P11] ArduSimple dual GNSS / sensor fusion page: https://www.ardusimple.com/dual-gnss-rtk-receivers-and-sensor-fusion/
- [P12] ArduSimple Tilt Compensation Plugin: https://www.ardusimple.com/product/tilt-compensation-plugin-for-rtk-smart-antenna/
- [P13] SparkFun news, ZED-X20P & LG290P Flex pHATs: https://news.sparkfun.com/14629
- [P14] SparkFun RTK Torch: https://www.sparkfun.com/sparkfun-rtk-torch.html
- [P15] SparkFun RTK Postcard: https://www.sparkfun.com/sparkfun-rtk-postcard.html
- [P16] SparkFun RTK Facet page (catalog sidebar shows Facet $739.95, TX2 $1,249.95, "SparkPNT FPM" $1,950.00): https://www.sparkfun.com/sparkfun-rtk-facet.html
- [P17] Holybro H-RTK UM982: https://holybro.com/products/h-rtk-unicore-um982
- [P18] gnss.store UM982 collection: https://gnss.store/collections/um982-gnss-modules
- [P19] SparkFun LG580P breakout: https://www.sparkfun.com/sparkfun-quadband-gnss-rtk-with-heading-breakout-lg580p-qwiic.html
- [P20] ComNav Alibaba store: https://comnavtech.m.en.alibaba.com/
- [P21] AliExpress search (TH): https://th.aliexpress.com/w/wholesale-Gps-GLONASS-galileo-beidou.html
- [P22] AliExpress search "rtk gnss gps modules": https://www.aliexpress.com/w/wholesale-rtk-gnss-gps-modules.html
- [P23] gnss.store Bynav collection: https://gnss.store/collections/bynav-gnss-modules
