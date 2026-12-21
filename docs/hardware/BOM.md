# DIY GNSS/RTK Survey Rover: Off-the-Shelf Components and Sample BOM

> Part of the hardware research set. Start with [SUMMARY.md](SUMMARY.md). Research date 2026-12-21; prices are as of that date and exclude shipping, tax and tariffs.


Prepared 2026-12-21 for a WV DOH archaeology rover build (ESP32 BlueSMiRF v2 Bluetooth bridge + multi-band RTK GNSS + tilt IMU, single-cell Li-ion, USB-C charging, 2 m survey pole).

**Price conventions**
- Prices were read from the vendor pages or search listings on **2026-12-21** (the access date for every price below unless noted). They are single-unit USD prices **before shipping, sales tax and tariffs**.
- AliExpress and Amazon prices change daily and often show "new shopper" or coupon discounts. Treat them as ballpark figures.
- **EST** marks an engineering estimate with no verified listing. Confirm EST items before ordering.

---

## 1. Power budget and battery sizing

| Load | Typical power | Basis |
|---|---|---|
| GNSS receiver (UM980 / LG290P class) | ~0.5 W | SparkFun lists UM980 consumption at "about ~480mW" ([SparkFun UM980 docs](https://docs.sparkfun.com/SparkFun_UM980_Triband_GNSS_RTK_Breakout/single_page/)) |
| Active antenna LNA | 0.05-0.15 W | EST (typically 20-45 mA at 3.3-5 V) |
| ESP32-PICO-MINI-02 with Bluetooth SPP streaming | 0.3-0.5 W | EST |
| Tilt IMU (IM19 / UM981S internal / BNO085) | <0.1 W | EST |
| **Design total** | **~1.2 W** | The figure given in the brief |

Runtime = cell Wh x 0.85 (regulator efficiency plus usable-capacity derating) / load W:

| Battery | Energy | 1.0 W | **1.2 W** | 1.5 W |
|---|---|---|---|---|
| LiPo 2500 mAh (Adafruit #328) | 9.25 Wh | 7.9 h | **6.6 h** | 5.2 h |
| 1x 18650 3500 mAh (Samsung 35E) | 12.6 Wh | 10.7 h | **8.9 h** | 7.1 h |
| 2x 18650 in parallel (2x 35E) | 25.2 Wh | 21.4 h | **17.8 h** | 14.3 h |
| Li-ion pack 4400 mAh (Adafruit 2x18650) | 16.28 Wh | 13.8 h | **11.5 h** | 9.2 h |
| Li-ion pack 10050 mAh (Adafruit) | 37.19 Wh | 31.6 h | **26.3 h** | 21.1 h |

Recommendation: plan on **>=15 Wh**, enough for a full field day with cold-weather margin. Li-ion capacity drops noticeably near freezing, which matters for WV winter fieldwork.

**18650 vs. LiPo pouch**
- **18650 cells** are cheap, robust in a pole-mounted box, swappable and easy to source. A good cell (Samsung 35E, Molicel P28A) costs about $5-8.
  - Cells sold bare ("no protection circuit") need a protection board. Most TP4056 modules include a DW01A + 8205A protection stage. Alternatively, buy protected button-top cells (Samsung 35E protected listed at $11.99).
- **LiPo pouches** are thinner and come with a JST-PH connector and built-in protection (Adafruit packs). They are mechanically fragile: puncture and swelling are risks on a pole that gets dropped. Charge them at no more than 0.5C (Adafruit recommends 1200 mA max for the 2500 mAh pack).

Sources:
- [Adafruit 2500 mAh LiPo, $14.95](https://www.adafruit.com/product/328)
- [18650BatteryStore flat-top list: Samsung 35E $5.99, Molicel P28A $7.99](https://www.18650batterystore.com/collections/flat-top-18650-batteries)
- [Adafruit LiIon category: 4400 mAh pack $19.95, 10050 mAh $29.95](https://www.adafruit.com/category/917)
- [Protected 35E, $11.99](https://www.18650batterystore.com/collections/protected-button-top-18650-batteries)

---

## 2. Chargers and power-path

| Part | Board / source | Price | Power path? | Notes |
|---|---|---|---|---|
| **TP4056** (USB-C, with DW01A protection) | AITRIP 10-pack, [Amazon](https://www.amazon.com/clp/B08DNK398S) | $7.99 / 10 | **No** | Linear 1 A charger; charge current is set by a resistor (default 1 A). |
| **MCP73831** | Adafruit Micro-Lipo USB-C #4410, [Adafruit](https://www.adafruit.com/product/4410) | $5.95 | **No** | 100 mA default, 500 mA with a jumper. Fine for small cells but too slow to fill a 7000 mAh pack overnight. |
| **BQ24074** | Adafruit Universal USB/DC/Solar #4755, [Adafruit](https://www.adafruit.com/product/4755) | $14.95 | **Yes** | Up to 1.5 A charge. Accepts 5-10 V USB/DC/solar. LOAD output is capped at 4.4 V, so it is safe to feed a 3.3 V buck-boost. Optional 10K NTC input is recommended outdoors. |
| **BQ24075 + BQ27441** | SparkFun Battery Babysitter PRT-13777, [SparkFun](https://www.sparkfun.com/sparkfun-battery-babysitter-lipo-battery-manager.html) | $23.95 | **Yes** | Charger and fuel gauge on one board. Uses Micro-USB (EST; verify the connector). |
| **BQ25895 / BQ25896** | Bare IC, [TI](https://www.ti.com/product/BQ25895/part-details/BQ25895RTWR) | $2.557 (1-99) | **Yes** (NVDC) | I2C-controlled 5 A switching charger with 3.9-14 V input, BC1.2/D+/D- detection, an ADC and a 5 V boost (OTG) output. No common hobby breakout was found; budget for a custom PCB. |
| **IP5306 / IP5310** (power-bank SoC) | AliExpress/Amazon modules, about $1-3 (EST) | — | Partial | **Gotcha:** the boost output shuts off if the load stays below about 45 mA for 32 s ([done.land](https://done.land/components/power/powersupplies/battery/chargers/charge-discharge/ip5306/); [Lonely Binary](https://learn.lonelybinary.com/fundamentals/power/charging-while-it-runs)). The rover draws more than 45 mA from 5 V in normal use, but deep-sleep or idle states can trip it. The output is also 5 V, so it has to be regulated back down to 3.3 V. Avoid unless you use an I2C variant with auto-off disabled. |
| **USB-C PD trigger** (ZY12PDN) | Acxico/AITRIP, [Amazon](https://www.amazon.com/Acxico-Trigger-Detector-Charging-Terminal/dp/B083XM3N59) | ~$5-10 (EST; the listing hides the price) | — | Requests 9/12/15/20 V from a PD charger. Only useful with a charger that accepts more than 5 V (BQ24074 accepts up to 10 V; BQ25895 up to 14 V). Not needed for a 1.2 W rover. |

**TP4056 pros and cons**
- Pros: very cheap, includes protection, and USB-C versions are common.
- Cons:
  - No power path. Running the rover while charging confuses charge termination, because the load current keeps the charger from seeing the termination current.
  - Linear charging gets hot at 1 A.
  - No thermistor on most modules.
  - Clone quality varies.
- Acceptable for a budget build if you **charge with the rover switched off**.

**Pick for the recommended tier: BQ24074 (Adafruit).** It gives a true load-sharing power path with a USB-C input. Its power-path behavior is documented in the [Adafruit learn guide PDF](https://cdn-learn.adafruit.com/downloads/pdf/adafruit-bq24074-universal-usb-dc-solar-charger-breakout.pdf); confirm the jack type on the product page.

---

## 3. Fuel gauges (I2C)

| IC | Board | Price | I2C addr | Notes |
|---|---|---|---|---|
| **MAX17048** (1S) / MAX17049 (2S) | Adafruit #5580 (STEMMA QT) | $5.95, [Adafruit](https://www.adafruit.com/product/5580) | 0x36 (fixed; per datasheet) | ModelGauge SOC with no sense resistor; 3 uA hibernate and 23 uA active ([datasheet](https://docs.sparkfun.com/SparkFun_Thing_Plus_ESP32_WROOM_C/component_documentation/MAX17048.pdf)). |
| MAX17048 | SparkFun LiPo Fuel Gauge TOL-20680 | $13.95, [SparkFun](https://www.sparkfun.com/sparkfun-lipo-fuel-gauge.html) | 0x36 | The Qwiic version (SPX-17715) is listed as discontinued at some resellers. |
| **BQ27441-G1A** | SparkFun Battery Babysitter | $23.95 (charger included) | 0x55 (per TI datasheet) | Impedance Track with a sense resistor: reports current, power and remaining mAh. Needs the design capacity configured. |
| **LC709203F** | Adafruit board (discontinued in Feathers since 2023) | — | 0x0B (fixed) ([Adafruit guide](https://learn.adafruit.com/adafruit-lc709203f-lipo-lipoly-battery-monitor/arduino-use)) | Adafruit replaced it with the MAX17048 in 2023 ([note](https://learn.adafruit.com/adafruit-esp32-s3-feather/battery-monitor-lc709203f)). Avoid for new designs. |

Pick: **MAX17048**. It is cheap, plug-and-play over Qwiic, and adequate for a percentage readout. Choose the BQ27441 only if you want measured mA and mAh.

Address check:
- 0x36 does not collide with the BNO085 (0x4A/0x4B) or the IM19 (UART, not I2C).
- 0x0B and 0x55 are free on this bus.
- **0x36 and 0x55 are from the vendor datasheets and were not re-verified in this session.**

---

## 4. Regulators and GNSS noise

| Part | Type | Price | Notes |
|---|---|---|---|
| **Pololu S9V11F3S5** | Buck-boost, 3.3 V (5 V selectable), 1.5 A, 2-16 V input | $5.95, [Pololu](https://www.pololu.com/product/2872) | 0.3 mA max quiescent. The #2873 variant has a 3.0 V low-voltage cutoff (same price), which is useful for protecting a bare cell. |
| **Pololu S7V8F3** | Buck-boost, 3.3 V, 500 mA-1 A, 2.7-11.8 V input | $9.95, [Pololu](https://www.pololu.com/product/2122) | Over 90% typical efficiency. |
| TPS63020 / TPS63802 / TPS63001 | TI buck-boost ICs | ~$1.5-3 at the IC level (EST) | For a custom PCB. The TPS63802 has very low IQ and is a good single-cell 3.3 V choice. |
| AP2112K-3.3 | LDO, 600 mA | ~$0.10-0.40 (EST, LCSC) | Common on SparkFun boards. |
| TLV757P / MIC5504 | LDO, 1 A / 300 mA | ~$0.10-0.50 (EST) | Lower noise than the AP2112K. |

**Why buck-boost:** a Li-ion cell runs from 4.2 V down to about 3.0 V, which crosses 3.3 V. A plain LDO drops out below about 3.5 V and wastes roughly the last 20% of capacity.

**GNSS noise considerations**
- GNSS front ends are sensitive to switcher ripple, especially in the 1-2 MHz range and its harmonics coupling into the LNA bias.
- Best practice is buck-boost to about 3.6-3.8 V, then a low-noise LDO to 3.3 V for the GNSS and antenna bias. Alternatively, rely on the GNSS breakout's own onboard LDO, which most SparkFun breakouts have.
- Keep the switcher and the ESP32 radio physically away from the GNSS RF input and the antenna cable.
- Ferrite-bead plus capacitor filtering on the antenna-bias (VANT) supply helps.
- The SparkFun UM980 breakout has VANT/BT-VCC voltage-select jumpers ([product page](https://www.sparkfun.com/sparkfun-triband-gnss-rtk-breakout-um980.html)).

---

## 5. GNSS receivers and tilt IMUs (for the BOM)

| Part | Price | Source | Notes |
|---|---|---|---|
| SparkFun Quadband GNSS RTK Breakout, LG290P (Qwiic) GPS-26620 | $189.95 | [SparkFun](https://www.sparkfun.com/sparkfun-quadband-gnss-rtk-breakout-lg290p-qwiic.html) | L1/L2/L5/L6(E6). |
| SparkFun Triband GNSS RTK Breakout, UM980 GPS-23286 | $459.95 | [SparkFun](https://www.sparkfun.com/sparkfun-triband-gnss-rtk-breakout-um980.html) | The premium-priced UM980 option. |
| SparkPNT GNSS Flex Module, LG290P & IM19 IMU GPS-29469 | $249.95 | [SparkFun](https://www.sparkfun.com/sparkpnt-gnss-flex-module-lg290p-im19-imu.html) | Integrated tilt. Needs a Flex carrier (pHAT/breakout) that is not priced here. |
| SparkFun 9DoF IMU Breakout, IM19 SEN-30381 | $199.95 | [SparkFun](https://www.sparkfun.com/sparkfun-9dof-imu-breakout.html) | RTK tilt IMU; SparkFun quotes 0.05 deg roll/pitch. Fed by the GNSS solution. |
| AliExpress UM980 dev boards | ~$132-143 | [AliExpress search](https://www.aliexpress.com/w/wholesale-Unicore-UM980.html) | Watch for counterfeit or relabeled modules. Listings as low as $24-30 are almost certainly not real UM980 boards. |
| AliExpress UM980/UM981S board with BLE+SPP | $185.69 | [AliExpress search](https://www.aliexpress.com/w/wholesale-um980-bluetooth-mini.html) | **Confirm that the UM981S variant is the one selected.** The UM981S has a built-in IMU and tilt compensation ("10 mm + 0.7 mm/deg tilt; <2.5 cm within 30 deg") per the [Unicore brief](https://jp.unicore.com/uploads/file/UM981S_Product_Brief_En_mail.pdf); see also [Unicore UM981S](https://en.unicore.com/products/um981S/). |
| Adafruit BNO085 9-DOF (STEMMA QT) #4754 | $29.50 | [Adafruit](https://www.adafruit.com/product/4754) | **Not survey-grade tilt.** See the note below. |
| SparkFun BlueSMiRF v2 WRL-24113 / JST WRL-30414 | $10.95 / $12.95 | [SparkFun](https://www.sparkfun.com/sparkfun-bluesmirf-v2.html), [JST version](https://www.sparkfun.com/sparkfun-bluesmirf-v2-jst.html) | ESP32-PICO-MINI-02, serial up to 921600 bps. |

**Tilt note: why the BNO085 does not do tilt compensation**
- Tilt compensation needs accurate pitch and roll plus **heading**.
- At 2 m pole height, each 1 deg of tilt error moves the computed tip about 3.5 cm (2 m x tan 1 deg).
- A magnetometer-based heading near a steel-tipped aluminum pole and electronics is easily off by several degrees.
- GNSS-aided IMUs (IM19, UM981S) solve heading by moving or "shaking" the pole during initialization. That is why both tiers below use one.
- A BNO085 is fine as an electronic bubble: it can flag "pole not plumb" before a shot.

---

## 6. Antennas (multi-band)

Rover antennas should have:
- a 5/8"-11 thread for direct pole mounting;
- an LNA powered by 3.3-5 V over the coax;
- a stable phase center, ideally with NGS calibration;
- E6 support if you want Galileo HAS / QZSS MADOCA PPP, or L-band.

| Antenna | Bands / E6 | Mount / connector | Price | Source / notes |
|---|---|---|---|---|
| **SparkFun SPK6618H** GPS-21801 | L1/L2/L5/**E6**, NGS-certified | **5/8"-11**, TNC-F; 38 dB LNA | $169.95 | [SparkFun](https://www.sparkfun.com/gnss-multi-band-l1-l2-l5-surveying-antenna-tnc-spk6618h.html). LNA supply voltage is not listed on the product page (datasheet v1.4 is linked there). |
| SparkFun TOP106 GPS-17751 | L1/L2 only | 5/8"-11, TNC | $199.95 | [SparkFun](https://www.sparkfun.com/gnss-multi-band-l1-l2-surveying-antenna-tnc-top106.html). Superseded for tri/quad-band receivers. |
| u-blox ANN-MB2 (SparkFun GPS-27500) | L1/L2/L5/E6/B3/L-band | Magnetic/screw, SMA, 5 m cable | $119.95 | [SparkFun](https://www.sparkfun.com/multi-band-l1-l5-active-gnss-antenna-standard-precision-with-3m-cable-and-sma-connector.html). Patch with no NGS calibration; better for vehicles than poles. |
| ArduSimple Calibrated Survey **Tripleband** AS-ANT3B-CAL-01 | L1/L2/L5/L6(**E6**), NGS-calibrated, +/-1 mm PCE | TNC; includes cables | EUR 199 | [ArduSimple](https://www.ardusimple.com/product/calibrated-survey-gnss-quadband-antenna-ip67/). Ships from Spain. |
| ArduSimple Calibrated Survey Multiband (L1/L2) | L1/L2 only | TNC | EUR 149 | [ArduSimple](https://www.ardusimple.com/product/calibrated-survey-gnss-multiband-antenna-ip67/). |
| Beitian BT-208 / BT-800S / BT-300S family | Listing covers L1/L2/L5, **E6**, L-band; +/-2 mm phase-center error | TNC | BT-208 $102.88 (Amazon), $90.88 (Beitian store) | [Amazon](https://www.amazon.com/Beitian-Precision-Reliability-Positioning-Applications/dp/B0C7ZMSXY6), [Beitian store](https://store.beitian.com/collections/gnss-antenna). **BT-800D is L1/L2 only (E5b, no E6)** per the [Alibaba listing](https://germany.alibaba.com/product-detail/BT-800D-IP67-Waterproof-Rugged-RTK_1601847131172.html). Confirm the exact variant's bands before buying. |
| Beitian BT-606 quadrifilar helix | "Full-band" helical | SMA-J | $42.88 | [Beitian](https://store.beitian.com/products/beitian-3-18v-gnss-rtk-uav-helix-antenna-beidou-glonass-galileo-gps-antenna-sma-j-connector-bt-560a). 3-18 V LNA. A helix has a less stable phase center than a survey "UFO" antenna, and no 5/8" mount. |
| Harxon HX-CH7609A helix | GPS/GLO/GAL/BDS + L-band; 43.6 x 40.8 mm, 30.5 g | Screw mount | ~EUR 86 ex-VAT (GNSS24 listing; EST mapping) | [geo-matching](https://geo-matching.com/products/helix-antenna-hx-ch7609a), [GNSS24](https://gnss24.de/en/collections/helix-antennen). A drone antenna; light but small ground plane. |
| Harxon HX-CSX601A survey | Full band (L5 confirmed), NGS-certified, IP67 | Pole mount, TNC | JPY 59,400 (~$380, EST conversion) | [Geosense JP](https://store.shopping.yahoo.co.jp/geosense2/csx601a.html), [Harxon](https://en.harxon.com/products/survey-gnss-antenna.html). |
| Tallysman/Calian TW7972 | L1/L2/L5 + L-band (**no E6** listed) | Magnetic/screw, SMA | EUR 332-335 | [Farnell FR](https://fr.farnell.com/tallysman-wireless/33-7972-00-3000/antenne-gnss-1-557-1-606ghz-32db/dp/3255492), [Calian](https://www.calian.com/advanced-technologies/gnss_product/tw7972-triple-band-gnss-antenna-with-l-band/). Excellent filtering, but the price is high for a DIY build. |
| AliExpress EM-609 / HA-609 helix | L1/L2/L5 | SMA | ~$39-54 | [AliExpress](https://www.aliexpress.com/w/wholesale-gnss-rtk-antenna-drone.html). Quality varies. |
| AliExpress AK700 survey | L1/L2/L5 full band | TNC (EST) | ~$43 | Same search. E6 not stated. |

**Picks**
- **Recommended: SPK6618H.** It has E6, a 5/8"-11 mount and NGS certification at the lowest price among E6-capable survey antennas found.
- **Budget: Beitian BT-208 / BT-800S-class.** Verify E6 on the specific listing.

---

## 7. RF cables and connectors

- **TNC** (antenna side) to **SMA** (receiver side). SparkFun reinforced SMA-M to TNC-M cables:
  - 300 mm CAB-21739: **$19.50** ([SparkFun](https://www.sparkfun.com/reinforced-interface-cable-sma-male-to-tnc-male-300mm.html))
  - 10 m CAB-21740: **$42.95** ([SparkFun news](https://news.sparkfun.com/6576))
  - SYV-50-3 cable loses about 0.7 dB/m at 1.8 GHz, so keep runs short. About 0.3 m is ideal when the electronics box sits just under the antenna.
- **U.FL/IPEX**: fragile and rated for only about 30 mate cycles. Use it only inside the box, as a pigtail to an SMA bulkhead.
- **MMCX**: snap-on and more robust than U.FL; common on drone GNSS boards.
- **JST-GH** (locking; SparkFun RTK radio/BT ports, Holybro radios) and **JST-SH / Qwiic** (4-pin I2C, non-locking; secure it with hot glue or tape on a pole that vibrates).
- **Waterproof bulkheads**:
  - GX12/GX16 aviation connectors: about $1-2 per set in 5-10 packs (EST; the [Amazon listing](https://www.amazon.com/clp/B0BXWTX5WP) shows $8.90).
  - M8/M12 A-coded industrial connectors: better sealing, IP67 when mated, about $3-8 per pair (EST).
  - A USB-C waterproof panel-mount jack with a cap: about $5-10 (EST).
  - An SMA/TNC bulkhead with an O-ring.

---

## 8. Enclosures and pole hardware

| Item | Price | Source | Notes |
|---|---|---|---|
| Hammond 1554E2GY polycarbonate, 90 x 90 x 60 mm, IP68 | $21.95 | [DigiKey](https://www.digikey.com/en/products/detail/hammond-manufacturing/1554E2GY/2359929) | Smoke-lid version 1554E2GYSL is $26.01. Polycarbonate is RF-transparent, so Bluetooth works through it. |
| Generic IP65 ABS junction box | ~$8-15 | EST (Amazon/AliExpress) | Check that the gasket is actually continuous. |
| 3D-printed PETG/ASA housing | ~$5-10 in filament | EST | ASA is UV-stable. PLA softens in summer sun. Add a gasket groove plus a TPU gasket. |
| AdirPro 2 m aluminum 2-piece GPS rover rod (5/8"-11 male, 40-minute vial, bag) | $66.49 | [Walmart](https://www.walmart.com/ip/AdirPro-2-m-Two-Piece-GPS-Rover-Rod-Green/15336007812) (listed out of stock); [Amazon](https://www.amazon.com/AdirPro-Two-Piece-GPS-Rover-Yellow/dp/B011MOVM18) (price not shown) | Many alternative 2 m aluminum and carbon rods exist on Amazon ([example](https://www.amazon.com/clp/B0H75V6XHY)). |
| 5/8"-11 female-to-female coupler / antenna standoff | ~$10-20 | EST | Lets you sandwich the electronics box between the pole and the antenna. **Measure and record the antenna reference point (ARP) height.** |
| Pole clamp for phone/data collector (e.g., Seco/AdirPro style) | ~$15-30 | EST | |
| Bubble level | Usually built into the rod | — | Check and calibrate the vial; with tilt compensation it is a fallback. |

---

## 9. Correction links

| Option | Price | Notes |
|---|---|---|
| **NTRIP over phone** (SW Maps, Lefebure NTRIP Client on Android) via the BlueSMiRF | $0 hardware | Best fit for this rover. The phone pulls RTCM from a CORS/NTRIP caster and sends it to the receiver over Bluetooth SPP. SparkFun lists Bluetooth/USB NTRIP as 10+ km baseline sources ([RTK Everywhere priorities](https://docs.sparkfun.com/SparkFun_RTK_Everywhere_Firmware/menu_corrections_priorities/)). Needs cell coverage, which is limited in parts of WV. |
| **ESP-NOW** (ESP32 to ESP32, 2.4 GHz) | $0 extra if both ends are ESP32 | SparkFun lists it at about 100 m ("ESP-NOW (100m OSR Baseline)"). Short range only. |
| **EBYTE E22-900T22D** (SX1262, 22 dBm, UART) | ~$6-10 each (EST; the vendor page hides the price) | [EBYTE](https://www.cdebyte.com/products/E22-900T22D). Default 868.125 MHz: **retune to 902-928 MHz in the US**. RTCM runs about 530 bytes/s, which is marginal for LoRa airtime. Thin out the MSM messages and constellations. |
| EBYTE E22-400T30D (433 MHz, 30 dBm) | — | **Not appropriate for unlicensed US use at 1 W.** The 433 MHz band is amateur/secondary. A licensed ham can use it under Part 97, but RTCM encryption rules and identification requirements apply. |
| **Holybro SiK Telemetry Radio V3**, 100 mW 915 MHz | $58.99 (radio; the earlier SparkFun kit was $149.95) | [Holybro](https://holybro.com/products/sik-telemetry-radio-v3). JST-GH, 3.3 V UART. Common ZED-F9P base/rover link. |
| **RFD900x-US** bundle (pair, 1 W FHSS, FCC-locked) | $399.00 bundle; single modem $129 | [Aero Systems West](https://aerosystemswest.com/product/rfd900x-us-telemetry-bundle/), [NW Blue](https://nwblue.com/products/rfd-900x-us-telemetry-modem). Longest range. |
| **SparkFun LoRaSerial Kit 915 MHz** (pair, 1 W, FHSS, AES) | $179.95 | [SparkFun](https://www.sparkfun.com/sparkfun-loraserial-kit-915mhz-enclosed.html). About 480 bytes/s, so trim RTCM. |

**What SparkFun RTK products use**
- The **RTK Torch** "contains a 1 watt Long Range (LoRa) radio" (an STM32WLE, 915 MHz). However, "Torch X2 ... does not support LoRa communication," and SparkFun's priorities page labels LoRa "RTK Torch only" ([correction transport](https://docs.sparkfun.com/SparkFun_RTK_Everywhere_Firmware/correction_transport/), [STM32 firmware](https://docs.sparkfun.com/SparkFun_RTK_Everywhere_Firmware/firmware_update_stm32/)).
- The **RTK Postcard** (LG290P + ESP32-PICO-MINI-02) has no LoRa. It uses WiFi/Bluetooth NTRIP and a JST-GH port for an external radio ([SparkFun](https://www.sparkfun.com/sparkfun-rtk-postcard.html)).
- A SparkFun community thread reports that running the Torch's LoRa radio degraded its WiFi NTRIP throughput ([forum](https://community.sparkfun.com/t/bandwidth-issues-using-rtk-torch-ntrip-wifi-access-point-for-drone-while-using-lora-to-correct-a-torch-rover/68670)).

**US 902-928 MHz rules (47 CFR 15.247)**
Unlicensed digital-modulation or frequency-hopping operation in 902-928 MHz is allowed under the following limits ([47 CFR 15.247](justinian://corpus?id=legal_corpus.frd%3A056ffaa7-9dc2-4463-8067-f98993be1234)):
- **Frequency hopping**: 1 W peak conducted with at least 50 hopping channels; 0.25 W with 25-49 channels. Average occupancy is no more than 0.4 s within a 20 s period when the 20 dB bandwidth is under 250 kHz.
- **Digital modulation**: 1 W, a minimum 6 dB bandwidth of 500 kHz, and a power spectral density of no more than 8 dBm in any 3 kHz.
- **Antenna gain**: the conducted-power limits assume antennas of no more than 6 dBi; power must be reduced 1 dB for each dB above that, except for fixed point-to-point operation.

Practical implications:
- Narrow-band LoRa that does not hop does not meet the 500 kHz digital-modulation minimum. US LoRa radios therefore rely on FHSS (as LoRaSerial, SiK and RFD900x-US do) or on 500 kHz LoRa bandwidth.
- **Buy modules with an FCC ID and use them as certified.** A raw E22 module on custom firmware is an uncertified intentional radiator. That is acceptable for bench experimentation, but for an agency-owned field device, prefer a certified radio (RFD900x-US, Holybro SiK, LoRaSerial).

---

## 10. Sample BOMs: complete tilt-capable rover

All prices were accessed 2026-12-21. Totals exclude shipping, tax and tariffs. EST lines are estimates.

### Tier A: Budget (about $447)

Concept: an AliExpress UM981S board (built-in IMU tilt) plus the BlueSMiRF, a TP4056 charger and two 18650 cells.

| # | Part | Qty | Unit $ | Line $ | Source | Notes |
|---|---|---|---|---|---|---|
| 1 | UM980/**UM981S** RTK board with BLE+SPP, RS232 | 1 | 185.69 | 185.69 | [AliExpress](https://www.aliexpress.com/w/wholesale-um980-bluetooth-mini.html) | Select the UM981S variant for tilt. The onboard BT makes the BlueSMiRF optional. |
| 2 | SparkFun BlueSMiRF v2 (WRL-24113) | 1 | 10.95 | 10.95 | [SparkFun](https://www.sparkfun.com/sparkfun-bluesmirf-v2.html) | Per the design brief. |
| 3 | Beitian BT-208 multi-band survey antenna | 1 | 90.88 | 90.88 | [Beitian store](https://store.beitian.com/collections/gnss-antenna) | Verify E6 and the 5/8" thread on the variant. |
| 4 | SMA-M to TNC-M cable, 300 mm (CAB-21739) | 1 | 19.50 | 19.50 | [SparkFun](https://www.sparkfun.com/reinforced-interface-cable-sma-male-to-tnc-male-300mm.html) | |
| 5 | TP4056 USB-C charger with protection (10-pack) | 1 | 7.99 | 7.99 | [Amazon](https://www.amazon.com/clp/B08DNK398S) | No power path: charge with the rover off. |
| 6 | Pololu S9V11F3S5 3.3 V buck-boost | 1 | 5.95 | 5.95 | [Pololu](https://www.pololu.com/product/2872) | |
| 7 | Adafruit MAX17048 fuel gauge | 1 | 5.95 | 5.95 | [Adafruit](https://www.adafruit.com/product/5580) | |
| 8 | Samsung 35E 18650, 3500 mAh | 2 | 5.99 | 11.98 | [18650BatteryStore](https://www.18650batterystore.com/collections/flat-top-18650-batteries) | Parallel pair = 25.2 Wh, about 17.8 h at 1.2 W. Match the cells. |
| 9 | 2x18650 parallel holder | 1 | 4.00 | 4.00 | EST | |
| 10 | 3D-printed PETG/ASA enclosure + TPU gasket | 1 | 8.00 | 8.00 | EST | |
| 11 | 5/8"-11 threaded insert/nut for the enclosure | 1 | 5.00 | 5.00 | EST | |
| 12 | AdirPro 2 m aluminum rover rod | 1 | 66.49 | 66.49 | [Walmart](https://www.walmart.com/ip/AdirPro-2-m-Two-Piece-GPS-Rover-Rod-Green/15336007812) | Listed out of stock; alternatives on Amazon. |
| 13 | Phone/data-collector pole clamp | 1 | 15.00 | 15.00 | EST | |
| 14 | Wire, switch, JST/Qwiic, heat-shrink | 1 | 10.00 | 10.00 | EST | |
| | **Total** | | | **$447.38** | | Verified $405.38 + EST $42.00 |

### Tier B: Recommended (about $791)

Concept: an LG290P quad-band breakout plus the SparkFun IM19 tilt IMU, a BQ24074 power path, a calibrated E6 survey antenna and a Hammond IP68 box.

| # | Part | Qty | Unit $ | Line $ | Source | Notes |
|---|---|---|---|---|---|---|
| 1 | SparkFun Quadband GNSS RTK Breakout, LG290P (GPS-26620) | 1 | 189.95 | 189.95 | [SparkFun](https://www.sparkfun.com/sparkfun-quadband-gnss-rtk-breakout-lg290p-qwiic.html) | L1/L2/L5/E6. |
| 2 | SparkFun 9DoF IMU Breakout, IM19 (SEN-30381) | 1 | 199.95 | 199.95 | [SparkFun](https://www.sparkfun.com/sparkfun-9dof-imu-breakout.html) | GNSS-aided tilt. Alternative: the LG290P+IM19 Flex module, $249.95 plus a carrier. |
| 3 | SparkFun BlueSMiRF v2, JST (WRL-30414) | 1 | 12.95 | 12.95 | [SparkFun](https://www.sparkfun.com/sparkfun-bluesmirf-v2-jst.html) | Locking JST-GH. |
| 4 | SparkFun SPK6618H survey antenna (GPS-21801) | 1 | 169.95 | 169.95 | [SparkFun](https://www.sparkfun.com/gnss-multi-band-l1-l2-l5-surveying-antenna-tnc-spk6618h.html) | E6, 5/8"-11, NGS-certified. |
| 5 | SMA-M to TNC-M cable, 300 mm (CAB-21739) | 1 | 19.50 | 19.50 | [SparkFun](https://www.sparkfun.com/reinforced-interface-cable-sma-male-to-tnc-male-300mm.html) | |
| 6 | Adafruit BQ24074 USB/DC/Solar charger (#4755) | 1 | 14.95 | 14.95 | [Adafruit](https://www.adafruit.com/product/4755) | Power path; add a 10K NTC. |
| 7 | Pololu S7V8F3 3.3 V buck-boost | 1 | 9.95 | 9.95 | [Pololu](https://www.pololu.com/product/2122) | Breakouts have their own LDOs. |
| 8 | Adafruit MAX17048 fuel gauge | 1 | 5.95 | 5.95 | [Adafruit](https://www.adafruit.com/product/5580) | I2C 0x36. |
| 9 | Adafruit Li-ion pack 3.7 V 4400 mAh (2x18650, protected) | 1 | 19.95 | 19.95 | [Adafruit](https://www.adafruit.com/category/917) | 16.28 Wh, about 11.5 h at 1.2 W. Use the 10050 mAh pack ($29.95, about 26 h) for multi-day use. |
| 10 | Hammond 1554E2GY IP68 polycarbonate box | 1 | 21.95 | 21.95 | [DigiKey](https://www.digikey.com/en/products/detail/hammond-manufacturing/1554E2GY/2359929) | |
| 11 | Waterproof USB-C panel jack + GX12 / SMA bulkhead | 1 | 9.00 | 9.00 | EST | |
| 12 | 5/8"-11 coupler/standoff + pole bracket | 1 | 15.00 | 15.00 | EST | |
| 13 | AdirPro 2 m aluminum rover rod | 1 | 66.49 | 66.49 | [Walmart](https://www.walmart.com/ip/AdirPro-2-m-Two-Piece-GPS-Rover-Rod-Green/15336007812) | |
| 14 | Phone/data-collector pole clamp | 1 | 20.00 | 20.00 | EST | |
| 15 | Wire, switch, JST-GH/Qwiic cables, standoffs | 1 | 15.00 | 15.00 | EST | |
| | **Total** | | | **$790.54** | | Verified $731.54 + EST $59.00 |

**Optional add-on (either tier): local base/rover radio link**
- Holybro SiK V3 915 MHz: $58.99 per radio, so $117.98 for a pair.
- SparkFun LoRaSerial kit (pair): $179.95.
- Neither is included in the totals above, because the brief assumes NTRIP over a phone.

---

## 11. Caveats

- AliExpress UM980/UM981 listings vary widely in price and authenticity. Buy from stores with reviews and confirm the module firmware version (Unicore `VERSION` command).
- Budget-tier tilt depends on the UM981S variant actually shipping. If you get a UM980 (no IMU), the budget rover is **not** tilt-capable without adding an IM19 (+$199.95).
- I2C addresses 0x36 (MAX17048) and 0x55 (BQ27441) are from the vendor datasheets and were not re-verified in this session. 0x0B (LC709203F) was verified.
- The BQ24074 board's USB connector type, the SPK6618H LNA voltage range and the Beitian variant band lists should be confirmed on the datasheets before ordering.
