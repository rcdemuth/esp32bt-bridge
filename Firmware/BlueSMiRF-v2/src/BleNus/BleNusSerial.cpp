// BleNusSerial (Bluedroid) - see BleNusSerial.h and BleSerialBase.h.

#include "BleNusSerial.h"

#ifdef BLE_NUS_BLUEDROID_AVAILABLE

#include <esp_gap_ble_api.h>
#include <esp_gatt_common_api.h>
#include <esp_gatts_api.h>

BleNusSerial *BleNusSerial::_instance = nullptr;

bool BleNusSerial::stackBegin(const char *deviceName)
{
    if (_instance != nullptr && _instance != this)
    {
        log_e("Only one BleNusSerial instance is supported");
        return false;
    }
    _instance = this;

    if (_advertisingMutex == nullptr)
        _advertisingMutex = xSemaphoreCreateMutex();
    if (_advertisingMutex == nullptr)
        return false;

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
        advertising->setMinPreferred(CONN_INTERVAL_MIN);
        advertising->setMaxPreferred(CONN_INTERVAL_MAX);
    }

    _congested = false;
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

void BleNusSerial::stackEnd()
{
    if (xSemaphoreTake(_advertisingMutex, pdMS_TO_TICKS(500)) == pdTRUE)
    {
        BLEDevice::stopAdvertising();
        xSemaphoreGive(_advertisingMutex);
    }
}

bool BleNusSerial::setName(const char *deviceName)
{
    if (!_started)
        return false;
    if (esp_ble_gap_set_device_name(deviceName) != ESP_OK)
        return false;
    if (!connected())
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

bool BleNusSerial::stackSubscribed()
{
    return (_txCccd != nullptr) && _txCccd->getNotifications();
}

bool BleNusSerial::stackDisconnect()
{
    if (_server == nullptr)
        return false;
    _server->disconnect(_connId);
    return true;
}

BleSerialBase::SendResult BleNusSerial::stackSendNotification(const uint8_t *data, size_t length)
{
    if (_gattsIf == ESP_GATT_IF_NONE)
        return SEND_BUSY; // CONNECT event not seen yet
    // Pace by link state instead of a fixed delay
    if (_congested || (esp_ble_get_cur_sendable_packets_num(_connId) == 0))
        return SEND_BUSY;

    esp_err_t result = esp_ble_gatts_send_indicate(_gattsIf, _connId, _txCharacteristic->getHandle(), length,
                                                   (uint8_t *)data, false); // false = notification
    return (result == ESP_OK) ? SEND_OK : SEND_ERROR;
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
    _congested = false;
    if (_txCccd != nullptr)
        _txCccd->setNotifications(false); // BLE2902 keeps the last central's value; wait for this one to subscribe

    uint8_t peer[6];
    memcpy(peer, param->connect.remote_bda, sizeof(peer));

    // Ask for a faster connection and bigger link-layer packets. The central may refuse; the link still works.
    server->updateConnParams(peer, CONN_INTERVAL_MIN, CONN_INTERVAL_MAX, CONN_LATENCY, SUPERVISION_TIMEOUT);
    esp_ble_gap_set_pkt_data_len(peer, DATA_LENGTH);
#if defined(CONFIG_BT_BLE_50_FEATURES_SUPPORTED)
    // Bluetooth 5 chips (S3, C3, C6): prefer the 2M PHY, fall back to 1M
    esp_ble_gap_set_preferred_phy(peer, 0, // 0 = use the TX/RX masks below
                                  ESP_BLE_GAP_PHY_1M_PREF_MASK | ESP_BLE_GAP_PHY_2M_PREF_MASK,
                                  ESP_BLE_GAP_PHY_1M_PREF_MASK | ESP_BLE_GAP_PHY_2M_PREF_MASK,
                                  ESP_BLE_GAP_PHY_OPTIONS_NO_PREF);
#endif

    linkConnected(peer);
}

void BleNusSerial::onDisconnect(BLEServer *server, esp_ble_gatts_cb_param_t *param)
{
    _congested = false;
    if (_txCccd != nullptr)
        _txCccd->setNotifications(false);

    linkDisconnected();

    if (_started)
        startAdvertising(); // Let the next central find us
}

void BleNusSerial::onMtuChanged(BLEServer *server, esp_ble_gatts_cb_param_t *param)
{
    if (param->mtu.conn_id == _connId)
        linkMtu(param->mtu.mtu);
}

void BleNusSerial::onWrite(BLECharacteristic *characteristic, esp_ble_gatts_cb_param_t *param)
{
    if (characteristic != _rxCharacteristic)
        return;
    // getData()/getLength() hold the complete value for both plain and prepared (long) writes
    linkReceived(characteristic->getData(), characteristic->getLength());
}

#endif // BLE_NUS_BLUEDROID_AVAILABLE
