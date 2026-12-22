// BleNusSerial - see BleNusSerial.h for the design notes.

#include "BleNusSerial.h"

#if defined(CONFIG_BT_ENABLED) && defined(CONFIG_BLUEDROID_ENABLED)

#include <esp_gap_ble_api.h>
#include <esp_gatt_common_api.h>
#include <esp_gatts_api.h>
#include <esp_heap_caps.h>

BleNusSerial *BleNusSerial::_instance = nullptr;

// Connection parameters requested after connect. Chosen to satisfy Apple's Accessory Design Guidelines
// (R32 Update 2, section 57.6: interval min >= 15 ms and a multiple of 15 ms, max >= min + 15 ms,
// latency <= 30, supervision timeout 6-18 s) so iOS accepts them; Android accepts them as well.
static const uint16_t BLE_NUS_CONN_INTERVAL_MIN = 12;  // 12 * 1.25 ms = 15 ms
static const uint16_t BLE_NUS_CONN_INTERVAL_MAX = 24;  // 24 * 1.25 ms = 30 ms
static const uint16_t BLE_NUS_CONN_LATENCY = 0;
static const uint16_t BLE_NUS_SUPERVISION_TIMEOUT = 600; // 600 * 10 ms = 6 s
static const uint16_t BLE_NUS_DATA_LENGTH = 251;          // LE Data Length Extension maximum

BleNusSerial::BleNusSerial()
{
}

StreamBufferHandle_t BleNusSerial::createStream(size_t size, uint8_t **storage, StaticStreamBuffer_t *control)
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

