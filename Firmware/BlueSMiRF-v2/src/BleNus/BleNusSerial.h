/*
  BleNusSerial - Nordic UART Service on Bluedroid (the ESP32 Arduino core's BLE library).

  Default BLE stack of esp32bt-bridge, and the only one that can run next to Classic Bluetooth SPP (both use
  Bluedroid). Buffering, backpressure, the TX task and statistics are in BleSerialBase; this adapter creates the
  service, advertises, reports link events and sends notifications.

  Bluedroid specifics:
  * Notifications go out with esp_ble_gatts_send_indicate() while the controller has free buffers
    (esp_ble_get_cur_sendable_packets_num) and GATT is not congested (ESP_GATTS_CONGEST_EVT), the pattern of
    ESP-IDF's BLE throughput example.
  * BLE2902 keeps the last central's CCCD value, so it is cleared on connect and disconnect.
  * One instance per firmware (the custom GATTS handler is static).

  License: MIT.
*/

#pragma once

#include "sdkconfig.h"

// Built unless the image is NimBLE-only (BRIDGE_BLE_STACKS == 2, see src/BridgeCore/BleStackConfig.h)
#if defined(CONFIG_BT_ENABLED) && defined(CONFIG_BLUEDROID_ENABLED) &&                                                 \
    !(defined(BRIDGE_BLE_STACKS) && (BRIDGE_BLE_STACKS == 2))

#define BLE_NUS_BLUEDROID_AVAILABLE 1

#include <BLE2902.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>

#include "BleSerialBase.h"

class BleNusSerial : public BleSerialBase, public BLEServerCallbacks, public BLECharacteristicCallbacks
{
  public:
    BleNusSerial()
    {
    }

    bool setName(const char *deviceName) override;
    const char *stackName() const override
    {
        return "Bluedroid";
    }

    // BLEServerCallbacks
    void onConnect(BLEServer *server, esp_ble_gatts_cb_param_t *param) override;
    void onDisconnect(BLEServer *server, esp_ble_gatts_cb_param_t *param) override;
    void onMtuChanged(BLEServer *server, esp_ble_gatts_cb_param_t *param) override;

    // BLECharacteristicCallbacks
    void onWrite(BLECharacteristic *characteristic, esp_ble_gatts_cb_param_t *param) override;

  protected:
    bool stackBegin(const char *deviceName) override;
    void stackEnd() override;
    bool stackSubscribed() override;
    bool stackDisconnect() override;
    SendResult stackSendNotification(const uint8_t *data, size_t length) override;

  private:
    static void gattsEventHandler(esp_gatts_cb_event_t event, esp_gatt_if_t gattsIf, esp_ble_gatts_cb_param_t *param);
    void startAdvertising();

    static BleNusSerial *_instance;

    BLEServer *_server = nullptr;
    BLEService *_service = nullptr;
    BLECharacteristic *_rxCharacteristic = nullptr;
    BLECharacteristic *_txCharacteristic = nullptr;
    BLE2902 *_txCccd = nullptr;
    SemaphoreHandle_t _advertisingMutex = nullptr; // BLEAdvertising::start() is not reentrant

    volatile bool _congested = false;
    volatile uint16_t _connId = 0;
    volatile esp_gatt_if_t _gattsIf = ESP_GATT_IF_NONE;
};

#endif
