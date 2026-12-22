/*
  Board selection for esp32bt-bridge.

  The board is chosen at compile time with -DBRIDGE_BOARD=BRIDGE_BOARD_xxx (build.sh does this per target).
  Without it, the build picks a default for the chip it is compiled for:
    ESP32    -> SparkFun BlueSMiRF v2 (so Arduino IDE builds behave exactly as before)
    ESP32-S3 -> ESP32-S3-DevKitC-1
    ESP32-C3 -> ESP32-C3-DevKitM-1
    ESP32-C6 -> ESP32-C6-DevKitC-1

  Pins live in src/BridgeCore/BoardTable.h. Runtime overrides (generic boards only) are the AT-UartTxPin,
  AT-UartRxPin, AT-CtsPin, AT-RtsPin, AT-StatusLedPin, AT-ConnectLedPin, AT-RgbLedPin and AT-PairButtonPin settings.
*/

#pragma once

#include "sdkconfig.h"
#include "src/BridgeCore/BoardTable.h"

#ifndef BRIDGE_BOARD
#if defined(CONFIG_IDF_TARGET_ESP32)
#define BRIDGE_BOARD BRIDGE_BOARD_BLUESMIRF_V2
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
#define BRIDGE_BOARD BRIDGE_BOARD_ESP32S3_DEVKIT
#elif defined(CONFIG_IDF_TARGET_ESP32C3)
#define BRIDGE_BOARD BRIDGE_BOARD_ESP32C3_DEVKIT
#elif defined(CONFIG_IDF_TARGET_ESP32C6)
#define BRIDGE_BOARD BRIDGE_BOARD_ESP32C6_DEVKIT
#else
#error "Unsupported chip. esp32bt-bridge supports ESP32, ESP32-S3, ESP32-C3 and ESP32-C6."
#endif
#endif // BRIDGE_BOARD

// Catch a board built for the wrong chip
#if ((BRIDGE_BOARD == BRIDGE_BOARD_BLUESMIRF_V2) || (BRIDGE_BOARD == BRIDGE_BOARD_ESP32_DEVKIT)) &&                  \
    !defined(CONFIG_IDF_TARGET_ESP32)
#error "This board needs an ESP32 build (FQBN esp32:esp32:esp32)"
#endif
#if (BRIDGE_BOARD == BRIDGE_BOARD_ESP32S3_DEVKIT) && !defined(CONFIG_IDF_TARGET_ESP32S3)
#error "This board needs an ESP32-S3 build (FQBN esp32:esp32:esp32s3)"
#endif
#if (BRIDGE_BOARD == BRIDGE_BOARD_ESP32C3_DEVKIT) && !defined(CONFIG_IDF_TARGET_ESP32C3)
#error "This board needs an ESP32-C3 build (FQBN esp32:esp32:esp32c3)"
#endif
#if (BRIDGE_BOARD == BRIDGE_BOARD_ESP32C6_DEVKIT) && !defined(CONFIG_IDF_TARGET_ESP32C6)
#error "This board needs an ESP32-C6 build (FQBN esp32:esp32:esp32c6)"
#endif

#include "src/BridgeCore/BleStackConfig.h" // BRIDGE_BLE_STACKS: Bluedroid, NimBLE or both in this image

// Classic Bluetooth (SPP) exists only on the original ESP32, and needs Bluedroid in the image.
// ESP32-S3/C3/C6 and NimBLE-only images are BLE only.
#if defined(CONFIG_BT_CLASSIC_ENABLED) && BRIDGE_HAS_BLUEDROID
#define BRIDGE_HAS_CLASSIC_BT 1
#else
#define BRIDGE_HAS_CLASSIC_BT 0
#endif

// The bridge UART. UART0 on every supported board. Build S3/C3/C6 with "USB CDC On Boot" disabled (the default) so
// UART0 is the USB-UART port of the dev kit; Serial0 is the UART0 HardwareSerial object on every chip in core 3.x.
#define SerialBridge Serial0

static const bridge::BoardInfo &board = *bridge::findBoard(BRIDGE_BOARD);
