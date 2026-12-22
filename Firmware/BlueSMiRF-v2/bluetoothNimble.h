/*
  BLE on NimBLE for BLE-only mode: thin adapter over "BLE Serial - NUS" by Urs Utzinger
  (https://github.com/uutzinger/Arduino_BLESerial, MIT) on h2zero NimBLE-Arduino (Apache-2.0).

  Used when the image contains NimBLE (BRIDGE_BLE_STACKS 2 or 3) and the unit runs BLE only:
    * bluesmirf-v2 image (both stacks): AT-BluetoothType=1 and AT-BleStack=1, applied at boot
    * <board>-nimble images (NimBLE only)
  SPP and SPP+BLE always use Bluedroid (NimBLE cannot run next to Classic Bluetooth).

  The library provides the Nordic UART Service (same UUIDs as the Bluedroid transport), MTU-sized notifications with
  its own congestion handling, a bounded blocking write(), RX/TX buffers, disconnectClient() and statistics. This
  header has no NimBLE includes: NimBLE's and Bluedroid's headers cannot be used in the same source file, so the
  library is only included by bluetoothNimble.cpp.
*/

#pragma once

#include "bluetoothInterface.h"

class BTNimbleSerial : public BTBleInterface
{
  public:
    bool begin(const char *deviceName, bool isMaster, bool disableBLE, uint16_t rxQueueSize, uint16_t txQueueSize);
    void end();
    bool setName(const char *deviceName);
    bool connected();
    bool disconnect();
    void setTimeout(unsigned long timeout);
    int available();
    size_t readBytes(uint8_t *buffer, size_t bufferSize);
    int read();
    size_t write(const uint8_t *buffer, size_t size);
    size_t write(uint8_t value);
    void flush();

    const char *stackName();
    const char *libraryName();
    void setLinkCallback(BleLinkCallback callback);
    bool readyForData();
    void printStatus();

  private:
    void *_ble = nullptr; // BLESerial (opaque here, see bluetoothNimble.cpp)
};
