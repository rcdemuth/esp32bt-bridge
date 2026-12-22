/*
  BleNusSerial - Nordic UART Service (NUS) compatible BLE serial port for the ESP32 Arduino core 3.x (Bluedroid).

  Part of esp32bt-bridge. Modelled on ESP32_BleSerial v3.0.1 BleBufferedSerial (Avinab Malla, MIT), the BLE serial
  class used by SparkFun RTK Everywhere v3.5, with the changes a byte-perfect serial bridge needs:

  * Backpressure instead of packet drops. write() blocks (up to writeTimeoutMs) until the TX buffer has room and
    returns the number of bytes accepted. BleBufferedSerial queues 10 packets and drops further packets with
    "BLE queue full, dropping packet".
  * Works at the default ATT MTU of 23. BleBufferedSerial::write() returns 0 (sends nothing) until the peer has
    negotiated an MTU of at least 50, so centrals that never send an MTU request receive no data.
  * Packets are paced by the controller's free buffer count (esp_ble_get_cur_sendable_packets_num) and by GATT
    congestion events, as in the ESP-IDF throughput example, instead of a fixed 20 ms delay per notification.
  * TX and RX buffer sizes are set at begin() (BleBufferedSerial: 4 KB RX, one packet of TX) and live in PSRAM when
    the board has it.
  * Local MTU set to 517 so the negotiated MTU is whatever the central asks for, and connection parameters, data
    length (251 bytes) and, on Bluetooth 5 chips, the 2M PHY are requested after connect.
  * A working disconnect(), connect/disconnect callback, link statistics, and no GPIO/LED handling.

  The service is the Nordic UART Service:
    Service 6E400001-B5A3-F393-E0A9-E50E24DCCA9E
    RX      6E400002-...  (central -> bridge)  Write, Write Without Response
    TX      6E400003-...  (bridge -> central)  Notify
  Apps that speak NUS (nRF Connect, nRF Toolbox UART, Serial Bluetooth Terminal, SW Maps, Bluefruit Connect,
  LightBlue, ...) work without configuration.

  One instance per firmware. Bluedroid is shared with Classic Bluetooth (BluetoothSerial), so SPP and BLE can run at
  the same time on the original ESP32. end() stops the service but does not shut Bluedroid down; a full radio mode
  change needs a restart (same rule as RTK Everywhere).

  License: MIT (same as ESP32_BleSerial and the BlueSMiRF firmware).
*/

#pragma once

#include "sdkconfig.h"

#if defined(CONFIG_BT_ENABLED) && defined(CONFIG_BLUEDROID_ENABLED)

#include <Arduino.h>
#include <BLE2902.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/stream_buffer.h>

#define BLE_NUS_SERVICE_UUID "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
#define BLE_NUS_RX_UUID "6e400002-b5a3-f393-e0a9-e50e24dcca9e"
#define BLE_NUS_TX_UUID "6e400003-b5a3-f393-e0a9-e50e24dcca9e"

// Called from the Bluetooth host task. Keep it short (set flags only).
typedef void (*BleNusConnectCallback)(bool connected);

class BleNusSerial : public Stream, public BLEServerCallbacks, public BLECharacteristicCallbacks
{
  public:
    static const uint16_t DEFAULT_ATT_MTU = 23;  // Before any MTU exchange
    static const uint16_t LOCAL_MAX_MTU = 517;   // ESP_GATT_MAX_MTU_SIZE
    static const size_t MAX_NOTIFY_PAYLOAD = 512; // ESP_GATT_MAX_ATTR_LEN

    BleNusSerial();

    // Start the BLE stack (if not already running), the NUS service and advertising.
    // rxBufferSize: bytes buffered from the central. txBufferSize: bytes buffered toward the central.
    bool begin(const char *deviceName, size_t rxBufferSize = 4096, size_t txBufferSize = 8192);

    // Stop advertising, drop the client and stop the TX task. Bluedroid stays up (see header comment).
    void end();

    // Change the GAP device name and restart advertising so scanners see it.
    bool setName(const char *deviceName);

