/*
  Bluetooth transports for esp32bt-bridge.

  BTSerialInterface is the common byte-stream API used by Bluetooth.ino and the bridge tasks. Two transports:
    BTClassicSerial  Classic Bluetooth SPP. Local copy of the BluetoothSerial library from SparkFun RTK Everywhere
                     v3.5 (runtime RX/TX queue sizes, PSRAM queues, ACL tracking) plus the BlueSMiRF connect
                     timeouts. Original ESP32 only.
    BTLESerial       BLE Nordic UART Service (src/BleNus/BleNusSerial). Every chip.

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

#include "src/BleNus/BleNusSerial.h"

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

// BLE Nordic UART Service. LEDs stay with the firmware (no led_pin, unlike ESP32_BleSerial which defaults to GPIO13,
// the BlueSMiRF CONNECT LED).
class BTLESerial : public BTSerialInterface, public BleNusSerial
{
  public:
    bool begin(const char *deviceName, bool isMaster, bool disableBLE, uint16_t rxQueueSize, uint16_t txQueueSize)
    {
        return BleNusSerial::begin(deviceName, rxQueueSize, txQueueSize);
    }

    void end()
    {
        BleNusSerial::end();
    }

    bool setName(const char *deviceName)
    {
        return BleNusSerial::setName(deviceName);
    }

    bool connected()
    {
        return BleNusSerial::connected();
    }

    bool disconnect()
    {
        return BleNusSerial::disconnect();
    }

    void setTimeout(unsigned long timeout)
    {
        BleNusSerial::setTimeout(timeout);
    }

    int available()
    {
        return BleNusSerial::available();
    }

    size_t readBytes(uint8_t *buffer, size_t bufferSize)
    {
        return BleNusSerial::readBytes(buffer, bufferSize);
    }

    int read()
    {
        return BleNusSerial::read();
    }

    size_t write(const uint8_t *buffer, size_t size)
    {
        return BleNusSerial::write(buffer, size);
    }

    size_t write(uint8_t value)
    {
        return BleNusSerial::write(value);
    }

    void flush()
    {
        BleNusSerial::flush();
    }
};

#endif // COMPILE_BT
