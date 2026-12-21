# IMU options for survey-pole tilt compensation (ESP32 bridge, under $75/unit)

> Part of the hardware research set. Start with [SUMMARY.md](SUMMARY.md). Research date 2026-12-21; prices are as of that date and exclude shipping, tax and tariffs.


Prepared for: Robert DeMuth (WV DOH), project `rcdemuth/esp32bt-bridge` (a modification of the SparkFun BlueSMiRF v2 firmware)[^bridge]
As of: December 21, 2026. All URLs accessed 2026-12-21. All prices are list prices as shown on the cited page on that date, in USD unless noted. Single-unit prices only.

Conventions: "unverified" means I could not find the number in a primary source (datasheet, vendor page, or vendor SDK) during this session. "n/s" means the cited datasheet does not specify the parameter.

---

## 1. Bottom line

1. **No part under $75 does complete GNSS+IMU tilt compensation by itself.** The part that does (the Feyman IM19, used in SparkFun's own tilt receivers) costs $199.95 on a SparkFun breakout[^im19sf]. Anything under $75 gives you attitude (roll/pitch, plus a drifting or magnetic yaw). You would have to write the pole-tip math and the GNSS-aided heading yourself on the ESP32.
2. **What limits static tilt accuracy is accelerometer bias, not gyro noise.** A 1 mg accelerometer bias equals about 0.057° of tilt, and 10 mg equals about 0.57° (computed: asin(bias/1 g)). Raw MEMS IMUs ship with typical zero-g offsets of ±10 mg (ISM330DHCX)[^ism] to ±20 mg (ASM330LHHX, BMI270)[^asmx][^bmi270]. So a raw IMU reaches 0.1° only after a multi-position calibration and temperature compensation. Factory-calibrated AHRS modules (Hipnuc, Yesense, WitMotion) exist mainly to do that work for you.
3. **Error budget on a 2.0 m pole** (computed): a tilt error of 0.1° moves the tip about 3.5 mm, and 0.3° moves it about 10.5 mm. A heading error δψ at tilt θ moves the tip about L·sin θ·δψ: 1° of heading error at 15° tilt is about 9 mm, and 5° at 15° is about 45 mm. Heading, not roll/pitch, is the hard part once the pole tilts more than a few degrees.
4. **Do not use magnetometer heading on a survey pole.** Every vendor qualifies its magnetic heading spec with "no magnetic interference": WitMotion says "1° (without interference from magnetic field)"[^wt901c], Hipnuc says "no magnetic field interference nearby"[^ch0x0], and CEVA says the rotation vector is "typically accurate to 5˚" in practice and recommends the non-magnetic Game Rotation Vector in unstable magnetic fields[^bno]. Steel pole hardware, vehicles, rebar and culverts violate that condition. Commercial tilt receivers instead get heading from GNSS motion. The IM19 initialization procedure is "rotate the receiver in hand, or shake it", then rock the rod back and forth for 5 to 6 seconds, rotate 90°, and rock again until the status reads ready[^tilt]. (SparkFun's firmware also enables the IM19's `AHRS=ENABLE` magnetic-assist mode, but only to speed up initialization[^tilt].) The Unicore UM981S also has an on-board IMU with "tilt compensation capability"[^um981]. I did not verify Septentrio's tilt implementation in this session.

---

## 2. How SparkFun RTK Everywhere firmware handles tilt (verified against source)

**Short answer:** the firmware uses an external Feyman (FMI) IM19 module over UART. It does **not** use the UM981's internal IMU or Unicore "TILT"/INS commands. I found no UM981 or INS tilt code path in `Tilt.ino` or `GNSS_UM980.ino`.

Source files (repo `sparkfun/SparkFun_RTK_Everywhere_Firmware`; `Tilt.ino` last changed in commit `0315cb6`, 2026-12-07):

- `Firmware/RTK_Everywhere/Tilt.ino`[^tilt]: the tilt state machine, IM19 configuration, NMEA splicing and the IM19 firmware updater. It is compiled only when `COMPILE_IM19_IMU` is defined. That define is set in `RTK_Everywhere.ino` line 109[^rtkino].
- `Firmware/RTK_Everywhere/GNSS_UM980.ino`[^um980]: `GNSS_UM980::setTilt()` sets UM980 UART2 to 115200 baud and enables the messages the IM19 needs.
- `Firmware/RTK_Everywhere/settings.h`[^settings]: per-housing tilt constants:
  - Torch: `"LEVER_ARM=-0.00678,-0.01073,-0.0314"`, `"GNSS_CARD=UNICORE"`
  - Facet FP: `"LEVER_ARM2=0.03391,0.00272,0.02370"`, `"INSTALL_ANGLE=0,180,0"`, `"GNSS_CARD=OEM"`
- `Firmware/RTK_Everywhere/Begin.ino`[^begin]: Torch pin map, including `pin_IMU_RX = 14`, `pin_IMU_TX = 17`, and `pin_IMU_Boot = 2` ("On Torch ESP GPIO2 is connected to DR_BOOT of the IM19").
- The IM19 driver is a separate library, `sparkfun/SparkFun_IM19_IMU_Arduino_Library` (`src/SparkFun_IM19_IMU_Arduino_Library.h/.cpp`)[^im19lib]. The hardware is `sparkfun/SparkFun_IM19_IMU_Breakout`[^im19brk].

Data flow, from the `Tilt.ino` header comment[^tilt]:

- **On the Torch,** UM980 UART2 feeds IM19 UART2 with BESTPOSB, PSRVELB and GPGGA at 5 Hz, 115200 baud. The IM19 outputs a binary NAVI message on its UART1 to ESP32 UART2.
- **On the Facet FP,** the LG290P, mosaic-X5 or ZED-X20P feeds the IM19 GGA, RMC and GST at 5 Hz or faster.
- **The ESP32 intercepts the GNSS NMEA and splices in the tilt-compensated lat/lon/alt,** so the data collector software "does not know anything is being tilt-compensated." The comment also says "It looks like the IM19 only supports 115200 baud."

IM19 configuration sequence sent by `beginTilt()`[^tilt]. Each is an `AT+` command, sent by the library's `sendCommand()`:

| Step | Command |
|---|---|
| 1 | `LOAD_DEFAULT` |
| 2 | `GNSS_PORT=PHYSICAL_UART2` |
| 3 | `NAVI_OUTPUT=UART1,ON` |
| 4 | `INSTALL_ANGLE=...` (if defined; must come before LEVER_ARM2) |
| 5 | `LEVER_ARM[2]=...` |
| 6 | `CLUB_VECTOR=0,0,<(antennaHeight_mm + antennaPhaseCenter_mm)/1000>` |
| 7 | `GNSS_CARD=...` |
| 8 | `WORK_MODE=408` |
| 9 | `HIGH_RATE=DISABLE` |
| 10 | `MEMS_OUTPUT=UART1,OFF` |
| 11 | `CORRECT_HOLDER=ENABLE` (only on IM19 app firmware ≤ 9.2) |
| 12 | `SET_PPS_EDGE=RISING` |
| 13 | `AHRS=ENABLE` |
| 14 | `MAG_AUTO_SAVE=ENABLE` |
| 15 | save configuration |

IM19 binary framing, from the SparkFun library[^im19lib]:

- **Sync bytes:** ASCII `f m i`, then a type byte: `n` = NAVI, `g` = GNSS, `m` = MEMS.
- **NAVI frame:** 96 bytes before a 2-byte checksum. The checksum is a 16-bit arithmetic sum of every byte from the header up to (not including) the checksum. The frame ends with `ed`. The library comment says: "Raw NAVI begins with 'fmin', 100 bytes, ends in 'ed'".
- **NAVI offsets:**

| Field | Offset | Type |
|---|---|---|
| timestamp | 4 | double |
| latitude | 12 | double |
| longitude | 20 | double |
| altitude | 28 | double |
| N/E/D speed | 36 / 40 / 44 | float |
| roll | 48 | float |
| pitch | 52 | float |
| heading | 56 | float |
| position accuracy | 60 | float |
| accel bias x/y/z | 64 / 68 / 72 | float |
| gyro bias x/y/z | 76 / 80 / 84 | float |
| temperature | 88 | float |
| status | 92 | uint32 |
| checksum | 96 | uint16 |

IM19 specifications:

- **Roll/pitch:** ±0.025° (1σ). **Heading:** ±0.25° (1σ). **Tilt error:** "+0.3 mm per tilt degree, with a 200 cm straight pole (1σ)"[^im19sf].
- **Inputs:** requires RTK Fix and PPS[^im19sf].
- **Power:** 3.0 to 3.6 V supply, about 100 mA typical[^im19man].
- **Tip accuracy by tilt angle:** 1 cm at 0 to 30° tilt and 2 cm at 30 to 60°[^flex].
- **Price:** SparkFun SEN-30381 breakout $199.95[^im19sf]. Bare module price: unverified.

Implication for this project: the bridge is BlueSMiRF-derived, so it already sits on the GNSS NMEA stream. That is the same position RTK Everywhere uses to splice IM19 output. The SparkFun `Tilt.ino` NMEA-splicing code (`tiltApplyCompensationGGA()` and related functions) is the closest reference design, whichever IMU you choose.

---

## 3. Comparison table: raw 6-axis IMUs (you write the fusion)

All of these have no magnetometer. "Fusion" means on-chip attitude output.

| Part | Gyro noise density | Gyro bias instability (in-run) | Accel noise density | Accel zero-g offset (typ) | On-chip fusion | Interface | ODR | VDD | Price (source, 2026-12-21) | Pole-tilt suitability |
|---|---|---|---|---|---|---|---|---|---|---|
| **ST ISM330DHCX** | 5 mdps/√Hz typ, 8 max[^ism] | 3 °/h; ARW 0.21 °/√h[^ism] | 60 µg/√Hz typ[^ism] | ±10 mg (max ±65)[^ism] | No (FSM/MLC only) | I2C (0x6A/0x6B), SPI, I3C[^ism] | Accel 1.6 Hz to 6.7 kHz; gyro 12.5 Hz to 6.7 kHz[^ada4502] | 1.71 to 3.6 V[^ism] | Adafruit 4502: **$19.95**[^ada4502] | **Good** after 6-position accel calibration. Best specified bias instability of the cheap breakouts. Industrial temperature range up to 105 °C[^ada4502]. |
| **ST LSM6DSV16X** | 2.8 mdps/√Hz[^lsm] | n/s | 60 µg/√Hz HP mode[^lsm] | n/s in extracted text | **Yes, SFLP:** 6-axis game rotation vector quaternion, gravity vector, gyro bias[^lsm] | I2C (0x6A/0x6B), SPI, I3C[^lsm] | SFLP 15 to 480 Hz[^lsm]; raw ODR max unverified | 1.71 to 3.6 V[^lsm] | SparkFun SEN-21325: **$24.54**[^sf21325] | Raw data good. **SFLP itself is not good enough:** ST's table gives static pitch/roll 1.5°, low-dynamic 0.5°, high-dynamic 1.6°/1.2°[^lsm]. Use the raw data with your own filter. |
| **ST ASM330LHHX** | 5 mdps/√Hz typ, 12 max[^asmx] | 3 °/h; accel bias instability 40 µg[^asmx] | 60 µg/√Hz typ (±2 g)[^asmx] | ±20 mg[^asmx] | No (FSM/MLC) | I2C/SPI; WHO_AM_I 0x6B[^asmx] | unverified | 1.71 to 3.6 V[^asmx] | STEVAL-MKI212V1 DIL24 adapter: **$17.04** (DigiKey)[^dk212] | Good; automotive grade. Only sold as an ST adapter, not a Qwiic breakout, so wiring takes more work. |
| **ST ASM330LHH** | 5 mdps/√Hz typ, 12 max[^asm] | 3 °/h[^asm] | 60 µg/√Hz[^asm] | n/s here | No | I2C/SPI; WHO_AM_I 0x6B[^asm] | unverified | 2.0 to 3.6 V[^asm] | STEVAL-MKI193V1: **$18.82** (DigiKey)[^dk193] | The predecessor of the ASM330LHHX. Choose the LHHX for new work. |
| **TDK ICM-42688-P** | 2.8 mdps/√Hz[^icm42688prod] | n/s (unverified) | 70 µg/√Hz (65 XY / 70 Z)[^icm42688prod] | unverified | No (APEX motion events only) | I2C (0x68/0x69 via AD0)[^finani], SPI 24 MHz, I3C[^icm42688prod] | Up to 32 kHz gyro[^px4] | unverified (datasheet PDF blocked) | Chip $4.86 (DigiKey; 0 in stock, 45-week lead)[^dk42688]. Mikroe 6DOF IMU 14 Click €27.02 (RS FR)[^rs42688] | Good noise, but no published bias instability and the chip is hard to source. |
| **TDK ICM-45686** | 3.8 mdps/√Hz (0.0038 °/s/√Hz)[^icm45686ds] | n/s | 70 µg/√Hz headline; 80 µg/√Hz at ±16 g[^icm45686ds] | unverified | No (APEX) | I2C (0x68 when AP_AD0=0), SPI, I3C[^icm45686ds] | 6.4 kHz listed in the current table[^icm45686ds] | 1.71 to 3.6 V[^icm45686ds] | EV_ICM-45686 board: **$36.69** (DigiKey)[^dk45686]. Chip ¥884 (DigiKey JP)[^dk45686jp] | Fine, but no advantage over ISM330DHCX for static tilt, and the documentation is bulkier (199-page datasheet). |
| **Bosch BMI088** | 0.014 °/s/√Hz[^bmi088] | n/s | 160 µg/√Hz XY, 190 Z (±3 g)[^bmi088] | 20 mg[^bmi088] | No | I2C/SPI. Separate accel (0x18/0x19) and gyro (0x68/0x69) dies[^bmi088] | Accel 12.5 to 1600 Hz[^bmi088] | 2.4 to 3.6 V[^bmi088] | Seeed Grove 101020584: **$30.03** (DigiKey)[^dk088] | Built for vibration rejection (drones). Noisier than the ST parts. Not a first choice. |
| **Bosch BMI270** | 0.007 dps/√Hz (performance mode)[^bmi270] | n/s | 0.16 mg/√Hz (160 µg/√Hz)[^bmi270] | ±20 mg[^bmi270] | No (wearable gesture features). Needs a config blob upload at init[^bmi270] | I2C 0x68/0x69, SPI[^bmi270] | unverified | 1.71 to 3.6 V[^bmi270] | SparkFun SEN-22397: $14.95 per SparkFun news post[^sf270]. Current price on the product page unverified | Budget only. Higher accel noise, and it is a wearables part. |

---

## 4. Comparison table: modules with on-board fusion (AHRS/VRU)

| Part | Gyro noise / bias instability | Accel noise / bias | Pitch/roll accuracy | Heading | Mag? | Fusion | Interface and protocol | Output rate | Voltage | Price (source, 2026-12-21) | Pole-tilt suitability |
|---|---|---|---|---|---|---|---|---|---|---|---|
| **CEVA BNO085** (Adafruit 4754; AliExpress GY-BNO085) | Sensors "specified by Bosch Sensortec" (BMF055)[^bno]; BI n/s | n/s | Game RV static non-heading error 1.5°, dynamic 2.5°[^bno] | RV static 2.0°, dynamic 3.5°. GRV drift 0.5°/min. "In practice ... typically accurate to 5˚"[^bno] | Yes | SH-2 on Cortex-M0+: rotation vector, game RV, gravity, and others[^bno] | I2C 0x4A/0x4B, SPI, UART-SHTP, **UART-RVC** (115200, 100 Hz, 19-byte frames)[^bno] | RV/GRV max 400 Hz; gyro RV 1000 Hz[^bno] | VDD 2.4 to 3.6 V[^bno] | Adafruit 4754: **$29.50**[^ada4754]. AliExpress GY-BNO085 listings about $14.65 to $26.29 (search page; genuineness unknown)[^alibno] | **Not adequate** for 0.1 to 0.3°: the 1.5° static spec is 5 to 15 times too coarse. Good for a quick "is the pole level" indicator only. |
| **CEVA BNO086** (SparkFun SEN-22857) | Same datasheet as BNO08x[^bno] | same | same as BNO085[^bno] | same | Yes | SH-2; adds Motion Intent/Request fields in RVC mode[^bno] | same as BNO085 | same | same | SparkFun **$34.95**[^sf22857]. DigiKey $38.35[^dk22857] | Same verdict as BNO085. |
| **WitMotion WT901C (TTL)** | Gyro "stability 0.05°/s"; BI n/s[^wt901c] | Accel accuracy 0.01 g, stability 0.005 g; RMS noise 0.75 to 1 mg (100 Hz BW)[^wt901c] | Headline "X, Y-axis: 0.05°". The same datasheet's table gives **"Inclination accuracy 0.2°"**[^wt901c] | 1° 9-axis after mag calibration "without interference"; 0.5° 6-axis static with drift[^wt901c] | Yes | Kalman (proprietary) | UART TTL, WitMotion 0x55 protocol, default **9600** baud[^wt901c] | 0.2 to 200 Hz, default 10 Hz[^wt901c] | 5 to 36 V (TTL version)[^wt901c] | WitMotion store: "From $7.00" (lowest variant; probably an accessory option, so confirm the actual sensor SKU)[^witstore] | Marginal. Trust the 0.2° figure, not 0.05°. Uses the MPU9250 (per store titles)[^witstore]. |
| **WitMotion WT901** (bare PCB module) | unverified | unverified | unverified | unverified | Yes | Kalman | UART + I2C (per WitMotion SDK, which supports serial, I2C and Modbus)[^witsdk] | unverified | unverified | unverified | Same engine as WT901C; not separately verified. |
| **WitMotion HWT901B** | n/s | Amazon lists acceleration 0.005 g[^hwt901bamz] | Store: "0.1° statically". Amazon title: "XY 0.05°"[^hwt901b][^hwt901bamz] | ≤1° with magnetic compensation (RM3100 magnetometer)[^hwt901b] | Yes (RM3100 + MPU9250) | Kalman | TTL/RS-232/RS-485 (4800 to 230400), CAN; 0x55 protocol | 0.2 to 200 Hz, default 10 Hz[^hwt901b] | Store says 9 to 36 V for TTL/232/485; Amazon says 5 to 36 V[^hwt901b][^hwt901bamz] (conflict) | WitMotion store **$62.00 to $75.00** by variant[^hwt901b]. Amazon HWT901B-TTL $79.00[^hwt901bamz] | **Best plug-and-play UART AHRS that fits the budget.** IP67/IP68 housing, pole-mountable. Roll/pitch near the top of your 0.1 to 0.3° band. Heading is magnetic, so ignore it near steel. |
| **WitMotion HWT905** | n/s | temperature drift ±0.09 mg/°C[^hwt905amz] | X/Y 0.05° (store); "static 0.05°, dynamic 0.1°" (Amazon)[^hwt905][^hwt905amz] | 1° "after calibration, no magnetic field interference"[^hwt905] | Yes | Kalman | TTL/232/485/CAN, 4800 to 230400[^hwt905] | 0.2 to 200 Hz[^hwt905amz] | 9 to 36 V (TTL/232/485); 5 to 24 V (CAN)[^hwt905] | Amazon HWT905-TTL **$134.00**[^hwt905amz]. Store variant prices "$4.00 to $119.00"[^hwt905] (the low end is a cable option) | Over budget. |
| **Hipnuc CH040 / CH040MP** (SMT module; CH0X0 family) | **BI 1.6 °/h, ARW 0.25 °/√h**[^ch0x0] | Accel BI 18 µg; VRW 0.04 m/s/√h[^ch0x0] | **0.1° typ / 0.2° max, static and dynamic**[^ch0x0] | 6-axis static drift 0.1° over 2 h. CH040MP magnetic AHRS 2° typ / 3° max (no interference)[^ch0x0] | CH040: no. CH040MP: yes, plus barometer[^ch0x0] | Adaptive EKF; factory temperature, scale-factor, cross-axis and bias calibration (−40 to 85 °C)[^ch0x0] | UART TTL (default **115200**, 9600 to 921600), CAN; Hipnuc binary `5A A5` protocol[^ch0x0][^hipsdk] | 100 Hz default; 1 to 1000 Hz[^ch0x0] | 3.2 to 5.5 V input; 3.3 V logic[^ch0x0] | **Price unverified.** No US distributor listing found; an Amazon listing exists but would not load[^amzch040]. Get a quote from Hipnuc. CH040_EVK carrier board exists[^chevk] | **Best specified roll/pitch in this survey,** factory-calibrated, and with an official open-source C decoder. Needs a carrier PCB (or the EVK) because it is an SMT part. |
| **Hipnuc HI14** (enclosed, IP67) | Gyro noise 0.005 °/s/√Hz (HI14R5); Z BI 1.7 °/h typ[^hi14] | n/s here | 0.15° static / 0.2° dynamic (typ)[^hi14] | AHRS 2° typ / 3° max[^hi14] | Variant-dependent (M0 no; R3/R5 and S3/S5 yes)[^hi14] | Adaptive EKF | USB/TTL/RS-232/485/422/CAN; 115200 default[^hi14] | unverified | Up to 48 V input[^hi14] | unverified (likely over $75) | Good, but probably over budget. Same protocol family as the CH040. |
| **Hipnuc CH100** | unverified | unverified | unverified | unverified | unverified | unverified | unverified | unverified | unverified | unverified | No current datasheet found. Hipnuc's current small-module line is the CH0X0 series[^ch0x0]. Treat the CH100 as superseded (unverified). |
| **Yesense YIS130** (SMT, 14.3×11.8×3.3 mm) | n/s on the product page | n/s | **0.15°**[^yis130] | **0.3° "no-reference" heading** (6-axis)[^yis130] | No | YFusion (proprietary) with factory error compensation[^yis130] | UART and CAN; sync input. Yesense binary protocol, header `59 53`[^yis130][^yesrs] | unverified | unverified | AliExpress listing **$61.79**[^aliyes] | **Strong second choice.** Verified sub-$75 price and 0.15° spec. Protocol documented only through the vendor's ROS SDK and a third-party driver. |
| **Yesense YIS100** | unverified | unverified | unverified | unverified | unverified | unverified | unverified | unverified | unverified | unverified | Not listed among the current Yesense attitude-sensor models (YIS106, YIS505, YIS320, YIS525, YIS130, YIS321S, YIU325)[^yesense]. Probably discontinued (unverified). |
| **Feyman IM19** (reference: true tilt module) | ARW 0.17 °/√h[^flex] | accel bias ±5 mg[^im19sf] | ±0.025° (1σ)[^im19sf] | ±0.25° (1σ), GNSS-derived[^im19sf] | Yes (MEMS output fields; magnetometer use differs between manual versions[^im19lib]) | GNSS/INS tilt engine | 3 UARTs; `fmi` binary + `AT+` commands, 115200[^tilt][^im19lib] | 100 Hz[^flex] | 3.0 to 3.6 V[^im19man] | $199.95 (SparkFun breakout)[^im19sf] | The right answer if the budget can move. Over $75. |
| **Unicore UM981/UM981S** (GNSS receiver with internal IMU) | unverified | unverified | unverified | GNSS+INS | n/a | "On-board MEMS integrated positioning technology and tilt compensation capability" (UM981S)[^um981] | GNSS receiver UARTs | RTK up to 50 Hz, IMU raw 100 Hz (UM981S)[^um981] | n/a | Receiver boards €245 (gnss.store)[^gnssstore] | Replaces the GNSS, not an add-on IMU. Over budget as an "IMU". |
| **LORD/MicroStrain 3DM, Xsens MTi, SBG** | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | n/a | Not priced here | Over budget; noted only. For scale, Xsens publishes MTi-630 at 0.2° roll/pitch and MTi-3 at 0.5°[^mti630][^mti3]. The cheap Chinese modules above claim comparable or better numbers, so treat those claims with caution. |

---

## 5. Ranked recommendation

1. **Best overall (within $75, if a quote confirms the price): Hipnuc CH040.**
   - Why: it has the best published specs of any candidate. Pitch/roll is 0.1° typ / 0.2° max, both static and dynamic. Gyro bias instability is 1.6 °/h[^ch0x0].
   - It is factory temperature-calibrated over −40 to 85 °C[^ch0x0], so you skip the accelerometer-bias calibration that dominates the raw-IMU path.
   - It runs on 3.3 V TTL UART at 115200 by default and has an official open-source C decoder[^hipsdk].
   - Price is **unverified**. If the quote comes in over $75, take the YIS130 instead ($61.79, 0.15°)[^aliyes][^yis130].
2. **Best budget: ST ISM330DHCX (Adafruit 4502, $19.95)**[^ada4502].
   - It is the only sub-$25 breakout with a published bias instability (3 °/h) and ARW (0.21 °/√h)[^ism]. It also has 60 µg/√Hz accelerometer noise, an industrial temperature range and Qwiic.
   - You must write the filter and do a 6-position accelerometer calibration: the ±10 mg typ offset would otherwise be about 0.57°.
   - For the same driver, the ASM330LHHX ($17.04 adapter)[^dk212] is a drop-in. The LSM6DSV16X adds an on-chip quaternion, but its 1.5° static accuracy is not good enough on its own[^lsm].
3. **Best plug-and-play UART AHRS: WitMotion HWT901B-TTL ($62 to $75, WitMotion store)**[^hwt901b].
   - It comes in an IP-rated housing, uses a trivial 11-byte `0x55` protocol, and outputs 0.2 to 200 Hz.
   - Treat roll/pitch as about 0.1° (the vendor's own conservative figure), not 0.05°. Ignore its magnetic heading on the pole.
   - Confirm the supply voltage: the store lists 9 to 36 V for TTL, and Amazon lists 5 to 36 V.
   - The BNO085 in UART-RVC mode is the absolute simplest UART option, but at 1.5° static it fails the accuracy requirement[^bno].
4. **Drivers worth writing for the ESP32 (in priority order):**
   1. **Hipnuc HI91 UART parser.** It covers CH040, CH040MP, the rest of the CH0X0 family and the HI14.
   2. **ST "LSM6/ISM330/ASM330" I2C/SPI raw driver.** One register map covers ISM330DHCX, ASM330LHHX, ASM330LHH and LSM6DSV16X; only the ID and some config bits differ.
   3. **WitMotion 0x55 parser.** About 50 lines of code.
   - Optional fourth: an IM19 `fmi` NAVI parser, if the budget later allows a true tilt module. SparkFun's library is the reference[^im19lib].

---

## 6. Driver facts for the recommended parts

### 6.1 Hipnuc CH040 / CH0X0 (UART, HI91 frame)

Sources: CH0X0 datasheet REV 1.6[^ch0x0] and official SDK `hipnuc/products`, file `c/hipnuc/hipnuc_decoder.c`[^hipsdk].

- **UART:** 115200 8N1 default (9600 to 921600). Default output 100 Hz (1 to 1000 Hz)[^ch0x0].
- **Frame:** `0x5A 0xA5 | len (uint16 LE, payload length) | CRC (uint16 LE) | payload`. The header is 6 bytes[^hipsdk].
- **CRC:** CRC-16/XMODEM (poly 0x1021, init 0, no reflection, no final XOR). It is computed over the first 4 header bytes (sync + length), then over the payload. The CRC field itself is skipped. In code: `crc16(crc16(0, f, 4), f + 6, total - 6) == u16(f + 4)`[^hipsdk].
- **HI91 payload** (tag byte `0x91` at offset 0; little-endian):

| Field | Offset | Type | Units / notes |
|---|---|---|---|
| status | 1 | uint16 | |
| temperature | 3 | int8 | °C |
| pressure | 4 | float | |
| system_time | 8 | uint32 | ms |
| acc[3] | 12 | float | g |
| gyr[3] | 24 | float | °/s |
| mag[3] | 36 | float | µT (SDK multiplies by 1e-6 to get T) |
| roll | 48 | float | deg |
| pitch | 52 | float | deg |
| yaw | 56 | float | deg |
| quat[4] | 60 | float | |

  Payload total is 76 bytes (computed from the offsets)[^hipsdk].
- **Configuration commands:** ASCII commands are documented in Hipnuc's "instruction and programming manual" (not retrieved; **unverified**)[^ch0x0].
- **Hardware:** 3.2 to 5.5 V input, 3.3 V logic, NRST reset ≥140 ms, sync in/out pins[^ch0x0].

### 6.2 ST ISM330DHCX (and family) raw I2C/SPI

**I2C address:** `0x6A` (SDO/SA0 = GND) or `0x6B` (SDO/SA0 = VDD)[^ism]. The Adafruit 4502 default is 0x6A per the ST rule. The SparkFun LSM6DSV16X board defaults to 0x6B[^amzlsm].

**WHO_AM_I register 0x0F:**

| Part | WHO_AM_I value |
|---|---|
| ISM330DHCX | `0x6B` (0b01101011)[^ism] |
| ASM330LHHX | `0x6B`[^asmx] |
| ASM330LHH | `0x6B`[^asm] |
| LSM6DSV16X | `0x70` (0b01110000)[^lsm] |

Because ISM330DHCX and ASM330LHHX share an ID, detect the part by product configuration, not by WHO_AM_I.

**ISM330DHCX registers:**

- **Config registers[^ism]:**
  - `CTRL1_XL 0x10`: accel ODR and full scale.
  - `CTRL2_G 0x11`: gyro ODR and full scale.
  - `CTRL3_C 0x12`: default 0x04, which is IF_INC (auto-increment). Set BDU here.
- **Data registers[^ism]:**
  - `OUTX_L_G 0x22` to `0x27`: gyro X/Y/Z, int16 LE.
  - `OUTX_L_A 0x28` to `0x2D`: accel X/Y/Z, int16 LE.
- **Accel scaling[^ism]:** 0.061 / 0.122 / 0.244 / 0.488 mg/LSB at ±2 / 4 / 8 / 16 g.
- **Gyro scaling[^ism]:** 4.375 / 8.75 / 17.50 / 35 / 70 mdps/LSB at ±125 / 250 / 500 / 1000 / 2000 dps. The ±4000 dps sensitivity was not extracted (**unverified**).
- **Bias numbers to budget for[^ism]:**
  - Accel zero-g offset ±10 mg typ (±65 max); temperature drift ±0.1 mg/°C typ.
  - Gyro zero-rate ±1 dps typ; drift ±0.005 dps/°C.

**LSM6DSV16X differences:**

- **Config and data registers[^lsm]:** accel ODR is in `CTRL1 0x10`, gyro ODR in `CTRL2 0x11`, and accel full scale in `CTRL8 0x17`. Data registers are `OUTX_L_G 0x22` and `OUTX_L_A 0x28`.
- **Enabling SFLP[^lsm]:**
  1. Set `EMB_FUNC_REG_ACCESS` in `FUNC_CFG_ACCESS 0x01` to reach the embedded-function bank.
  2. Set `SFLP_GAME_EN` in `EMB_FUNC_EN_A 0x04`.
  3. Set `SFLP_ODR 0x5E` (15 to 480 Hz; default 120 Hz).
  4. Set `SFLP_GAME_FIFO_EN` in `EMB_FUNC_FIFO_EN_A 0x44`.
  5. Read the FIFO through `FIFO_DATA_OUT_TAG 0x78`. Tag `0x13` = SFLP game rotation vector.
- **Scaling:** 0.061 mg/LSB at ±2 g; 8.75 mdps/LSB at ±250 dps; 70 mdps/LSB at ±2000 dps[^lsm].

### 6.3 WitMotion HWT901B / WT901C (UART)

Sources: WitMotion official SDK `WITMOTION/WitStandardProtocol_JY901`, files `Arduino/Arduino_sdk/wit_c_sdk.c`, `REG.h` and `examples/wit_c_sdk_normal`[^witsdk]; WT901C datasheet[^wt901c].

- **Default baud:** 9600 8N1[^wt901c]. The HWT901B supports 4800 to 230400[^hwt901b].
- **Output frame (11 bytes):** `0x55 | type | 8 data bytes (4 × int16 LE) | SUM`. SUM is the low 8 bits of the arithmetic sum of bytes 0 through 9[^witsdk].
- **Frame types[^witsdk]:**

| Type | Content |
|---|---|
| 0x50 | time |
| 0x51 | accel (+ temperature) |
| 0x52 | gyro |
| 0x53 | angle (+ version) |
| 0x54 | magnetic |
| 0x56 | pressure |
| 0x59 | quaternion |

- **Scaling[^witsdk]:**
  - accel = raw/32768 × 16 g
  - gyro = raw/32768 × 2000 °/s
  - angle = raw/32768 × 180°
- **Write command (5 bytes):** `0xFF 0xAA | reg | dataL | dataH`[^witsdk].
  - Unlock first by writing KEY: reg `0x69` = `0xB588`, sent as `FF AA 69 88 B5`.
  - Save by writing SAVE: reg `0x00`.
  - Output rate is register RRATE `0x03` (for example `0x06` = 10 Hz, `0x09` = 100 Hz, `0x0B` = 200 Hz).
  - Baud is register BAUD `0x04` (`2` = 9600, `6` = 115200).
  - Output content is register RSW `0x02`.

### 6.4 For completeness: BNO085/086 (if used as a coarse level indicator)

All facts from the BNO08x datasheet[^bno] unless noted.

- **I2C address:** `0x4A`/`0x4B` (SA0).
- **SHTP header (4 bytes):** length LSB, length MSB (bit 15 = continuation), channel, sequence number.
- **Channels:** 0 command, 1 executable, 2 control, 3 input reports, 4 wake reports, 5 gyro rotation vector.
- **Set Feature command:** report ID `0xFD`, then feature report ID, flags, change sensitivity (2 bytes), report interval in µs (4 bytes LE), batch interval (4 bytes), sensor-specific configuration (4 bytes).
- **Report IDs:** rotation vector `0x05`, game rotation vector `0x08`, gravity `0x06`[^sh2].
- **UART-RVC mode** (simplest option):
  - Link: 115200 8N1, 100 Hz.
  - Frame: 19 bytes. Header `0xAA 0xAA`, index, yaw/pitch/roll as int16 in 0.01°, x/y/z accel as int16 in mg, MI, MR, reserved, checksum.
  - Checksum: the sum of the index through reserved bytes.
  - Example frame from the datasheet: `AA AA DE 01 00 92 FF 25 08 8D FE EC FF D1 03 00 00 00 E7`.

---

## 7. Open items (unverified; next steps)

- **Hipnuc CH040 unit price and US availability:** request a quote. Also retrieve the Hipnuc "instruction and programming manual" for the ASCII config commands.
- **Yesense YIS130:** get the datasheet (the product page says to contact sales)[^yis130]. Confirm voltage, baud and output rate. Validate the third-party protocol description[^yesrs] against a live capture.
- **ICM-42688-P:** the TDK datasheet download was blocked (HTTP 403), so VDD and bias instability are unverified. Register addresses come from the PX4 and finani driver headers, not the datasheet[^px4][^finani].
- **WitMotion:** the WT901C datasheet gives both 0.05° and 0.2° for inclination accuracy[^wt901c]. Plan on the larger figure until you bench-test against a precision level.
- **BMI270 current SparkFun price:** confirm on the product page.
- **Septentrio tilt implementation:** not checked.

---

[^bridge]: rcdemuth/esp32bt-bridge, GitHub, https://github.com/rcdemuth/esp32bt-bridge (accessed 2026-12-21)
[^tilt]: SparkFun RTK Everywhere Firmware, `Firmware/RTK_Everywhere/Tilt.ino`, https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware/blob/main/Firmware/RTK_Everywhere/Tilt.ino (accessed 2026-12-21; last commit 0315cb6, 2026-12-07)
[^rtkino]: `Firmware/RTK_Everywhere/RTK_Everywhere.ino`, https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware/blob/main/Firmware/RTK_Everywhere/RTK_Everywhere.ino (accessed 2026-12-21)
[^um980]: `Firmware/RTK_Everywhere/GNSS_UM980.ino`, https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware/blob/main/Firmware/RTK_Everywhere/GNSS_UM980.ino (accessed 2026-12-21)
[^settings]: `Firmware/RTK_Everywhere/settings.h`, https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware/blob/main/Firmware/RTK_Everywhere/settings.h (accessed 2026-12-21)
[^begin]: `Firmware/RTK_Everywhere/Begin.ino`, https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware/blob/main/Firmware/RTK_Everywhere/Begin.ino (accessed 2026-12-21)
[^im19lib]: SparkFun IM19 IMU Arduino Library, `src/SparkFun_IM19_IMU_Arduino_Library.h` and `.cpp`, https://github.com/sparkfun/SparkFun_IM19_IMU_Arduino_Library (accessed 2026-12-21)
[^im19brk]: SparkFun IM19 IMU Breakout repo, https://github.com/sparkfun/SparkFun_IM19_IMU_Breakout (accessed 2026-12-21)
[^im19sf]: SparkFun 9DoF IMU Breakout - IM19 (SEN-30381), https://www.sparkfun.com/sparkfun-9dof-imu-breakout-im19.html (accessed 2026-12-21)
[^im19man]: Inertial module IM19 User Manual V1.1, https://cdn.sparkfun.com/assets/2/2/d/f/d/IM19_IMU_Tilt_Sensor_v1_1_10.pdf (accessed 2026-12-21)
[^flex]: SparkFun GNSS Flex System Hookup Guide, IM19 section, https://docs.sparkfun.com/SparkFun_GNSS_Flex_System/im19/ (accessed 2026-12-21)
[^um981]: Unicore UM981S product page, https://en.unicore.com/products/um981S/ (accessed 2026-12-21)
[^gnssstore]: GNSS Store, Unicore UM981 RTK GNSS Receiver Board (ELT0260), https://gnss.store/products/elt0260 (accessed 2026-12-21)
[^bno]: CEVA BNO08X Datasheet 1000-3927 v1.17, https://www.ceva-ip.com/wp-content/uploads/BNO080_085-Datasheet.pdf (accessed 2026-12-21)
[^sh2]: Adafruit_BNO08x `src/sh2.h`, https://github.com/adafruit/Adafruit_BNO08x/blob/master/src/sh2.h (accessed 2026-12-21)
[^ada4754]: Adafruit BNO085 breakout, product 4754, https://www.adafruit.com/product/4754 (accessed 2026-12-21)
[^alibno]: AliExpress search listings for BNO085 modules, https://www.aliexpress.com/w/wholesale-ahrs-module.html and https://www.aliexpress.com/w/wholesale-ar-based-measurement.html (search-result snippets; accessed 2026-12-21)
[^sf22857]: SparkFun VR IMU Breakout - BNO086 (SEN-22857), https://www.sparkfun.com/sparkfun-vr-imu-breakout-bno086-qwiic.html (accessed 2026-12-21)
[^dk22857]: DigiKey 1568-22857-ND, https://www.digikey.com/en/products/detail/sparkfun-electronics/22857/21443055 (accessed 2026-12-21)
[^icm42688prod]: TDK InvenSense ICM-42688-P product page, https://www.invensense.tdk.com/en-us/products/6-axis/icm-42688-p (accessed 2026-12-21)
[^px4]: PX4 `InvenSense_ICM42688P_registers.hpp`, https://github.com/PX4/PX4-Autopilot/blob/main/src/drivers/imu/invensense/icm42688p/InvenSense_ICM42688P_registers.hpp (accessed 2026-12-21)
[^finani]: finani/ICM42688 Arduino library (README and `src/registers.h`), https://github.com/finani/ICM42688 (accessed 2026-12-21)
[^dk42688]: DigiKey ICM-42688-P, https://www.digikey.com/en/products/detail/tdk-invensense/ICM-42688-P/11679713 (accessed 2026-12-21)
[^rs42688]: RS France, MikroElektronika 6DOF IMU 14 Click (MIKROE-4237), https://fr.rs-online.com/web/p/kits-de-developpement-pour-capteur/2162653 (accessed 2026-12-21)
[^icm45686ds]: TDK ICM-45686 Datasheet DS-000577 (distributor mirror), https://cdn.semikey.com/upload/pdfs/5d/e0/5de0227da298aa08047b1c8eafccab03.pdf (accessed 2026-12-21)
[^dk45686]: DigiKey EV_ICM-45686, https://www.digikey.com/en/products/detail/tdk-invensense/EV-ICM-45686/24883422 (accessed 2026-12-21)
[^dk45686jp]: DigiKey Japan ICM-45686, https://www.digikey.jp/ja/products/detail/tdk-invensense/ICM-45686/24374985 (accessed 2026-12-21)
[^ism]: ST ISM330DHCX datasheet DS13012 Rev 7, https://www.st.com/resource/en/datasheet/ism330dhcx.pdf (accessed 2026-12-21)
[^ada4502]: Adafruit ISM330DHCX, product 4502, https://www.adafruit.com/product/4502 (accessed 2026-12-21)
[^lsm]: ST LSM6DSV16X datasheet DS13510 Rev 4, https://www.st.com/resource/en/datasheet/lsm6dsv16x.pdf (accessed 2026-12-21)
[^sf21325]: SparkFun 6DoF IMU Breakout - LSM6DSV16X (SEN-21325), https://www.sparkfun.com/sparkfun-6dof-imu-breakout-lsm6dsv16x-qwiic.html (accessed 2026-12-21)
[^amzlsm]: SparkFun Micro 6DoF IMU Breakout - LSM6DSV16X listing ("I2C addresses: 0x6B (Default), 0x6A"), https://www.amazon.com/SparkFun-Micro-6DoF-Breakout-Accelerometer/dp/B0C9SFRF2K (accessed 2026-12-21)
[^asmx]: ST ASM330LHHX datasheet, https://www.st.com/resource/en/datasheet/asm330lhhx.pdf (accessed 2026-12-21)
[^asm]: ST ASM330LHH datasheet, https://www.st.com/resource/en/datasheet/asm330lhh.pdf (accessed 2026-12-21)
[^dk212]: DigiKey STEVAL-MKI212V1 (ASM330LHHX adapter), https://www.digikey.com/en/products/detail/stmicroelectronics/STEVAL-MKI212V1/16546736 (accessed 2026-12-21)
[^dk193]: DigiKey STEVAL-MKI193V1 (ASM330LHH adapter), https://www.digikey.com/en/products/detail/stmicroelectronics/STEVAL-MKI193V1/10078017 (accessed 2026-12-21)
[^bmi088]: Bosch BMI088 datasheet, https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmi088-ds001.pdf (accessed 2026-12-21)
[^dk088]: DigiKey Seeed Grove 6-Axis BMI088 (101020584), https://www.digikey.com/en/products/detail/seeed-technology-co-ltd/101020584/9697034 (accessed 2026-12-21)
[^bmi270]: Bosch BMI270 datasheet, https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmi270-ds000.pdf (accessed 2026-12-21)
[^sf270]: SparkFun news post "Enclosed RTKs & 6DoF IMUs" (BMI270 SEN-22397 at $14.95), https://news.sparkfun.com/7372; product page https://www.sparkfun.com/sparkfun-6dof-imu-breakout-bmi270-qwiic.html (accessed 2026-12-21)
[^wt901c]: WitMotion WT901C-TTL Datasheet v23-0627, https://m.media-amazon.com/images/I/81KVNjp6KjL.pdf (accessed 2026-12-21)
[^witsdk]: WITMOTION/WitStandardProtocol_JY901, `Arduino/Arduino_sdk/wit_c_sdk.c`, `REG.h`, `examples/wit_c_sdk_normal/wit_c_sdk_normal.ino`, https://github.com/WITMOTION/WitStandardProtocol_JY901 (accessed 2026-12-21)
[^witstore]: WitMotion store, Digital Inclinometers collection, https://witmotion-sensor.com/collections/digital-inclinometers (accessed 2026-12-21)
[^hwt901b]: WitMotion store, HWT901B product page, https://witmotion-sensor.com/products/military-grade-accelerometer-inclinometer-hwt901b-mpu9250-9-axis-gyroscope-anglexy-0-05-accuracy-digital-compass-air-pressure-altitude-rm3100-magnetometer-compensation-and-kalman-filtering (accessed 2026-12-21)
[^hwt901bamz]: Amazon, WitMotion HWT901B-TTL, https://www.amazon.com/Industrial-Grade-Accelerometer-Inclinometer-Magnetometer-Compensation/dp/B0HPSRYCPF (accessed 2026-12-21)
[^hwt905]: WitMotion store, HWT905 product page, https://witmotion-sensor.com/products/accelerometer-with-self-recovering-magnetic-ield-chip-inclinometer-hwt905-ttl-mpu-9250 (accessed 2026-12-21)
[^hwt905amz]: Amazon, WitMotion HWT905-TTL, https://www.amazon.com/Industrial-Grade-Accelerometer-Inclinometer-HWT905-Magnetometer/dp/B0GYR72YSM (accessed 2026-12-21)
[^ch0x0]: Hipnuc CH0X0 Series Datasheet REV 1.6, https://download.hipnuc.com/datasheets/ch0x0_datasheet_en.pdf (accessed 2026-12-21)
[^chevk]: Hipnuc CH0X0_EVK User Manual, https://www.hipnuc.com/static/file/ch0x0/ch0x0_evk_um_en.pdf (accessed 2026-12-21)
[^amzch040]: Amazon listing "HiPNUC High Performance CH040MP Array IMU VRU AHRS" (page returned HTTP 503; price not retrieved), https://www.amazon.com/Generic-Performance-IMU-AHRS-Synchronous/dp/B0D9KN7PBB (accessed 2026-12-21)
[^hipsdk]: Hipnuc official SDK, `c/hipnuc/hipnuc_decoder.c`, https://github.com/hipnuc/products (accessed 2026-12-21)
[^hi14]: Hipnuc HI14 Series Datasheet REV 1.8, https://www.hipnuc.com/static/file/hi14/HI14_DataSheet_1.8_EN.pdf (accessed 2026-12-21)
[^yis130]: Yesense YIS130 product page, https://www.yesense.com/yis130 (accessed 2026-12-21)
[^yesense]: Yesense home page product menu, https://www.yesense.com/ (accessed 2026-12-21)
[^aliyes]: AliExpress search "yesense" (YIS130 listing $61.79), https://www.aliexpress.com/w/wholesale-yesense.html (accessed 2026-12-21)
[^yesrs]: jeff-hykin/yesense-imu-rust, `src/protocol.rs` (derived from the Yesense ROS 2 SDK decoder), https://github.com/jeff-hykin/yesense-imu-rust (accessed 2026-12-21)
[^mti630]: Xsens MTi-630 datasheet, https://www.mouser.com/datasheet/2/1484/MTi_630-3193445.pdf (accessed 2026-12-21)
[^mti3]: Xsens MTi-3 datasheet, https://www.mouser.com/datasheet/2/1484/MTi_3-3193818.pdf (accessed 2026-12-21)
