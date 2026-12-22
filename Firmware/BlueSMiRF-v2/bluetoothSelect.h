/*
  Bluetooth transports for esp32bt-bridge.

  BTSerialInterface is the common byte-stream API used by Bluetooth.ino and the bridge tasks. Two transports:
    BTClassicSerial  Classic Bluetooth SPP. Local copy of the BluetoothSerial library from SparkFun RTK Everywhere
                     v3.5 (runtime RX/TX queue sizes, PSRAM queues, ACL tracking) plus the BlueSMiRF connect
                     timeouts. Original ESP32 only.
    BTLESerial       BLE Nordic UART Service on Bluedroid (src/BleNus/BleNusSerial) or NimBLE
                     (src/BleNus/BleNimbleSerial). Every chip.

  Both can run at once (BLUETOOTH_RADIO_SPP_AND_BLE), as in RTK Everywhere. Pairing/discovery calls that only exist
  for SPP (connect as master, discoverAsync) are called on BTClassicSerial directly.
*/

#pragma once

#ifdef COMPILE_BT

#if BRIDGE_HAS_CLASSIC_BT
// We use a local copy of the BluetoothSerial library so that we can:
//* Adjust the TX and RX queue sizes at runtime (and place them in PSRAM)
//* Adjust the connection and scan timeouts
// See issues: https://github.com/sparkfun/SparkFun_RTK_Firmware/issues/23 and /469
#include "src/BluetoothSerial/BluetoothSerial.h"
#endif

#include "src/BleNus/BleNusSerial.h"    // Bluedroid (not in NimBLE-only images)
#include "src/BleNus/BleNimbleSerial.h" // NimBLE (only in images built with it)

extern void systemPrintln(const char *value);

class BTSerialInterface
{
  public:
    virtual ~BTSerialInterface()
    {
    }

    // localName, isMaster (SPP only), disableBLE (SPP only), rxQueueSize, txQueueSize
    virtual bool begin(const char *deviceName, bool isMaster, bool disableBLE, uint16_t rxQueueSize,
                       uint16_t txQueueSize) = 0;
    virtual void end() = 0;
    virtual bool setName(const char *deviceName) = 0;

    virtual bool connected() = 0;
    virtual bool disconnect() = 0;

    virtual void setTimeout(unsigned long timeout) = 0;

    virtual int available() = 0;
    virtual size_t readBytes(uint8_t *buffer, size_t bufferSize) = 0;
    virtual int read() = 0;

    virtual size_t write(const uint8_t *buffer, size_t size) = 0;
    virtual size_t write(uint8_t value) = 0;
    virtual void flush() = 0;
};

#if BRIDGE_HAS_CLASSIC_BT

#include <esp_bt_device.h>

class BTClassicSerial : public BTSerialInterface, public BluetoothSerial
{
    // Everything is already implemented in BluetoothSerial since the code was
    // originally written using that class
  public:
    bool begin(const char *deviceName, bool isMaster, bool disableBLE, uint16_t rxQueueSize, uint16_t txQueueSize)
    {
        _running = BluetoothSerial::begin(String(deviceName), isMaster, disableBLE, rxQueueSize, txQueueSize);
        return _running;
    }

    void end()
    {
        _running = false; // Before end(): end() deletes the event group connected() waits on
        BluetoothSerial::end();
    }

    // True between a successful begin() and end(). (SPP_RUNNING is set later, asynchronously, so it cannot be
    // used to decide whether the stack needs a begin().)
    bool isRunning()
    {
        return _running;
    }

    // Rename without restarting the stack (a second begin() would re-run SPP init and start a second server)
    bool setName(const char *deviceName)
    {
        return (esp_bt_dev_set_device_name(deviceName) == ESP_OK);
    }

    // Returns true if an SPP connection is open
    bool connected()
    {
        return _running && BluetoothSerial::connected(0);
    }

    bool disconnect()
    {
        return _running && BluetoothSerial::disconnect();
    }

    void setTimeout(unsigned long timeout)
    {
        BluetoothSerial::setTimeout((int)timeout);
    }

    int available()
    {
        return BluetoothSerial::available();
    }

