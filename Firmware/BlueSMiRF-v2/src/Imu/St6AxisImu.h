/*
  St6AxisImu.h - Minimal I2C driver for ST 6-axis IMUs used for pole tilt:
    ISM330DHCX (Adafruit 4502, SparkFun 19764), ASM330LHH / ASM330LHHX (automotive), LSM6DSV16X.

  Register facts (ST datasheets, accessed 2026-12-21; see docs/hardware/IMU_COMPARISON.md section 6.2):
    I2C address 0x6A (SA0 low) or 0x6B (SA0 high). WHO_AM_I @0x0F: 0x6B = ISM330DHCX / ASM330LHH(X),
    0x70 = LSM6DSV16X. Gyro data OUTX_L_G @0x22..0x27, accel OUTX_L_A @0x28..0x2D, int16 LE.
    ISM330DHCX: CTRL1_XL 0x10 (ODR[7:4], FS[3:2]), CTRL2_G 0x11 (ODR[7:4], FS[3:2]), CTRL3_C 0x12 (BDU bit6,
    IF_INC bit2). LSM6DSV16X: CTRL1 0x10 (accel ODR[3:0]), CTRL2 0x11 (gyro ODR[3:0]), CTRL6 0x15 (FS_G),
    CTRL8 0x17 (FS_XL), CTRL3 0x12 (BDU bit6, IF_INC bit2).
  Both are configured for ~104/120 Hz, +/-4 g (0.122 mg/LSB) and +/-250 dps (8.75 mdps/LSB).
  The LSM6DSV16X bit fields marked "verify" were taken from the datasheet register map summary; confirm
  on hardware (read back CTRL registers) before relying on them.

  Output axes are the sensor's own axes. Use ImuMounting to map them onto NED (x fwd, y right, z down);
  for a breakout lying flat, component side up, ST's z axis points UP, so negate y and z (rotate 180 deg
  about x) or mount the board upside down.
*/
#pragma once

#ifdef ARDUINO

#include <Wire.h>

#include "ImuTypes.h"

namespace imu
{

class St6AxisImu
{
  public:
    enum class Chip : uint8_t
    {
        Unknown = 0,
        Ism330dhcxFamily = 1, // ISM330DHCX, ASM330LHH, ASM330LHHX (same WHO_AM_I 0x6B)
        Lsm6dsv16x = 2,
    };

    // Try both addresses unless one is given
    bool begin(TwoWire &wire = Wire, uint8_t address = 0)
    {
        _wire = &wire;
        const uint8_t candidates[2] = {0x6A, 0x6B};
        for (int i = 0; i < 2; i++)
        {
            uint8_t a = address ? address : candidates[i];
            uint8_t id = 0;
            if (readRegs(a, 0x0F, &id, 1))
            {
                if (id == 0x6B)
                    _chip = Chip::Ism330dhcxFamily;
                else if (id == 0x70)
                    _chip = Chip::Lsm6dsv16x;
                if (_chip != Chip::Unknown)
                {
                    _address = a;
                    _whoAmI = id;
                    break;
                }
            }
            if (address)
                break;
        }
        if (_chip == Chip::Unknown)
            return false;

        // Software reset: CTRL3 bit0 (SW_RESET) on both families
        writeReg(0x12, 0x01);
        delay(20);

        bool ok = true;
        if (_chip == Chip::Ism330dhcxFamily)
        {
            ok &= writeReg(0x12, 0x44); // CTRL3_C: BDU | IF_INC
            ok &= writeReg(0x10, 0x48); // CTRL1_XL: ODR 104 Hz (0100), FS +/-4 g (10)
            ok &= writeReg(0x11, 0x40); // CTRL2_G:  ODR 104 Hz (0100), FS +/-250 dps (00)
        }
        else
        {
            ok &= writeReg(0x12, 0x44); // CTRL3: BDU | IF_INC
            ok &= writeReg(0x17, 0x01); // CTRL8: FS_XL +/-4 g                  (verify)
            ok &= writeReg(0x15, 0x01); // CTRL6: FS_G +/-250 dps               (verify)
            ok &= writeReg(0x10, 0x06); // CTRL1: accel ODR 120 Hz, high-perf    (verify)
            ok &= writeReg(0x11, 0x06); // CTRL2: gyro ODR 120 Hz, high-perf     (verify)
        }
        _accelScaleG = 0.122e-3f;  // g per LSB at +/-4 g
        _gyroScaleDps = 8.75e-3f;  // dps per LSB at +/-250 dps
        return ok;
    }

    // Read one sample (gyro + accel in a single 12-byte burst)
    bool read(InertialSample &s)
    {
        uint8_t raw[12];
        if (!readRegs(_address, 0x22, raw, sizeof(raw)))
            return false;
        for (int i = 0; i < 3; i++)
        {
            s.gyroDps[i] = readI16LE(&raw[2 * i]) * _gyroScaleDps;
            s.accelG[i] = readI16LE(&raw[6 + 2 * i]) * _accelScaleG;
        }
        s.timestampMs = millis();
        s.valid = true;
        return true;
    }

    Chip chip() const { return _chip; }
    uint8_t address() const { return _address; }
    uint8_t whoAmI() const { return _whoAmI; }
    const char *chipName() const
    {
        return _chip == Chip::Lsm6dsv16x ? "LSM6DSV16X"
               : _chip == Chip::Ism330dhcxFamily ? "ISM330DHCX/ASM330LHH(X)"
                                                  : "unknown";
    }

  private:
    bool writeReg(uint8_t reg, uint8_t value)
    {
        _wire->beginTransmission(_address);
        _wire->write(reg);
        _wire->write(value);
        return _wire->endTransmission() == 0;
    }

    bool readRegs(uint8_t address, uint8_t reg, uint8_t *data, uint8_t length)
    {
        _wire->beginTransmission(address);
        _wire->write(reg);
        if (_wire->endTransmission(false) != 0)
            return false;
        if (_wire->requestFrom(address, length) != length)
            return false;
        for (uint8_t i = 0; i < length; i++)
            data[i] = _wire->read();
        return true;
    }

    TwoWire *_wire = nullptr;
    uint8_t _address = 0;
    uint8_t _whoAmI = 0;
    Chip _chip = Chip::Unknown;
    float _accelScaleG = 0;
    float _gyroScaleDps = 0;
};

} // namespace imu

#endif // ARDUINO
