/*
  ImuService.h - ESP32 runtime for the IMU module: owns the port, runs a FreeRTOS reader task, keeps the
  latest attitude behind a spinlock, and feeds the NMEA tilt splicer.

  Kept in a header (not in Imu.ino) because the Arduino builder generates prototypes for .ino functions
  ahead of any #include, which breaks signatures that use imu:: types.
*/
#pragma once

#ifdef ARDUINO

#include <Arduino.h>
#include <Wire.h>

#include "ImuParsers.h"
#include "NmeaTilt.h"
#include "St6AxisImu.h"
#include "TiltMath.h"

namespace imu
{

struct ImuServiceConfig
{
    ImuType type = ImuType::Hipnuc;
    int uartRx = 16;
    int uartTx = 17;
    uint32_t uartBaud = 115200;
    int i2cSda = 21;
    int i2cScl = 22;
    uint8_t uartNumber = 2;
};

class ImuService
{
  public:
    ImuMounting mounting;
    TiltConfig tilt;

    ImuService() : _serial(2), _nmea(nmeaEmitThunk, this) {}

    // log may be nullptr. Returns true if the sensor answered (I2C) or the port opened (UART).
    bool begin(const ImuServiceConfig &cfg, Print *log)
    {
        _cfg = cfg;
        if (_cfg.type == ImuType::None)
            return false;

        if (_cfg.type == ImuType::St6Axis)
        {
            Wire.begin(_cfg.i2cSda, _cfg.i2cScl, 400000);
            _online = _st.begin(Wire);
            if (log)
            {
                if (_online)
                    log->printf("IMU: %s at 0x%02X\r\n", _st.chipName(), _st.address());
                else
                    log->println("IMU: ST 6-axis not detected on I2C");
            }
        }
        else
        {
            if (_cfg.type == ImuType::WitMotion)
                configureWitMotion();
            _serial.begin(_cfg.uartBaud, SERIAL_8N1, _cfg.uartRx, _cfg.uartTx);
            _online = true; // Confirmed by framesDecoded() once data arrives
            if (log)
                log->printf("IMU: %s on UART%d RX%d TX%d %lu baud\r\n", imuTypeName(_cfg.type), _cfg.uartNumber,
                            _cfg.uartRx, _cfg.uartTx, (unsigned long)_cfg.uartBaud);
        }

        if (_online && _task == nullptr)
            xTaskCreate(taskEntry, "IMU", 4000, this, 1, &_task);
        return _online;
    }

    Attitude latest()
    {
        portENTER_CRITICAL(&_lock);
        Attitude a = _attitude;
        portEXIT_CRITICAL(&_lock);
        return a;
    }

    // Degrees from vertical, or -1 if there is no fresh attitude
    float tiltDeg()
    {
        Attitude a = latest();
        if (!a.valid || millis() - a.timestampMs > tilt.maxAttitudeAgeMs)
            return -1;
        return tiltMagnitudeDeg(a.rollDeg, a.pitchDeg);
    }

    uint32_t framesDecoded() const
    {
        switch (_cfg.type)
        {
        case ImuType::Hipnuc:
            return _hipnuc.framesDecoded();
        case ImuType::WitMotion:
            return _wit.framesDecoded();
        case ImuType::Bno08xRvc:
            return _rvc.framesDecoded();
        default:
            return _stSamples;
        }
    }

    // Heading from an external source (dual-antenna GNSS, course over ground ...). Enables
    // horizontal compensation when tilt.mode == TiltMode::Compensate.
    void setHeading(float headingDeg, bool trusted)
    {
        portENTER_CRITICAL(&_lock);
        _headingDeg = headingDeg;
        _headingTrusted = trusted;
        portEXIT_CRITICAL(&_lock);
    }

    // NMEA splice: bytes go in through nmeaFeed() and come out through the sink
    void setNmeaSink(void (*sink)(const uint8_t *, size_t)) { _sink = sink; }

