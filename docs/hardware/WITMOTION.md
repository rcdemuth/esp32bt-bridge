# WitMotion GNSS and GNSS+IMU products, Dec 2026

> Part of the hardware research set. Start with [SUMMARY.md](SUMMARY.md). Research date 2026-12-21; prices are as of that date and exclude shipping, tax and tariffs.


Prepared 2026-12-21. **All URLs were accessed on 2026-12-21.** Prices are list prices on that date, excluding shipping, VAT and tariffs. AliExpress prices fluctuate. **UNVERIFIED** marks claims without primary confirmation.

---

## Part B: WitMotion GNSS products

### B.1 Bottom line
- **The "M10/M20" Robert remembers is almost certainly WitMotion's WTRTK-M series** (WTRTK-M10, WTRTK-M20, WTRTK-M20D). These are RTK boards built on **Bynav (BeiYun) M10/M20/M20D modules** (Bynav "Alice" 22 nm SoC), not u-blox M10 [W2][W3][W4]. "M20" here refers to the Bynav M20 module, not a u-blox part. WitMotion does not use "M10" for u-blox MAX-M10 or NEO-M10 in any listing found.
- **WitMotion's AHRS/GPS-IMU products (WTGAHRS2/3/5, WTGPS, WTGPS-300P) are single-band, metre-class GNSS with no RTK** [W5][W6][W7]. WitMotion's own spec pages do not name the GNSS chip in any of them.
- **WitMotion also sells Unicore boards:** WTRTK-980 (UM980), WTRTK-982 (UM982) and WTRTK-960 (UM960). These are multi-band RTK but **have no IMU** [W1].
- **No WitMotion product meets "multi-band RTK plus tilt".** The RTK boards have no IMU, and the IMU boards have no RTK. Pairing a WTRTK board with a WitMotion AHRS does not give survey-grade pole tilt without your own fusion code.

### B.2 Product table

| WitMotion model | GNSS chip | Bands | RTK | IMU / AHRS | Interface, protocol | Price (2026-12-21) | Meets spec? |
|---|---|---|---|---|---|---|---|
| **WTRTK-M10** | Bynav ("BeiYun") **M10** [W2] | BDS B1I/B2I/B2a/B3I. GPS **L1CA only**. GLO G1/G2. GAL E1/E5a/E5b. QZSS L1CA/L1C [W2] | Y, 10 Hz. 0.8 cm+1 ppm H (the page also says 1 cm+1 ppm, inconsistent) [W2] | None stated | TTL UART1+UART2, **115200**, NMEA-0183 [W2] | **$56.90-$62.90** [W2] | No (no GPS L2/L5 or E6, no IMU) |
| **WTRTK-M20** | Page says "BeiYun M20D". Probably Bynav M20 [W2] | BDS B1I/B2I/B2b/B3I. GPS L1CA. GLO G1/G2. GAL E1/E5a/E5b [W2] | Y, 10 Hz | None stated | TTL, 115200, NMEA | Not listed individually [W2] | No |
| **WTRTK-M20D** | Bynav **M20D** ("Alice" SoC). The manual credits "Beiyun Technology" [W3]. The wit-motion.com list page wrongly says "UM982" [W4] | Main: BDS B1I/B2I/B1C*/B2b(PPP)*. GPS L1 C/A, L1C*, **L2**. GLO G1/G2. **GAL E1/E5b**. QZSS L1/L2. Slave: L1/L2 [W3] | Y, 10 Hz. Dual-antenna heading 0.2°/1 m [W3] | None stated | TTL, **115200**, NMEA (GNGGA). RTCM in via RTKLIB strsvr in the manual [W3] | Not listed individually [W2] | No (no E6, no IMU) |
| **WTRTK-980** | Unicore **UM980** per product page [W1]. The wit-motion.com list page wrongly says "um960" [W4] | GAL incl. **E6** [W1] | Y, 50 Hz | **None** ("does not have an internal IMU") [W1] | Type-C/UART/PPS, **115200**, NMEA | Variant price not shown. Page range $10.80-$415.62 [W1] | Multi-band RTK yes. Tilt no |
| **WTRTK-982** | Unicore **UM982** [W1] | WitMotion lists GAL E1/E5a/E5b (no E6). Unicore's spec lists E6 on the master antenna [W1][U8] | Y, 20 Hz, heading 0.1° | None | as above, 4800-921600 baud | **$117.90** sale (reg. $192.00) [W1] | Heading only |
| **WTRTK-960** | Unicore **UM960** [W1] | Same list as WTRTK-982 per WitMotion [W1] | Y, 20 Hz | None | as above | Not shown [W1] | No tilt |
| WTRTK-LTE / -LORA / "with 4G board" / WTRTK982-LTE-G | Accessory or comms variants of the above [W1] | | | | | In the $10.80-$415.62 range [W1] | n/a |
| WitMotion "Unicore UM982 UM980 Dual RTK GNSS Module ... Sensor Board" (AliExpress/WitMotion store) | UM982/UM980 [W8][P22] | | Y | None | | "From $25.00" WitMotion [W8]. AliExpress $29.43 [P22]. The low "from" price is probably an antenna or accessory variant (**UNVERIFIED**) | No tilt |
| **WTGAHRS1** | **UNVERIFIED** (only mentioned in manuals as part of the "GPS IMU series") [W6] | Single-band (inferred) | N | 9-axis AHRS | WitMotion 0x55 protocol | Not currently listed | No. Legacy product |
| **WTGAHRS2** | **Not named** by WitMotion [W6] | "Beidou + GPS". GPS "Position Accuracy: 2.5m" [W6] | **N** | 10-axis (MPU9250 per Amazon title) + barometer [W9] | TTL. WitMotion 0x55 frames. "GPS Original" mode passes raw NMEA [W6] | Amazon used €93.25 (reg. €135.50) [W10]. Not on WitMotion's current GPS-IMU collection | No |
| **WTGAHRS3** | **Not named** [W5][W7] | "Positioning accuracy: 1.5m", external antenna. GPS rate **fixed at 1 Hz** [W7] | **N** | 6-axis (XY 0.2°, Z 0.5°) [W5] | TTL/232/485. **Default 9600 baud**. 0x55 protocol, 0.2-200 Hz IMU rate [W7] | **$89.60** sale (reg. $108.00) [W11] | No |
| WTGAHRS5 | Not named | "Positioning accuracy: 2.5m", built-in antenna [W5] | N | 6-axis | RS485 [W5] | Not found | No |
| **WTGPS** | Not named | "BD, GPS, GLONASS, QZSS", NMEA0183 [W11] | N | None | UART NMEA | From $21.00 [W11] | No |
| **WTGPS-300P** | Not named | "GPS/GNSS/BDS/GLONASS", sub-metre. INS dead reckoning (ADR/UDR) [W5][W11] | N ("without centimetre corrections") [W11] | 6-axis INS | NMEA + binary attitude, UART/RS485 [W11] | From $10.80 [W11] | No |

