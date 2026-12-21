/*
  ImuParsers.h - Byte-at-a-time frame parsers for UART AHRS modules.

  Header-only and hardware independent: feed() every received byte and read attitude() when it
  returns true. The ESP32 glue (Imu.ino) owns the HardwareSerial; host tests feed captured bytes.

  Protocol sources (accessed 2026-12-21):
    Hipnuc HI91:  hipnuc/products SDK, c/hipnuc/hipnuc_decoder.c; CH0X0 datasheet rev 1.6
    WitMotion:    WITMOTION/WitStandardProtocol_JY901, wit_c_sdk.c / REG.h
    BNO08x RVC:   CEVA BNO08X datasheet, UART-RVC section (19-byte frame, example frame used in tests)
*/
#pragma once

#include "ImuTypes.h"

namespace imu
{

//----------------------------------------------------------------------------------------------
// Hipnuc HI91 (CH040, CH0X0, HI14 ...)
//   0x5A 0xA5 | len (u16 LE) | crc (u16 LE) | payload[len]
//   CRC-16/XMODEM over the 4 bytes sync+len, continued over the payload.
//   Payload tag 0x91: roll/pitch/yaw floats at payload offsets 48/52/56 (deg),
//   acc[3] at 12 (g), gyr[3] at 24 (deg/s), system_time u32 at 8 (ms).
//----------------------------------------------------------------------------------------------
class HipnucParser
{
  public:
    static const uint16_t maxPayload = 256;

    static uint16_t crc16Xmodem(uint16_t crc, const uint8_t *data, uint32_t length)
    {
        for (uint32_t i = 0; i < length; i++)
        {
            crc ^= (uint16_t)data[i] << 8;
            for (int bit = 0; bit < 8; bit++)
                crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
        }
        return crc;
    }

    // Returns true when a valid HI91 frame has been decoded
    bool feed(uint8_t b)
    {
        switch (_state)
        {
        case 0:
            if (b == 0x5A)
            {
                _header[0] = b;
                _state = 1;
            }
            break;
        case 1:
            if (b == 0xA5)
            {
                _header[1] = b;
                _state = 2;
                _index = 2;
            }
            else
                _state = (b == 0x5A) ? 1 : 0;
            break;
        case 2: // len and crc
            _header[_index++] = b;
            if (_index == 6)
            {
                _length = readU16LE(&_header[2]);
                if (_length == 0 || _length > maxPayload)
                {
                    _lengthErrors++;
                    _state = 0;
                    break;
                }
                _index = 0;
                _state = 3;
            }
            break;
        case 3: // payload
            _payload[_index++] = b;
            if (_index == _length)
            {
                _state = 0;
                return processFrame();
            }
            break;
        }
        return false;
    }

    const Attitude &attitude() const { return _attitude; }
    const InertialSample &sample() const { return _sample; }
    uint32_t crcErrors() const { return _crcErrors; }
    uint32_t framesDecoded() const { return _frames; }

  private:
    bool processFrame()
    {
        uint16_t crc = crc16Xmodem(0, _header, 4);
        crc = crc16Xmodem(crc, _payload, _length);
        if (crc != readU16LE(&_header[4]))
        {
            _crcErrors++;
            return false;
        }

        // A payload can carry one HI91 packet (76 bytes). Other tags (HI81/HI83 ...) are ignored.
        if (_payload[0] != 0x91 || _length < 76)
            return false;

        const uint8_t *p = _payload;
        _sample.timestampMs = readU32LE(p + 8);
        for (int i = 0; i < 3; i++)
        {
            _sample.accelG[i] = readF32LE(p + 12 + 4 * i);
            _sample.gyroDps[i] = readF32LE(p + 24 + 4 * i);
        }
        _sample.valid = true;

        _attitude.rollDeg = readF32LE(p + 48);
        _attitude.pitchDeg = readF32LE(p + 52);
        _attitude.yawDeg = readF32LE(p + 56);
        _attitude.yawValid = false; // 6-axis CH040 yaw is relative; 9-axis yaw is magnetic (untrusted near poles)
        _attitude.timestampMs = _sample.timestampMs;
        _attitude.valid = true;
        _frames++;
        return true;
    }