    size_t readBytes(uint8_t *buffer, size_t bufferSize)
    {
        return BluetoothSerial::readBytes(buffer, bufferSize);
    }

    int read()
    {
        return BluetoothSerial::read();
    }

    size_t write(const uint8_t *buffer, size_t size)
    {
        return BluetoothSerial::write(buffer, size);
    }

    size_t write(uint8_t value)
    {
        return BluetoothSerial::write(value);
    }

    void flush()
    {
        BluetoothSerial::flush();
    }

  private:
    volatile bool _running = false;
};

#endif // BRIDGE_HAS_CLASSIC_BT

// BLE Nordic UART Service on the stack chosen at boot (Bluedroid or NimBLE, see src/BridgeCore/BleStackConfig.h).
// Both implementations share BleSerialBase (buffers, backpressure, TX task, stats), so behaviour is the same.
// LEDs stay with the firmware (no led_pin, unlike ESP32_BleSerial which defaults to GPIO13, the BlueSMiRF CONNECT
// LED).
class BTLESerial : public BTSerialInterface
{
  public:
    // stack: BLE_STACK_BLUEDROID or BLE_STACK_NIMBLE. A stack missing from this image falls back to the other.
    explicit BTLESerial(uint8_t stack)
    {
#if defined(BLE_NUS_NIMBLE_AVAILABLE)
        if ((stack == BLE_STACK_NIMBLE) || !BRIDGE_HAS_BLUEDROID)
            _impl = new BleNimbleSerial();
#endif
#if defined(BLE_NUS_BLUEDROID_AVAILABLE)
        if (_impl == nullptr)
            _impl = new BleNusSerial();
#endif
    }

    // The implementation (stack name, MTU, statistics for ATI)
    BleSerialBase *transport()
    {
        return _impl;
    }

    bool begin(const char *deviceName, bool isMaster, bool disableBLE, uint16_t rxQueueSize, uint16_t txQueueSize)
    {
        return (_impl != nullptr) && _impl->begin(deviceName, rxQueueSize, txQueueSize);
    }

    void end()
    {
        if (_impl)
            _impl->end();
    }

    bool setName(const char *deviceName)
    {
        return (_impl != nullptr) && _impl->setName(deviceName);
    }

    bool connected()
    {
        return (_impl != nullptr) && _impl->connected();
    }

    bool subscribed()
    {
        return (_impl != nullptr) && _impl->subscribed();
    }

    bool disconnect()
    {
        return (_impl != nullptr) && _impl->disconnect();
    }

    uint16_t mtu()
    {
        return _impl ? _impl->mtu() : 0;
    }

    size_t txBuffered()
    {
        return _impl ? _impl->txBuffered() : 0;
    }

    void setWriteTimeout(uint32_t ms)
    {
        if (_impl)
            _impl->setWriteTimeout(ms);
    }

    void setConnectCallback(BleNusConnectCallback callback)
    {
        if (_impl)
            _impl->setConnectCallback(callback);
    }

    void setTimeout(unsigned long timeout)
    {
        if (_impl)
            _impl->setTimeout(timeout);
    }

    int available()
    {
        return _impl ? _impl->available() : 0;
    }

    size_t readBytes(uint8_t *buffer, size_t bufferSize)
    {
        return _impl ? _impl->readBytes(buffer, bufferSize) : 0;
    }

    int read()
    {
        return _impl ? _impl->read() : -1;
    }

    size_t write(const uint8_t *buffer, size_t size)
    {
        return _impl ? _impl->write(buffer, size) : 0;
    }

    size_t write(uint8_t value)
    {
        return _impl ? _impl->write(value) : 0;
    }

    // Wait at most timeoutMs for buffer space (0 = take what fits now)
    size_t writeTimed(const uint8_t *buffer, size_t size, uint32_t timeoutMs)
    {
        return _impl ? _impl->write(buffer, size, timeoutMs) : 0;
    }

    void flush()
    {
        if (_impl)
            _impl->flush();
    }

  private:
    BleSerialBase *_impl = nullptr;
};

#endif // COMPILE_BT
