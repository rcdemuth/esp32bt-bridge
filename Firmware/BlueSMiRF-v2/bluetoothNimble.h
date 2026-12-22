/*
  BLE on NimBLE for BLE-only mode: glue between the bridge and NimBLE-Arduino's own NimBLEStreamServer
  (h2zero NimBLE-Arduino 2.6.1, Apache-2.0, https://github.com/h2zero/NimBLE-Arduino; NimBLEStream.h/.cpp).

  Used when the image contains NimBLE (BRIDGE_BLE_STACKS 2 or 3) and the unit runs BLE only:
    * bluesmirf-v2 image (both stacks): AT-BluetoothType=1 and AT-BleStack=1, applied at boot
    * <board>-nimble images (NimBLE only)
  SPP and SPP+BLE always use Bluedroid (NimBLE cannot run next to Classic Bluetooth).

  The glue builds the standard Nordic UART Service with NimBLE-Arduino calls (service 6E400001, RX 6E400002 write and
  write-without-response, TX 6E400003 notify) and attaches one NimBLEStreamServer to each characteristic: a
  receive-only stream on RX and a send-only stream on TX. Buffering, MTU-sized notifications and retry when the stack
  is out of buffers are the library's. Sizes and the RX overflow policy: docs/BLUETOOTH.md.

  This header has no NimBLE includes: NimBLE's and Bluedroid's headers cannot be used in the same source file, so the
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
    unsigned long _timeout = 250; // flush() wait, ms (AT-BluetoothTimeout through setTimeout)
};
