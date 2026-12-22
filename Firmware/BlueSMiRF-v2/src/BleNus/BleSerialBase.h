/*
  BleSerialBase - stack-independent part of the esp32bt-bridge BLE serial port (Nordic UART Service).

  Owns everything a byte-perfect bridge needs regardless of the Bluetooth host stack:
    * RX and TX stream buffers (sizes set at begin(), PSRAM when present)
    * write() with backpressure: waits up to writeTimeoutMs for TX space, returns the bytes accepted, never reports
      bytes as written that were not queued (no silent drops while a central is subscribed)
    * one TX task that sends MTU - 3 byte notifications and retries whatever the stack refuses
    * connection state, MTU, peer address, connect/disconnect callback and the link statistics ATI prints

  The two stack adapters only create the service, advertise, report link events and send one notification:
    BleNusSerial     Bluedroid (core BLE library). Default; required next to Classic SPP.
    BleNimbleSerial  NimBLE (h2zero NimBLE-Arduino). Optional, BLE-only operation.

  Design notes and the reasons for each choice: docs/BLUETOOTH.md.
  License: MIT. The buffering design started from ESP32_BleSerial v3.0.1 BleBufferedSerial (Avinab Malla, MIT).
*/

#pragma once

#include <Arduino.h>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/stream_buffer.h>

// Nordic UART Service
#define BLE_NUS_SERVICE_UUID "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
#define BLE_NUS_RX_UUID "6e400002-b5a3-f393-e0a9-e50e24dcca9e" // central -> bridge: Write, Write Without Response
#define BLE_NUS_TX_UUID "6e400003-b5a3-f393-e0a9-e50e24dcca9e" // bridge -> central: Notify

// Called from the Bluetooth host task. Keep it short (set flags only).
typedef void (*BleNusConnectCallback)(bool connected);

class BleSerialBase : public Stream
{
  public:
    static const uint16_t DEFAULT_ATT_MTU = 23;   // Before any MTU exchange
    static const uint16_t LOCAL_MAX_MTU = 517;    // Largest ATT MTU; the central picks the final value
    static const size_t MAX_NOTIFY_PAYLOAD = 512; // ESP_GATT_MAX_ATTR_LEN / BLE_ATT_ATTR_MAX_LEN

    // Connection parameters requested after connect. Inside Apple's Accessory Design Guidelines (R32 Update 2,
    // section 57.6: interval min >= 15 ms and a multiple of 15 ms, max >= min + 15 ms, latency <= 30, supervision
    // timeout 6-18 s) so iOS accepts them; Android accepts them as well.
    static const uint16_t CONN_INTERVAL_MIN = 12;    // 12 * 1.25 ms = 15 ms
    static const uint16_t CONN_INTERVAL_MAX = 24;    // 24 * 1.25 ms = 30 ms
    static const uint16_t CONN_LATENCY = 0;
    static const uint16_t SUPERVISION_TIMEOUT = 600; // 600 * 10 ms = 6 s
    static const uint16_t DATA_LENGTH = 251;         // LE Data Length Extension maximum

    virtual ~BleSerialBase()
    {
    }

    // Start the BLE stack (if not already running), the NUS service and advertising.
    // rxBufferSize: bytes buffered from the central. txBufferSize: bytes buffered toward the central.
    bool begin(const char *deviceName, size_t rxBufferSize = 4096, size_t txBufferSize = 8192);

    // Stop advertising, drop the client and stop the TX task. The host stack stays up; a full radio mode change
    // needs a restart (same rule as RTK Everywhere).
    void end();

    // Change the GAP device name and restart advertising so scanners see it.
    virtual bool setName(const char *deviceName) = 0;

    // "Bluedroid" or "NimBLE"
    virtual const char *stackName() const = 0;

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
    size_t txBuffered(); // Bytes waiting to be sent
    size_t txFree();     // Free space in the TX buffer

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

    // Statistics since begin() (read by ATI; plain counters, approximate across tasks)
    uint32_t bytesSent = 0;
    uint32_t bytesReceived = 0;
    uint32_t rxOverrunBytes = 0;   // Bytes from the central dropped because the RX buffer was full
    uint32_t txDroppedBytes = 0;   // Bytes dropped because no central had subscribed and the buffer was full
    uint32_t notifyRetries = 0;    // Notifications the stack refused with an error and that were retried
    uint32_t flowControlWaits = 0; // Times the stack had no buffer/credit for the next notification (normal pacing)
    uint32_t connectCount = 0;

  protected:
    BleSerialBase()
    {
    }

    enum SendResult
    {
        SEND_OK = 0, // Queued by the stack
        SEND_BUSY,   // No buffer or credit right now (flow control): retry after a tick
        SEND_ERROR,  // Refused for another reason: retry after a short delay
    };

    // ---- Stack adapter hooks ----
    virtual bool stackBegin(const char *deviceName) = 0; // Init the stack, create the NUS service, start advertising
    virtual void stackEnd() = 0;                         // Stop advertising (stack stays up)
    virtual bool stackSubscribed() = 0;                  // Central enabled notifications on TX
    virtual bool stackDisconnect() = 0;                  // Request a disconnect of the current central
    virtual SendResult stackSendNotification(const uint8_t *data, size_t length) = 0;

    // ---- Called by the adapters from stack callbacks ----
    void linkConnected(const uint8_t peer[6]);
    void linkDisconnected();
    void linkMtu(uint16_t mtu);
    void linkReceived(const uint8_t *data, size_t length);

    volatile bool _started = false;

  private:
    BleSerialBase(const BleSerialBase &) = delete;
    void operator=(const BleSerialBase &) = delete;

    static void txTaskEntry(void *arg);
    void txTask();
    StreamBufferHandle_t createStream(size_t size, uint8_t **storage, StaticStreamBuffer_t *control);

    StreamBufferHandle_t _rxStream = nullptr;
    StreamBufferHandle_t _txStream = nullptr;
    uint8_t *_rxStorage = nullptr;
    uint8_t *_txStorage = nullptr;
    StaticStreamBuffer_t _rxControl;
    StaticStreamBuffer_t _txControl;
    SemaphoreHandle_t _writeMutex = nullptr;
    TaskHandle_t _txTaskHandle = nullptr;

    BleNusConnectCallback _connectCallback = nullptr;

    volatile bool _taskRunning = false;
    volatile bool _connected = false;
    volatile bool _resetTx = false;
    volatile uint16_t _mtu = DEFAULT_ATT_MTU;
    uint8_t _peer[6] = {0};
    int _peekByte = -1;
    uint32_t _writeTimeoutMs = 250;
};
