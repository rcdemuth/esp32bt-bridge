/*
  Byte-stream interface the bridge uses for every Bluetooth transport (pattern from SparkFun RTK Everywhere v3.5
  bluetoothSelect.h). No Bluetooth headers here, so the NimBLE glue (bluetoothNimble.cpp) can implement it without
  pulling Bluedroid headers into the same file (the two stacks' headers cannot be combined in one source file).
*/

#pragma once

#include <Arduino.h>

class BTSerialInterface
{
  public:
    virtual ~BTSerialInterface()
    {
    }

    // localName, isMaster (SPP only), disableBLE (SPP only), rxQueueSize, txQueueSize (SPP only)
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

typedef void (*BleLinkCallback)(bool connected);

// Nordic UART Service, same UUIDs as RTK Everywhere (BLE_SERVICE_UUID / BLE_RX_UUID / BLE_TX_UUID), used by both BLE
// transports. RX: the phone writes (phone -> bridge UART). TX: the bridge notifies (bridge UART -> phone).
#define BLE_NUS_SERVICE_UUID "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
#define BLE_NUS_RX_UUID "6e400002-b5a3-f393-e0a9-e50e24dcca9e"
#define BLE_NUS_TX_UUID "6e400003-b5a3-f393-e0a9-e50e24dcca9e"

// BLE transports add what ATI and the link state machine need. Each is a thin adapter over a library:
//   BTLESerial     Bluedroid, ESP32_BleSerial BleBufferedSerial (bluetoothSelect.h)
//   BTNimbleSerial NimBLE, NimBLE-Arduino 2.6.1 NimBLEStreamServer (bluetoothNimble.h)
class BTBleInterface : public BTSerialInterface
{
  public:
    virtual const char *stackName() = 0;            // "Bluedroid" / "NimBLE"
    virtual const char *libraryName() = 0;          // Library and version providing the BLE serial service
    virtual void setLinkCallback(BleLinkCallback callback) = 0; // Called from the Bluetooth task
    virtual bool readyForData() = 0;                // A client can receive data now (connected + subscribed)
    virtual void printStatus() = 0;                 // One or two ATI lines (systemPrintf)
};