bool BleNusSerial::begin(const char *deviceName, size_t rxBufferSize, size_t txBufferSize)
{
    if (_started)
        return true;

    if (_instance != nullptr && _instance != this)
    {
        log_e("Only one BleNusSerial instance is supported");
        return false;
    }
    _instance = this;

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
    if (_advertisingMutex == nullptr)
        _advertisingMutex = xSemaphoreCreateMutex();
    if ((_rxStream == nullptr) || (_txStream == nullptr) || (_writeMutex == nullptr) || (_advertisingMutex == nullptr))
    {
        log_e("BLE buffer allocation failed");
        return false;
    }

    // Starts the controller and Bluedroid if BluetoothSerial has not already done so (dual mode)
    BLEDevice::init(deviceName);

    // Answer MTU requests with the largest MTU. The central picks the final value.
    BLEDevice::setMTU(LOCAL_MAX_MTU);
    BLEDevice::setCustomGattsHandler(gattsEventHandler);

    if (_server == nullptr)
    {
        _server = BLEDevice::createServer();
        if (_server == nullptr)
        {
            log_e("BLE server create failed");
            return false;
        }
        _server->setCallbacks(this);

        _service = _server->createService(BLE_NUS_SERVICE_UUID);

        // Nordic UART Service: RX = Write + Write Without Response, TX = Notify (with CCCD)
        _rxCharacteristic = _service->createCharacteristic(
            BLE_NUS_RX_UUID, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
        _rxCharacteristic->setCallbacks(this);

        _txCharacteristic = _service->createCharacteristic(BLE_NUS_TX_UUID, BLECharacteristic::PROPERTY_NOTIFY);
        _txCccd = new BLE2902();
        _txCharacteristic->addDescriptor(_txCccd);

        _service->start();

        BLEAdvertising *advertising = BLEDevice::getAdvertising();
        advertising->addServiceUUID(BLE_NUS_SERVICE_UUID); // Once: addServiceUUID appends to a list
        advertising->setScanResponse(true); // Name goes in the scan response; the 128-bit UUID fills the advert
        advertising->setMinPreferred(BLE_NUS_CONN_INTERVAL_MIN);
        advertising->setMaxPreferred(BLE_NUS_CONN_INTERVAL_MAX);
    }

    // A previous TX task (end() then begin()) must be gone before starting another
    for (int x = 0; x < 200 && _taskRunning; x++)
        vTaskDelay(pdMS_TO_TICKS(5));

    _connected = false;
    _congested = false;
    _mtu = DEFAULT_ATT_MTU;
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

    startAdvertising();
    return true;
}

// Called from the loop/command tasks (setName) and the Bluetooth task (onDisconnect)
void BleNusSerial::startAdvertising()
{
    if (xSemaphoreTake(_advertisingMutex, pdMS_TO_TICKS(500)) != pdTRUE)
        return;
    BLEDevice::startAdvertising(); // Rebuilds the advertising data (name, NUS UUID) and starts
    xSemaphoreGive(_advertisingMutex);
}

void BleNusSerial::end()
{
    if (!_started)
        return;

    disconnect();
    if (xSemaphoreTake(_advertisingMutex, pdMS_TO_TICKS(500)) == pdTRUE)
    {
        BLEDevice::stopAdvertising();
        xSemaphoreGive(_advertisingMutex);
    }

    _started = false; // TX task exits its loop
    for (int x = 0; x < 200 && _taskRunning; x++)
        vTaskDelay(pdMS_TO_TICKS(5));
    _txTaskHandle = nullptr;
}

bool BleNusSerial::setName(const char *deviceName)
{
    if (!_started)
        return false;
    if (esp_ble_gap_set_device_name(deviceName) != ESP_OK)
        return false;
    if (!_connected)
    {
        // Advertising data is built when advertising starts, so restart it to publish the new name
        if (xSemaphoreTake(_advertisingMutex, pdMS_TO_TICKS(500)) == pdTRUE)
        {
            BLEDevice::stopAdvertising();
            xSemaphoreGive(_advertisingMutex);
        }
        startAdvertising();
    }
    return true;
}

bool BleNusSerial::connected() const
{
    return _started && _connected;
}

bool BleNusSerial::subscribed()
{
    return connected() && (_txCccd != nullptr) && _txCccd->getNotifications();
}

bool BleNusSerial::disconnect()
{
    if (!connected() || (_server == nullptr))
        return false;
    _server->disconnect(_connId);
    return true;
}

size_t BleNusSerial::payloadSize() const
{
    size_t payload = (_mtu > 3) ? (_mtu - 3) : 20;
    if (payload > MAX_NOTIFY_PAYLOAD)
        payload = MAX_NOTIFY_PAYLOAD;
    return payload;
}

void BleNusSerial::getPeerAddress(uint8_t address[6]) const
{
    memcpy(address, _peer, sizeof(_peer));
}

size_t BleNusSerial::txBuffered()
{
    return _txStream ? xStreamBufferBytesAvailable(_txStream) : 0;
}

size_t BleNusSerial::txFree()
{
    return _txStream ? xStreamBufferSpacesAvailable(_txStream) : 0;
}

//----------------------------------------
// Stream
//----------------------------------------

int BleNusSerial::available()
{
    if (_rxStream == nullptr)
        return 0;
    return (int)xStreamBufferBytesAvailable(_rxStream) + ((_peekByte >= 0) ? 1 : 0);
}

int BleNusSerial::peek()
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

int BleNusSerial::read()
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

size_t BleNusSerial::readBytes(uint8_t *buffer, size_t length)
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

size_t BleNusSerial::write(uint8_t value)
{
    return write(&value, 1);
}

size_t BleNusSerial::write(const uint8_t *buffer, size_t size)
{
    return write(buffer, size, _writeTimeoutMs);
}

size_t BleNusSerial::write(const uint8_t *buffer, size_t size, uint32_t timeoutMs)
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

void BleNusSerial::flush()
{
    for (int x = 0; x < 1000 && subscribed() && (txBuffered() > 0); x++)
        vTaskDelay(pdMS_TO_TICKS(1));
}

//----------------------------------------
// TX task
//----------------------------------------

void BleNusSerial::txTaskEntry(void *arg)
{
    static_cast<BleNusSerial *>(arg)->txTask();
    vTaskDelete(nullptr);
}

void BleNusSerial::txTask()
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

        if (!subscribed() || (_gattsIf == ESP_GATT_IF_NONE))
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

        // Pace by link state instead of a fixed delay
        if (_congested)
        {
            vTaskDelay(pdMS_TO_TICKS(2));
            continue;
        }
        if (esp_ble_get_cur_sendable_packets_num(_connId) == 0)
        {
            vTaskDelay(1);
            continue;
        }

        esp_err_t result = esp_ble_gatts_send_indicate(_gattsIf, _connId, _txCharacteristic->getHandle(),
                                                       packetLength, packet, false); // false = notification
        if (result == ESP_OK)
        {
            bytesSent += packetLength;
            packetLength = 0;
        }
        else
        {
            // Keep the packet and retry, the data is not dropped
            notifyRetries++;
            vTaskDelay(pdMS_TO_TICKS(5));
        }
    }

    free(packet);
    _taskRunning = false;
}