    void nmeaFeed(uint8_t b)
    {
        if (b == '$') // Refresh the solution once per sentence
        {
            portENTER_CRITICAL(&_lock);
            Attitude a = _attitude;
            float heading = _headingDeg;
            bool trusted = _headingTrusted;
            portEXIT_CRITICAL(&_lock);
            _nmea.setSolution(solveTilt(tilt, a, trusted, heading, millis()), tilt);
        }
        _nmea.feed(b);
    }

  private:
    static void nmeaEmitThunk(void *ctx, const uint8_t *data, size_t length)
    {
        ImuService *self = (ImuService *)ctx;
        if (self->_sink)
            self->_sink(data, length);
    }

    static void taskEntry(void *ctx)
    {
        ((ImuService *)ctx)->run();
    }

    void store(const Attitude &raw)
    {
        Attitude a = mounting.apply(raw);
        a.timestampMs = millis(); // Local time for staleness checks
        portENTER_CRITICAL(&_lock);
        _attitude = a;
        portEXIT_CRITICAL(&_lock);
    }

    void run()
    {
        uint32_t lastSampleMs = millis();
        while (true)
        {
            if (_cfg.type == ImuType::St6Axis)
            {
                InertialSample s;
                if (_st.read(s))
                {
                    // ST z axis points up for a board lying component-side up; NED wants z down
                    s.accelG[1] = -s.accelG[1];
                    s.accelG[2] = -s.accelG[2];
                    s.gyroDps[1] = -s.gyroDps[1];
                    s.gyroDps[2] = -s.gyroDps[2];
                    float dt = (s.timestampMs - lastSampleMs) / 1000.0f;
                    lastSampleMs = s.timestampMs;
                    accelCal.apply(s.accelG);
                    store(_filter.update(s, dt));
                    _stSamples++;
                }
                vTaskDelay(pdMS_TO_TICKS(10));
                continue;
            }

            while (_serial.available())
            {
                uint8_t b = _serial.read();
                if (_cfg.type == ImuType::Hipnuc && _hipnuc.feed(b))
                    store(_hipnuc.attitude());
                else if (_cfg.type == ImuType::WitMotion && _wit.feed(b))
                    store(_wit.attitude());
                else if (_cfg.type == ImuType::Bno08xRvc && _rvc.feed(b))
                    store(_rvc.attitude());
            }
            vTaskDelay(pdMS_TO_TICKS(5));
        }
    }

    // Switch a WitMotion module from its 9600 baud default to the configured baud at 100 Hz output.
    // Not saved to the module: it returns to its own defaults at power-up.
    void configureWitMotion()
    {
        uint8_t cmd[5];
        _serial.begin(9600, SERIAL_8N1, _cfg.uartRx, _cfg.uartTx);
        WitMotionParser::buildWrite(WitMotionParser::regKey, WitMotionParser::unlockKey, cmd);
        _serial.write(cmd, 5);
        delay(50);
        WitMotionParser::buildWrite(WitMotionParser::regRate, 0x09, cmd); // 100 Hz
        _serial.write(cmd, 5);
        delay(50);
        if (_cfg.uartBaud == 115200)
        {
            WitMotionParser::buildWrite(WitMotionParser::regBaud, 6, cmd);
            _serial.write(cmd, 5);
            delay(50);
        }
        _serial.flush();
        _serial.end();
    }

  public:
    AccelCalibration accelCal; // ST path only; vendor AHRS modules calibrate internally

  private:
    ImuServiceConfig _cfg;
    HardwareSerial _serial;
    HipnucParser _hipnuc;
    WitMotionParser _wit;
    Bno08xRvcParser _rvc;
    St6AxisImu _st;
    TiltFilter _filter;
    NmeaTiltStream _nmea;
    void (*_sink)(const uint8_t *, size_t) = nullptr;
    Attitude _attitude;
    float _headingDeg = 0;
    bool _headingTrusted = false;
    portMUX_TYPE _lock = portMUX_INITIALIZER_UNLOCKED;
    TaskHandle_t _task = nullptr;
    bool _online = false;
    uint32_t _stSamples = 0;
};

} // namespace imu

#endif // ARDUINO
