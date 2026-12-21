/*
  Imu.ino - Optional IMU / survey-pole tilt support for the bridge.

  Off by default: nothing here is compiled unless COMPILE_IMU is defined, e.g.
    arduino-cli compile ... --build-property "compiler.cpp.extra_flags=-DCOMPILE_IMU -DIMU_TYPE=1"
  or by uncommenting the #define below. imuBegin() is a no-op when COMPILE_IMU is not defined.

  The drivers live in src/Imu/ (header-only, host-testable, see src/Imu/README.md and
  docs/hardware/IMU_COMPARISON.md). This file is only the ESP32 glue:
    * starts a FreeRTOS task that reads the IMU (UART2 or I2C) at ~100 Hz,
    * keeps the latest attitude in a spinlock-protected copy (same pattern as RTK Everywhere Tilt.ino),
    * exposes imuTiltDeg() / imuIsLevel() and imuNmeaFeed() for the GNSS -> Bluetooth path.

  Wiring the NMEA splice into the data path (not done by default, to keep the bridge byte-transparent):
    in serialReadStandardMode(), pass each byte read from the GNSS through imuNmeaFeed() and let
    imuNmeaEmit() write into serialReceiveBuffer instead of writing the byte directly.

  IMU_TYPE values (imu::ImuType):
    1 = Hipnuc CH040/CH0X0/HI14 (UART, HI91, 115200)
    2 = WitMotion WT901C/HWT901B/HWT905 TTL (UART 0x55 protocol, 9600 default -> set to 115200)
    3 = ST ISM330DHCX / ASM330LHH(X) / LSM6DSV16X (I2C, fusion on the ESP32)
    4 = BNO085/BNO086 UART-RVC (coarse e-bubble only)
*/

// #define COMPILE_IMU // Uncomment to build IMU support into the firmware

#ifdef COMPILE_IMU

#include "src/Imu/ImuModule.h"
#include "src/Imu/ImuService.h"

#ifndef IMU_TYPE
#define IMU_TYPE 1
#endif

// Pins. Defaults suit an ESP32 DevKit (UART2 on 16/17, I2C on 21/22).
// On a stock BlueSMiRF v2 only TX/RX/CTS/RTS are broken out: with flow control disabled, CTS (GPIO19) and
// RTS (GPIO22) can be re-used as IMU_UART_RX / IMU_UART_TX. Check the schematic before doing so.
#ifndef IMU_UART_RX
#define IMU_UART_RX 16
#endif
#ifndef IMU_UART_TX
#define IMU_UART_TX 17
#endif
#ifndef IMU_UART_BAUD
#define IMU_UART_BAUD 115200
#endif
#ifndef IMU_I2C_SDA
#define IMU_I2C_SDA 21
#endif
#ifndef IMU_I2C_SCL
#define IMU_I2C_SCL 22
#endif
#ifndef IMU_POLE_LENGTH_M
#define IMU_POLE_LENGTH_M 1.8
#endif

static imu::ImuService imuService;

void imuBegin()
{
    imu::ImuServiceConfig cfg;
    cfg.type = (imu::ImuType)IMU_TYPE;
    cfg.uartRx = IMU_UART_RX;
    cfg.uartTx = IMU_UART_TX;
    cfg.uartBaud = IMU_UART_BAUD;
    cfg.i2cSda = IMU_I2C_SDA;
    cfg.i2cScl = IMU_I2C_SCL;

    imuService.tilt.poleLengthM = IMU_POLE_LENGTH_M;
    imuService.tilt.mode = imu::TiltMode::ElectronicBubble; // Compensate needs a trusted heading source

    imuService.begin(cfg, &Serial);
}

// Latest tilt from vertical in degrees, or -1 if no fresh attitude
float imuTiltDeg()
{
    return imuService.tiltDeg();
}

bool imuIsLevel()
{
    float t = imuService.tiltDeg();
    return t >= 0 && t <= imuService.tilt.bubbleToleranceDeg;
}

uint32_t imuFramesDecoded()
{
    return imuService.framesDecoded();
}

// GNSS -> Bluetooth NMEA splice (see header comment). sink receives the possibly modified bytes.
void imuNmeaSetSink(void (*sink)(const uint8_t *, size_t))
{
    imuService.setNmeaSink(sink);
}

void imuNmeaFeed(uint8_t b)
{
    imuService.nmeaFeed(b);
}

#else // COMPILE_IMU

void imuBegin()
{
}

#endif // COMPILE_IMU
