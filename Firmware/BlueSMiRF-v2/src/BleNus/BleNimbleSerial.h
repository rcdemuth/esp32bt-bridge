/*
  BleNimbleSerial - Nordic UART Service on NimBLE (h2zero NimBLE-Arduino 2.x).

  Optional BLE stack for BLE-only operation (AT-BluetoothType=1). NimBLE cannot run next to Bluedroid, so SPP and
  SPP+BLE always use BleNusSerial. Buffering, backpressure, the TX task and statistics are in BleSerialBase, so apps
  and AT commands see the same behaviour as with Bluedroid; this adapter creates the same service and advertising,
  reports link events and sends notifications.

  NimBLE specifics:
  * Notifications go out with ble_gattc_notify_custom(). NimBLE's own flow control decides the pace: when the host
    has no free mbuf (ble_hs_mbuf_from_flat() returns NULL) or returns BLE_HS_ENOMEM, the packet is kept and retried
    after a tick. There is no fixed delay.
  * Subscription state comes from onSubscribe() (the CCCD write), reset on connect and disconnect.
  * NimBLE restarts advertising after a disconnect (advertiseOnDisconnect).

  Compiled only when the image includes NimBLE (BRIDGE_BLE_STACKS 2 or 3, see src/BridgeCore/BleStackConfig.h).
  License: MIT. NimBLE-Arduino is Apache-2.0.
*/

#pragma once

#if defined(BRIDGE_BLE_STACKS) && (BRIDGE_BLE_STACKS & 2)

#define BLE_NUS_NIMBLE_AVAILABLE 1

#include <NimBLEDevice.h>

#include "BleSerialBase.h"

class BleNimbleSerial : public BleSerialBase, public NimBLEServerCallbacks, public NimBLECharacteristicCallbacks
{
  public:
    BleNimbleSerial()
    {
    }

    bool setName(const char *deviceName) override;
    const char *stackName() const override
    {
        return "NimBLE";
    }

    // NimBLEServerCallbacks
    void onConnect(NimBLEServer *server, NimBLEConnInfo &connInfo) override;
    void onDisconnect(NimBLEServer *server, NimBLEConnInfo &connInfo, int reason) override;
    void onMTUChange(uint16_t mtu, NimBLEConnInfo &connInfo) override;

    // NimBLECharacteristicCallbacks
    void onWrite(NimBLECharacteristic *characteristic, NimBLEConnInfo &connInfo) override;
    void onSubscribe(NimBLECharacteristic *characteristic, NimBLEConnInfo &connInfo, uint16_t subValue) override;

  protected:
    bool stackBegin(const char *deviceName) override;
    void stackEnd() override;
    bool stackSubscribed() override;
    bool stackDisconnect() override;
    SendResult stackSendNotification(const uint8_t *data, size_t length) override;

  private:
    NimBLEServer *_server = nullptr;
    NimBLEService *_service = nullptr;
    NimBLECharacteristic *_rxCharacteristic = nullptr;
    NimBLECharacteristic *_txCharacteristic = nullptr;

    volatile bool _subscribed = false;
    volatile uint16_t _connHandle = 0xFFFF; // BLE_HS_CONN_HANDLE_NONE
};

#endif
