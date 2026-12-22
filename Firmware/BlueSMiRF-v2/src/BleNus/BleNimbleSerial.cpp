// BleNimbleSerial (NimBLE) - see BleNimbleSerial.h and BleSerialBase.h.

#include "BleNimbleSerial.h"

#ifdef BLE_NUS_NIMBLE_AVAILABLE

bool BleNimbleSerial::stackBegin(const char *deviceName)
{
    if (!NimBLEDevice::isInitialized())
    {
        if (!NimBLEDevice::init(deviceName))
        {
            log_e("NimBLE init failed");
            return false;
        }
    }

    // Answer MTU requests with the largest MTU. The central picks the final value.
    NimBLEDevice::setMTU(LOCAL_MAX_MTU);

    if (_server == nullptr)
    {
        _server = NimBLEDevice::createServer();
        if (_server == nullptr)
        {
            log_e("NimBLE server create failed");
            return false;
        }
        _server->setCallbacks(this, false); // We own the callbacks object
        _server->advertiseOnDisconnect(true);

        _service = _server->createService(BLE_NUS_SERVICE_UUID);

        // Nordic UART Service: RX = Write + Write Without Response, TX = Notify (NimBLE adds the CCCD)
        _rxCharacteristic =
            _service->createCharacteristic(BLE_NUS_RX_UUID, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR,
                                           MAX_NOTIFY_PAYLOAD);
        _rxCharacteristic->setCallbacks(this);

        _txCharacteristic = _service->createCharacteristic(BLE_NUS_TX_UUID, NIMBLE_PROPERTY::NOTIFY);
        _txCharacteristic->setCallbacks(this);

        _service->start();

        NimBLEAdvertising *advertising = NimBLEDevice::getAdvertising();
        advertising->addServiceUUID(BLE_NUS_SERVICE_UUID);
        advertising->enableScanResponse(true); // Name goes in the scan response; the 128-bit UUID fills the advert
        advertising->setPreferredParams(CONN_INTERVAL_MIN, CONN_INTERVAL_MAX);
    }

    _subscribed = false;
    NimBLEDevice::getAdvertising()->setName(deviceName);
    if (!NimBLEDevice::startAdvertising())
    {
        log_e("NimBLE advertising start failed");
        return false;
    }
    return true;
}

void BleNimbleSerial::stackEnd()
{
    NimBLEDevice::stopAdvertising();
}

bool BleNimbleSerial::setName(const char *deviceName)
{
    if (!_started)
        return false;
    NimBLEDevice::setDeviceName(deviceName); // GAP device name characteristic
    NimBLEAdvertising *advertising = NimBLEDevice::getAdvertising();
    advertising->setName(deviceName); // Scan response
    if (!connected())
    {
        // Restart so scanners see the new name now
        NimBLEDevice::stopAdvertising();
        NimBLEDevice::startAdvertising();
    }
    return true;
}

bool BleNimbleSerial::stackSubscribed()
{
    return _subscribed;
}

bool BleNimbleSerial::stackDisconnect()
{
    if ((_server == nullptr) || (_connHandle == 0xFFFF))
        return false;
    return _server->disconnect(_connHandle);
}

BleSerialBase::SendResult BleNimbleSerial::stackSendNotification(const uint8_t *data, size_t length)
{
    uint16_t connHandle = _connHandle;
    if (connHandle == 0xFFFF)
        return SEND_BUSY;

    // NimBLE flow control: no mbuf = the host still holds earlier packets for the controller. Wait and retry.
    struct os_mbuf *om = ble_hs_mbuf_from_flat(data, length);
    if (om == nullptr)
        return SEND_BUSY;

    // ble_gattc_notify_custom() takes ownership of om whatever it returns
    int rc = ble_gattc_notify_custom(connHandle, _txCharacteristic->getHandle(), om);
    if (rc == 0)
        return SEND_OK;
    if ((rc == BLE_HS_ENOMEM) || (rc == BLE_HS_EBUSY) || (rc == BLE_HS_EAGAIN))
        return SEND_BUSY;
    return SEND_ERROR;
}

//----------------------------------------
// NimBLE callbacks (NimBLE host task context)
//----------------------------------------

void BleNimbleSerial::onConnect(NimBLEServer *server, NimBLEConnInfo &connInfo)
{
    _connHandle = connInfo.getConnHandle();
    _subscribed = false;

    // Peer address in the same byte order as Bluedroid (most significant byte first)
    const uint8_t *lsbFirst = connInfo.getAddress().getVal();
    uint8_t peer[6];
    for (int x = 0; x < 6; x++)
        peer[x] = lsbFirst[5 - x];

    // Same requests as the Bluedroid adapter. The central may refuse; the link still works.
    server->updateConnParams(_connHandle, CONN_INTERVAL_MIN, CONN_INTERVAL_MAX, CONN_LATENCY, SUPERVISION_TIMEOUT);
    server->setDataLen(_connHandle, DATA_LENGTH);
#if defined(CONFIG_BT_BLE_50_FEATURES_SUPPORTED) || defined(CONFIG_IDF_TARGET_ESP32S3) ||                             \
    defined(CONFIG_IDF_TARGET_ESP32C3) || defined(CONFIG_IDF_TARGET_ESP32C6)
    // Bluetooth 5 chips: prefer the 2M PHY, fall back to 1M
    server->updatePhy(_connHandle, BLE_GAP_LE_PHY_1M_MASK | BLE_GAP_LE_PHY_2M_MASK,
                      BLE_GAP_LE_PHY_1M_MASK | BLE_GAP_LE_PHY_2M_MASK, BLE_GAP_LE_PHY_CODED_ANY);
#endif

    linkConnected(peer);
    linkMtu(connInfo.getMTU());
}

void BleNimbleSerial::onDisconnect(NimBLEServer *server, NimBLEConnInfo &connInfo, int reason)
{
    _subscribed = false;
    _connHandle = 0xFFFF;
    linkDisconnected(); // NimBLE restarts advertising itself (advertiseOnDisconnect)
}

void BleNimbleSerial::onMTUChange(uint16_t mtu, NimBLEConnInfo &connInfo)
{
    if (connInfo.getConnHandle() == _connHandle)
        linkMtu(mtu);
}

void BleNimbleSerial::onWrite(NimBLECharacteristic *characteristic, NimBLEConnInfo &connInfo)
{
    if (characteristic != _rxCharacteristic)
        return;
    NimBLEAttValue value = characteristic->getValue();
    linkReceived(value.data(), value.size());
}

void BleNimbleSerial::onSubscribe(NimBLECharacteristic *characteristic, NimBLEConnInfo &connInfo, uint16_t subValue)
{
    if ((characteristic == _txCharacteristic) && (connInfo.getConnHandle() == _connHandle))
        _subscribed = (subValue & 0x0001) != 0; // Bit 0 = notifications
}

#endif // BLE_NUS_NIMBLE_AVAILABLE