    bool isStarted() const
    {
        return _started;
    }
    bool connected() const; // A central is connected
    bool subscribed();      // The central enabled notifications on the TX characteristic
    bool disconnect();      // Drop the connected central. Returns true if a disconnect was requested.
    uint16_t mtu() const
    {
        return _mtu;
    }
    size_t payloadSize() const; // Bytes per notification = MTU - 3, capped at 512
    void getPeerAddress(uint8_t address[6]) const;

    void setConnectCallback(BleNusConnectCallback callback)
    {
        _connectCallback = callback;
    }
    // Longest time write() waits for TX buffer space while a subscribed central is connected
    void setWriteTimeout(uint32_t ms)
    {
        _writeTimeoutMs = ms;
    }
    size_t txBuffered();   // Bytes waiting to be sent
    size_t txFree();       // Free space in the TX buffer

    // Stream / Print
    int available() override;
    int peek() override;
    int read() override;
    size_t readBytes(uint8_t *buffer, size_t length) override;
    size_t readBytes(char *buffer, size_t length) override
    {
        return readBytes((uint8_t *)buffer, length);
    }
    size_t write(uint8_t value) override;
    size_t write(const uint8_t *buffer, size_t size) override;
    // As write(), but waits at most timeoutMs for buffer space (0 = take what fits now)
    size_t write(const uint8_t *buffer, size_t size, uint32_t timeoutMs);
    void flush() override; // Wait (max 1 s) until the TX buffer is empty or the link drops

    // Statistics since begin()
    uint32_t bytesSent = 0;
    uint32_t bytesReceived = 0;
    uint32_t rxOverrunBytes = 0; // Bytes from the central dropped because the RX buffer was full
    uint32_t txDroppedBytes = 0; // Bytes dropped because no central had subscribed and the buffer was full
    uint32_t notifyRetries = 0;  // Notifications the stack refused and that were retried
    uint32_t connectCount = 0;

    // BLEServerCallbacks
    void onConnect(BLEServer *server, esp_ble_gatts_cb_param_t *param) override;
    void onDisconnect(BLEServer *server, esp_ble_gatts_cb_param_t *param) override;
    void onMtuChanged(BLEServer *server, esp_ble_gatts_cb_param_t *param) override;

    // BLECharacteristicCallbacks
    void onWrite(BLECharacteristic *characteristic, esp_ble_gatts_cb_param_t *param) override;

  private:
    BleNusSerial(const BleNusSerial &) = delete;
    void operator=(const BleNusSerial &) = delete;

    static void gattsEventHandler(esp_gatts_cb_event_t event, esp_gatt_if_t gattsIf, esp_ble_gatts_cb_param_t *param);
    static void txTaskEntry(void *arg);
    void txTask();
    StreamBufferHandle_t createStream(size_t size, uint8_t **storage, StaticStreamBuffer_t *control);
    void startAdvertising();

    static BleNusSerial *_instance;

    BLEServer *_server = nullptr;
    BLEService *_service = nullptr;
    BLECharacteristic *_rxCharacteristic = nullptr;
    BLECharacteristic *_txCharacteristic = nullptr;
    BLE2902 *_txCccd = nullptr;

    StreamBufferHandle_t _rxStream = nullptr;
    StreamBufferHandle_t _txStream = nullptr;
    uint8_t *_rxStorage = nullptr;
    uint8_t *_txStorage = nullptr;
    StaticStreamBuffer_t _rxControl;
    StaticStreamBuffer_t _txControl;
    SemaphoreHandle_t _writeMutex = nullptr;
    SemaphoreHandle_t _advertisingMutex = nullptr; // BLEAdvertising::start() is not reentrant
    TaskHandle_t _txTaskHandle = nullptr;

    BleNusConnectCallback _connectCallback = nullptr;

    volatile bool _started = false;
    volatile bool _taskRunning = false;
    volatile bool _connected = false;
    volatile bool _congested = false;
    volatile bool _resetTx = false;
    volatile uint16_t _connId = 0;
    volatile uint16_t _mtu = DEFAULT_ATT_MTU;
    volatile esp_gatt_if_t _gattsIf = ESP_GATT_IF_NONE;
    uint8_t _peer[6] = {0};
    int _peekByte = -1;
    uint32_t _writeTimeoutMs = 250;
};

#endif // CONFIG_BT_ENABLED && CONFIG_BLUEDROID_ENABLED