\* Marked by the vendor as firmware-dependent or optional.

### B.3 WitMotion protocol notes (for the AHRS products)
- These are 11-byte frames starting with `0x55`, followed by a type byte, 8 data bytes (little-endian int16 pairs) and a checksum equal to the low byte of the sum of the preceding bytes. Host commands start with `0xFF 0xAA` [W12][W13].
- Confirmed types: `0x51` acceleration, `0x52` angular rate, `0x53` angle (roll/pitch/yaw), `0x59` quaternion [W12][W14].
- The GPS-related frames are commonly documented as `0x57` lat/lon, `0x58` GPS height/heading/ground speed and `0x5A` satellite count and DOP. That mapping is **UNVERIFIED** here because the WTGAHRS2/3 manual text that would confirm it could not be extracted. The manuals do confirm "Location", "PDOP" and "Positioning Accuracy" output options for the WTGAHRS series [W6][W15].
- Because the WTGAHRS GPS updates at only 1 Hz with 1.5-2.5 m accuracy [W6][W7], these boards are unsuitable as survey GNSS. At most, the AHRS could be a crude tilt sensor (roll/pitch 0.05-0.2°) feeding your own lever-arm math. That would be heading-sensitive and much worse than the UM981S or IM19 solutions, which fuse IMU with RTK.

### B.4 What "M2/M10/M20" could mean
| Interpretation | Evidence | Verdict |
|---|---|---|
| WitMotion **WTRTK-M10 / M20 / M20D** (Bynav M10/M20/M20D) | WitMotion listings and manual [W2][W3] | **Best match** for "WitMotion devboard with an M10/M20-type receiver" |
| Bynav M20 / M20D / M21D modules sold by others (for example gnss.store "M20 Mic" from €130) | [B1][P23] | Same silicon, different boards |
| u-blox M8 / M10 (single-band, NEO-M8N, MAX-M10S) | No WitMotion listing names u-blox [W5][W11] | WTGAHRS GPS might be M8-class, but this is **UNVERIFIED** |
| Unicore UM-series sold by WitMotion | WTRTK-980/982/960 [W1] | Multi-band RTK, no IMU |

---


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