    uint8_t _state = 0;
    uint8_t _header[6] = {0};
    uint8_t _payload[maxPayload] = {0};
    uint16_t _length = 0;
    uint16_t _index = 0;
    uint32_t _crcErrors = 0;
    uint32_t _lengthErrors = 0;
    uint32_t _frames = 0;
    Attitude _attitude;
    InertialSample _sample;
};

//----------------------------------------------------------------------------------------------
// WitMotion standard protocol (WT901, WT901C-TTL, HWT901B-TTL, HWT905-TTL, WTGAHRS*)
//   0x55 | type | 8 data bytes (4 x int16 LE) | sum of bytes 0..9 (low 8 bits)
//   0x51 accel: raw/32768*16 g   0x52 gyro: raw/32768*2000 dps   0x53 angle: raw/32768*180 deg
//----------------------------------------------------------------------------------------------
class WitMotionParser
{
  public:
    // Returns true when a new angle (0x53) frame has been decoded
    bool feed(uint8_t b)
    {
        if (_index == 0 && b != 0x55)
            return false;

        _frame[_index++] = b;
        if (_index < 11)
            return false;
        _index = 0;

        uint8_t sum = 0;
        for (int i = 0; i < 10; i++)
            sum += _frame[i];
        if (sum != _frame[10])
        {
            _checksumErrors++;
            // Resynchronize: look for another 0x55 inside the rejected frame
            for (int i = 1; i < 11; i++)
            {
                if (_frame[i] == 0x55)
                {
                    uint8_t tail[11];
                    int count = 11 - i;
                    memcpy(tail, &_frame[i], count);
                    memcpy(_frame, tail, count);
                    _index = count;
                    break;
                }
            }
            return false;
        }

        const uint8_t *d = &_frame[2];
        switch (_frame[1])
        {
        case 0x51:
            for (int i = 0; i < 3; i++)
                _sample.accelG[i] = readI16LE(d + 2 * i) / 32768.0f * 16.0f;
            break;
        case 0x52:
            for (int i = 0; i < 3; i++)
                _sample.gyroDps[i] = readI16LE(d + 2 * i) / 32768.0f * 2000.0f;
            _sample.valid = true;
            break;
        case 0x53:
            _attitude.rollDeg = readI16LE(d + 0) / 32768.0f * 180.0f;
            _attitude.pitchDeg = readI16LE(d + 2) / 32768.0f * 180.0f;
            _attitude.yawDeg = readI16LE(d + 4) / 32768.0f * 180.0f;
            _attitude.yawValid = false; // magnetic or relative; do not trust on a steel pole
            _attitude.valid = true;
            _frames++;
            return true;
        default:
            break;
        }
        return false;
    }

    // Build a register write command: FF AA reg dataL dataH
    static void buildWrite(uint8_t reg, uint16_t value, uint8_t out[5])
    {
        out[0] = 0xFF;
        out[1] = 0xAA;
        out[2] = reg;
        out[3] = value & 0xFF;
        out[4] = value >> 8;
    }

    // Register numbers used by the glue code
    static const uint8_t regSave = 0x00;
    static const uint8_t regRate = 0x03; // 0x06 = 10 Hz, 0x09 = 100 Hz, 0x0B = 200 Hz
    static const uint8_t regBaud = 0x04; // 2 = 9600, 6 = 115200
    static const uint8_t regKey = 0x69;  // write 0xB588 to unlock
    static const uint16_t unlockKey = 0xB588;

    const Attitude &attitude() const { return _attitude; }
    const InertialSample &sample() const { return _sample; }
    uint32_t checksumErrors() const { return _checksumErrors; }
    uint32_t framesDecoded() const { return _frames; }

  private:
    uint8_t _frame[11] = {0};
    uint8_t _index = 0;
    uint32_t _checksumErrors = 0;
    uint32_t _frames = 0;
    Attitude _attitude;
    InertialSample _sample;
};

//----------------------------------------------------------------------------------------------
// BNO085/BNO086 UART-RVC (PS0 high, PS1 low): 115200 8N1, 100 Hz, 19-byte frame
//   AA AA | index | yaw pitch roll (int16 LE, 0.01 deg) | x y z accel (int16 LE, mg) | MI MR | reserved | csum
//   csum = sum of bytes 2..17 (low 8 bits)
// CEVA specifies ~1.5 deg static roll/pitch error: use as an electronic bubble only.
//----------------------------------------------------------------------------------------------
class Bno08xRvcParser
{
  public:
    bool feed(uint8_t b)
    {
        if (_index == 0 && b != 0xAA)
            return false;
        if (_index == 1 && b != 0xAA)
        {
            _index = 0;
            return false;
        }
        _frame[_index++] = b;
        if (_index < 19)
            return false;
        _index = 0;

        uint8_t sum = 0;
        for (int i = 2; i < 18; i++)
            sum += _frame[i];
        if (sum != _frame[18])
        {
            _checksumErrors++;
            return false;
        }
        _attitude.yawDeg = readI16LE(&_frame[3]) * 0.01f;
        _attitude.pitchDeg = readI16LE(&_frame[5]) * 0.01f;
        _attitude.rollDeg = readI16LE(&_frame[7]) * 0.01f;
        _attitude.yawValid = false;
        _attitude.valid = true;
        for (int i = 0; i < 3; i++)
            _sample.accelG[i] = readI16LE(&_frame[9 + 2 * i]) * 0.001f;
        _frames++;
        return true;
    }

    const Attitude &attitude() const { return _attitude; }
    const InertialSample &sample() const { return _sample; }
    uint32_t checksumErrors() const { return _checksumErrors; }
    uint32_t framesDecoded() const { return _frames; }

  private:
    uint8_t _frame[19] = {0};
    uint8_t _index = 0;
    uint32_t _checksumErrors = 0;
    uint32_t _frames = 0;
    Attitude _attitude;
    InertialSample _sample;
};

} // namespace imu
