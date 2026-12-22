// BleSerialBase - see BleSerialBase.h for the design notes.

#include "BleSerialBase.h"

#include <esp_heap_caps.h>

StreamBufferHandle_t BleSerialBase::createStream(size_t size, uint8_t **storage, StaticStreamBuffer_t *control)
{
    if (*storage == nullptr)
    {
        // A stream buffer needs size + 1 bytes of storage. Prefer PSRAM for large buffers.
        if (psramFound())
            *storage = (uint8_t *)heap_caps_malloc(size + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (*storage == nullptr)
            *storage = (uint8_t *)heap_caps_malloc(size + 1, MALLOC_CAP_8BIT);
        if (*storage == nullptr)
            return nullptr;
    }
    return xStreamBufferCreateStatic(size, 1, *storage, control);
}

bool BleSerialBase::begin(const char *deviceName, size_t rxBufferSize, size_t txBufferSize)
{
    if (_started)
        return true;

    if (rxBufferSize < 256)
        rxBufferSize = 256;
    if (txBufferSize < 1024)
        txBufferSize = 1024;

    if (_rxStream == nullptr)
        _rxStream = createStream(rxBufferSize, &_rxStorage, &_rxControl);
    if (_txStream == nullptr)
        _txStream = createStream(txBufferSize, &_txStorage, &_txControl);
    if (_writeMutex == nullptr)
        _writeMutex = xSemaphoreCreateMutex();
    if ((_rxStream == nullptr) || (_txStream == nullptr) || (_writeMutex == nullptr))
    {
        log_e("BLE buffer allocation failed");
        return false;
    }

    // A previous TX task (end() then begin()) must be gone before starting another
    for (int x = 0; x < 200 && _taskRunning; x++)
        vTaskDelay(pdMS_TO_TICKS(5));

    _connected = false;
    _mtu = DEFAULT_ATT_MTU;

    if (stackBegin(deviceName) == false)
        return false;

    _started = true;

    if (_txTaskHandle == nullptr)
    {
        // Sends notifications. Priority above the bridge tasks (1) so queued data drains promptly.
        if (xTaskCreate(txTaskEntry, "bleNusTx", 4096, this, 2, &_txTaskHandle) != pdPASS)
        {
            log_e("BLE TX task create failed");
            _started = false;
            return false;
        }
    }
    return true;
}

void BleSerialBase::end()
{
    if (!_started)
        return;

    disconnect();
    stackEnd();

    _started = false; // TX task exits its loop
    for (int x = 0; x < 200 && _taskRunning; x++)
        vTaskDelay(pdMS_TO_TICKS(5));
    _txTaskHandle = nullptr;
}

bool BleSerialBase::connected() const
{
    return _started && _connected;
}

bool BleSerialBase::subscribed()
{
    return connected() && stackSubscribed();
}

bool BleSerialBase::disconnect()
{
    if (!connected())
        return false;
    return stackDisconnect();
}

size_t BleSerialBase::payloadSize() const
{
    size_t payload = (_mtu > 3) ? (_mtu - 3) : 20;
    if (payload > MAX_NOTIFY_PAYLOAD)
        payload = MAX_NOTIFY_PAYLOAD;
    return payload;
}

void BleSerialBase::getPeerAddress(uint8_t address[6]) const
{
    memcpy(address, _peer, sizeof(_peer));
}

size_t BleSerialBase::txBuffered()
{
    return _txStream ? xStreamBufferBytesAvailable(_txStream) : 0;
}

size_t BleSerialBase::txFree()
{
    return _txStream ? xStreamBufferSpacesAvailable(_txStream) : 0;
}

//----------------------------------------
// Stream
//----------------------------------------

int BleSerialBase::available()
{
    if (_rxStream == nullptr)
        return 0;
    return (int)xStreamBufferBytesAvailable(_rxStream) + ((_peekByte >= 0) ? 1 : 0);
}

int BleSerialBase::peek()
{
    if (_peekByte >= 0)
        return _peekByte;
    if (_rxStream == nullptr)
        return -1;
    uint8_t value;
    if (xStreamBufferReceive(_rxStream, &value, 1, 0) == 1)
    {
        _peekByte = value;
        return value;
    }
    return -1;
}

int BleSerialBase::read()
{
    if (_peekByte >= 0)
    {
        int value = _peekByte;
        _peekByte = -1;
        return value;
    }
    if (_rxStream == nullptr)
        return -1;
    uint8_t value;
    if (xStreamBufferReceive(_rxStream, &value, 1, 0) == 1)
        return value;
    return -1;
}

size_t BleSerialBase::readBytes(uint8_t *buffer, size_t length)
{
    if ((buffer == nullptr) || (length == 0) || (_rxStream == nullptr))
        return 0;
    size_t count = 0;
    if (_peekByte >= 0)
    {
        buffer[count++] = (uint8_t)_peekByte;
        _peekByte = -1;
    }
    if (count < length)
        count += xStreamBufferReceive(_rxStream, &buffer[count], length - count, 0);
    return count;
}

size_t BleSerialBase::write(uint8_t value)
{
    return write(&value, 1);
}

size_t BleSerialBase::write(const uint8_t *buffer, size_t size)
{
    return write(buffer, size, _writeTimeoutMs);
}

size_t BleSerialBase::write(const uint8_t *buffer, size_t size, uint32_t timeoutMs)
{
    if (!connected() || (buffer == nullptr) || (size == 0))
        return 0;

    if (xSemaphoreTake(_writeMutex, pdMS_TO_TICKS(_writeTimeoutMs)) != pdTRUE)
        return 0;

    size_t accepted;
    if (subscribed())
    {
        // Backpressure: wait for space. Returns what fit before the timeout.
        accepted = xStreamBufferSend(_txStream, buffer, size, pdMS_TO_TICKS(timeoutMs));
    }
    else
    {
        // Connected but nobody listening yet (central has not enabled notifications). Keep what fits so the
        // first bytes are delivered once it subscribes, drop the rest instead of stalling the bridge.
        accepted = xStreamBufferSend(_txStream, buffer, size, 0);
        if (accepted < size)
        {
            txDroppedBytes += size - accepted;
            accepted = size;
        }
    }

    xSemaphoreGive(_writeMutex);
    return accepted;
}

void BleSerialBase::flush()
{
    for (int x = 0; x < 1000 && subscribed() && (txBuffered() > 0); x++)
        vTaskDelay(pdMS_TO_TICKS(1));
}

//----------------------------------------
// TX task
//----------------------------------------

void BleSerialBase::txTaskEntry(void *arg)
{
    static_cast<BleSerialBase *>(arg)->txTask();
    vTaskDelete(nullptr);
}

void BleSerialBase::txTask()
{
    uint8_t *packet = (uint8_t *)malloc(MAX_NOTIFY_PAYLOAD);
    size_t packetLength = 0;
    _taskRunning = true;

    while (_started && (packet != nullptr))
    {
        if (_resetTx)
        {
            // Link dropped: data queued for the old central is discarded. Hold the write lock so no writer is
            // inside xStreamBufferSend() during the reset.
            packetLength = 0;
            if (xSemaphoreTake(_writeMutex, 0) == pdTRUE)
            {
                if (xStreamBufferReset(_txStream) == pdPASS)
                    _resetTx = false;
                xSemaphoreGive(_writeMutex);
            }
            if (_resetTx)
            {
                vTaskDelay(pdMS_TO_TICKS(5)); // A writer is still waiting for space, it times out shortly
                continue;
            }
        }

        if (!subscribed())
        {
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }

        if (packetLength == 0)
        {
            packetLength = xStreamBufferReceive(_txStream, packet, payloadSize(), pdMS_TO_TICKS(10));
            if (packetLength == 0)
                continue;
        }

        // The packet stays here until the stack takes it: nothing is dropped while the central is subscribed
        SendResult result = stackSendNotification(packet, packetLength);
        if (result == SEND_OK)
        {
            bytesSent += packetLength;
            packetLength = 0;
        }
        else if (result == SEND_BUSY)
        {
            flowControlWaits++;
            vTaskDelay(1); // Controller/host buffers full: wait for the link to drain
        }
        else
        {
            notifyRetries++;
            vTaskDelay(pdMS_TO_TICKS(5));
        }
    }

    free(packet);
    _taskRunning = false;
}

//----------------------------------------
// Link events from the adapters (Bluetooth host task context)
//----------------------------------------

void BleSerialBase::linkConnected(const uint8_t peer[6])
{
    memcpy(_peer, peer, sizeof(_peer));
    _mtu = DEFAULT_ATT_MTU;
    _connected = true;
    connectCount++;
    if (_connectCallback != nullptr)
        _connectCallback(true);
}

void BleSerialBase::linkDisconnected()
{
    _connected = false;
    _mtu = DEFAULT_ATT_MTU;
    _resetTx = true;
    if (_connectCallback != nullptr)
        _connectCallback(false);
}

void BleSerialBase::linkMtu(uint16_t mtu)
{
    if (mtu >= DEFAULT_ATT_MTU)
        _mtu = mtu;
}

void BleSerialBase::linkReceived(const uint8_t *data, size_t length)
{
    if ((_rxStream == nullptr) || (data == nullptr) || (length == 0))
        return;
    size_t stored = xStreamBufferSend(_rxStream, data, length, 0);
    bytesReceived += length;
    if (stored < length)
        rxOverrunBytes += length - stored;
}