//----------------------------------------
// Bluetooth callbacks (Bluetooth host task context)
//----------------------------------------

void BleNusSerial::gattsEventHandler(esp_gatts_cb_event_t event, esp_gatt_if_t gattsIf, esp_ble_gatts_cb_param_t *param)
{
    BleNusSerial *self = _instance;
    if (self == nullptr)
        return;

    switch (event)
    {
    case ESP_GATTS_CONNECT_EVT:
        self->_gattsIf = gattsIf;
        break;
    case ESP_GATTS_CONGEST_EVT:
        if (param->congest.conn_id == self->_connId)
            self->_congested = param->congest.congested;
        break;
    default:
        break;
    }
}

void BleNusSerial::onConnect(BLEServer *server, esp_ble_gatts_cb_param_t *param)
{
    _connId = param->connect.conn_id;
    memcpy(_peer, param->connect.remote_bda, sizeof(_peer));
    _mtu = DEFAULT_ATT_MTU;
    _congested = false;
    if (_txCccd != nullptr)
        _txCccd->setNotifications(false); // BLE2902 keeps the last central's value; wait for this one to subscribe
    _connected = true;
    connectCount++;

    // Ask for a faster connection and bigger link-layer packets. The central may refuse; the link still works.
    server->updateConnParams(_peer, BLE_NUS_CONN_INTERVAL_MIN, BLE_NUS_CONN_INTERVAL_MAX, BLE_NUS_CONN_LATENCY,
                             BLE_NUS_SUPERVISION_TIMEOUT);
    esp_ble_gap_set_pkt_data_len(_peer, BLE_NUS_DATA_LENGTH);
#if defined(CONFIG_BT_BLE_50_FEATURES_SUPPORTED)
    // Bluetooth 5 chips (S3, C3, C6): prefer the 2M PHY, fall back to 1M
    esp_ble_gap_set_preferred_phy(_peer, 0, // 0 = use the TX/RX masks below
                                  ESP_BLE_GAP_PHY_1M_PREF_MASK | ESP_BLE_GAP_PHY_2M_PREF_MASK,
                                  ESP_BLE_GAP_PHY_1M_PREF_MASK | ESP_BLE_GAP_PHY_2M_PREF_MASK,
                                  ESP_BLE_GAP_PHY_OPTIONS_NO_PREF);
#endif

    if (_connectCallback != nullptr)
        _connectCallback(true);
}

void BleNusSerial::onDisconnect(BLEServer *server, esp_ble_gatts_cb_param_t *param)
{
    _connected = false;
    _congested = false;
    _mtu = DEFAULT_ATT_MTU;
    _resetTx = true;
    if (_txCccd != nullptr)
        _txCccd->setNotifications(false);

    if (_started)
        startAdvertising(); // Let the next central find us

    if (_connectCallback != nullptr)
        _connectCallback(false);
}

void BleNusSerial::onMtuChanged(BLEServer *server, esp_ble_gatts_cb_param_t *param)
{
    if (param->mtu.conn_id == _connId)
        _mtu = param->mtu.mtu;
}

void BleNusSerial::onWrite(BLECharacteristic *characteristic, esp_ble_gatts_cb_param_t *param)
{
    if ((characteristic != _rxCharacteristic) || (_rxStream == nullptr))
        return;

    // getData()/getLength() hold the complete value for both plain and prepared (long) writes
    const uint8_t *data = characteristic->getData();
    size_t length = characteristic->getLength();
    if ((data == nullptr) || (length == 0))
        return;

    size_t stored = xStreamBufferSend(_rxStream, data, length, 0);
    bytesReceived += length;
    if (stored < length)
        rxOverrunBytes += length - stored;
}

#endif // CONFIG_BT_ENABLED && CONFIG_BLUEDROID_ENABLED
