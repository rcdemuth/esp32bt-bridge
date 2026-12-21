/*
  ImuTypes.h - Common types for the optional IMU / tilt-compensation module.

  Self-contained, header-only, no Arduino dependencies (so it can be unit tested on a PC).
  See docs/hardware/IMU_COMPARISON.md and src/Imu/README.md for background.

  Angle conventions used throughout this module (aerospace / NED):
    * Body frame: x forward, y right, z down.
    * roll  = rotation about x, + when the right side goes down     (degrees)
    * pitch = rotation about y, + when the nose (x axis) goes up    (degrees)
    * yaw   = rotation about z, + clockwise seen from above, 0 = true north (degrees)
  Each vendor uses its own axis convention; ImuMounting (TiltMath.h) maps a sensor's output onto
  this convention. Always verify the signs on the bench before trusting a tilt-compensated point.
*/
#pragma once

#include <math.h>
#include <stdint.h>
#include <string.h>

namespace imu
{

enum class ImuType : uint8_t
{
    None = 0,
    Hipnuc = 1,    // Hipnuc CH040 / CH0X0 / HI14 family, UART, HI91 frame
    WitMotion = 2, // WitMotion WT901 / WT901C / HWT901B / HWT905, UART, 0x55 frame
    St6Axis = 3,   // ST ISM330DHCX / ASM330LHH(X) / LSM6DSV16X raw 6-axis on I2C (fusion on the ESP32)
    Bno08xRvc = 4, // Bosch/CEVA BNO085/BNO086 in UART-RVC mode (coarse e-bubble only)
};

inline const char *imuTypeName(ImuType type)
{
    switch (type)
    {
    case ImuType::Hipnuc:
        return "Hipnuc HI91";
    case ImuType::WitMotion:
        return "WitMotion";
    case ImuType::St6Axis:
        return "ST 6-axis";
    case ImuType::Bno08xRvc:
        return "BNO08x RVC";
    default:
        return "None";
    }
}

// Attitude reported by a sensor or computed by TiltFilter
struct Attitude
{
    float rollDeg = 0;
    float pitchDeg = 0;
    float yawDeg = 0;
    bool yawValid = false; // false when yaw is relative (6-axis gyro integration) or untrusted
    bool valid = false;
    uint32_t timestampMs = 0;
};

// Raw inertial sample
struct InertialSample
{
    float accelG[3] = {0, 0, 0};    // g
    float gyroDps[3] = {0, 0, 0};   // degrees per second
    bool valid = false;
    uint32_t timestampMs = 0;
};

// Little-endian helpers (ESP32 and x86 are both little-endian, but keep this explicit)
inline uint16_t readU16LE(const uint8_t *p)
{
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

inline int16_t readI16LE(const uint8_t *p)
{
    return (int16_t)readU16LE(p);
}

inline uint32_t readU32LE(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

inline float readF32LE(const uint8_t *p)
{
    uint32_t bits = readU32LE(p);
    float value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

inline float wrap360(float deg)
{
    while (deg < 0)
        deg += 360.0f;
    while (deg >= 360.0f)
        deg -= 360.0f;
    return deg;
}

} // namespace imu
