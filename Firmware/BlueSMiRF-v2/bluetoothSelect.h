/*
  Bluetooth transports for esp32bt-bridge (pattern from SparkFun RTK Everywhere v3.5 bluetoothSelect.h).

  BTSerialInterface (bluetoothInterface.h) is the byte-stream API used by Bluetooth.ino and the bridge tasks.
    BTClassicSerial  Classic Bluetooth SPP. Local copy of the BluetoothSerial library from RTK Everywhere v3.5
                     (runtime RX/TX queue sizes, PSRAM queues, ACL tracking) plus the BlueSMiRF connect timeouts.
                     Original ESP32 only.
    BTLESerial       BLE Nordic UART Service on Bluedroid: ESP32_BleSerial 3.0.1 BleBufferedSerial, used as
                     RTK Everywhere v3.5 uses it. Default BLE transport; the only one next to SPP.
    BTNimbleSerial   BLE Nordic UART Service on NimBLE: NimBLE-Arduino 2.6.1's own NimBLEStreamServer, one stream
                     per NUS characteristic. Optional, BLE-only mode, see bluetoothNimble.h.

  BLE comes from maintained libraries used as normal dependencies; this file only adapts them to the interface.
  SPP and BLE can run at once on Bluedroid (BLUETOOTH_RADIO_SPP_AND_BLE), as in RTK Everywhere.
*/

#pragma once

#ifdef COMPILE_BT

#include "bluetoothInterface.h"

#if BRIDGE_HAS_CLASSIC_BT
// We use a local copy of the BluetoothSerial library so that we can:
//* Adjust the TX and RX queue sizes at runtime (and place them in PSRAM)
//* Adjust the connection and scan timeouts
// See issues: https://github.com/sparkfun/SparkFun_RTK_Firmware/issues/23 and /469
#include "src/BluetoothSerial/BluetoothSerial.h"
#endif

extern void systemPrintln(const char *value);
extern void systemPrintf(const char *format, ...);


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

#if BRIDGE_HAS_BLUEDROID

#include <BleBufferedSerial.h> // ESP32_BleSerial by Avinab Malla, 3.0.1 (http://librarymanager/All#ESP32_BleSerial)
#include <BleSerialServer.h>
#include <esp_gap_ble_api.h>

// BLE on Bluedroid: ESP32_BleSerial's BleBufferedSerial with the library's default queue (10 packets), TX timeout
// (200 ms) and notify delay (20 ms), as RTK Everywhere v3.5. Known limits and why they are fine for GNSS rates:
// docs/BLUETOOTH.md.
class BTLESerial : public BTBleInterface, public BleBufferedSerial
{
  public:
    bool begin(const char *deviceName, bool isMaster, bool disableBLE, uint16_t rxQueueSize, uint16_t txQueueSize)
    {
        // name, service_uuid, rx_uuid, tx_uuid, led_pin. led_pin -1: the library must not drive GPIO13, the
        // BlueSMiRF CONNECT LED (RTK Everywhere passes -1 since v2.1).
        BleBufferedSerial::begin(deviceName, BLE_NUS_SERVICE_UUID, BLE_NUS_RX_UUID, BLE_NUS_TX_UUID, -1);
        return BleBufferedSerial::isStarted();
    }

    void end()
    {
        BleBufferedSerial::end();
    }

    // The GAP name; advertising restarts so scanners see it (Arduino BLE API)
    bool setName(const char *deviceName)
    {
        if (esp_ble_gap_set_device_name(deviceName) != ESP_OK)
            return false;
        if (!connected())
        {
            BLEDevice::stopAdvertising();
            BLEDevice::startAdvertising();
        }
        return true;
    }

    bool connected()
    {
        return BleBufferedSerial::connected();
    }

    // ATH: the library has no disconnect call. Its public BleSerialServer singleton holds the Arduino BLEServer.
    bool disconnect()
    {
        BLEServer *server = BleSerialServer::getInstance().Server;
        if ((server == nullptr) || (server->getConnectedCount() == 0))
            return false;
        server->disconnect(server->getConnId());
        return true;
    }

    void setTimeout(unsigned long timeout)
    {
        BleBufferedSerial::setTimeout(timeout);
    }

    int available()
    {
        return BleBufferedSerial::available();
    }

    size_t readBytes(uint8_t *buffer, size_t bufferSize)
    {
        return BleBufferedSerial::readBytes(buffer, bufferSize);
    }

    int read()
    {
        return BleBufferedSerial::read();
    }

    // The bridge hands over 512-byte frames. Pass them on one packet at a time and stop once the link-down callback
    // has run: the library caches its packet size and resets it only in its disconnect handler, so a size read while
    // a client leaves can stick to the next connection (docs/BLUETOOTH.md, BleBufferedSerial limits). This only
    // narrows that window; the cache is private to the library.
    size_t write(const uint8_t *buffer, size_t size)
    {
        size_t done = 0;
        while ((done < size) && _linkUp)
        {
            size_t packet = maxBleTransferSize(); // Below MIN_MTU the library takes nothing and returns 0
            size_t written = BleBufferedSerial::write(&buffer[done], min(packet, size - done));
            if (written == 0)
                break;
            done += written;
        }
        return done;
    }

    size_t write(uint8_t value)
    {
        return BleBufferedSerial::write(value);
    }

    void flush()
    {
        BleBufferedSerial::flush();
    }

    const char *stackName()
    {
        return "Bluedroid";
    }

    const char *libraryName()
    {
        return "ESP32_BleSerial 3.0.1 BleBufferedSerial";
    }

    void setLinkCallback(BleLinkCallback callback)
    {
        _bridgeCallback = callback;
        BleBufferedSerial::setConnectCallback(onLink);
    }

    // The library does not report subscriptions; it sends once the peer MTU is 55 or more (MTU - 5 >= 50)
    bool readyForData()
    {
        return connected();
    }

    void printStatus()
    {
        // The library exposes connection state and its packet size (peer MTU - 5, only meaningful while connected)
        if (connected())
            systemPrintf("  BLE (%s, %s): connected, packet size %d bytes%s\r\n", stackName(), libraryName(),
                         maxBleTransferSize(),
                         (maxBleTransferSize() < MIN_MTU) ? " (no data until the phone negotiates an MTU of 55 or more)" : "");
        else
            systemPrintf("  BLE (%s, %s): not connected\r\n", stackName(), libraryName());
    }

  private:
    // Link state from the library's connect callback (Bluedroid task), then the bridge's own callback
    static void onLink(bool connected)
    {
        _linkUp = connected;
        if (_bridgeCallback != nullptr)
            _bridgeCallback(connected);
    }
    static inline volatile bool _linkUp = false;
    static inline BleLinkCallback _bridgeCallback = nullptr;
};

#endif // BRIDGE_HAS_BLUEDROID

#if BRIDGE_HAS_NIMBLE
#include "bluetoothNimble.h" // BTNimbleSerial
#endif

#endif // COMPILE_BT
