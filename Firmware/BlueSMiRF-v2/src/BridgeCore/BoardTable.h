/*
  Board definitions for esp32bt-bridge. This is the only place board pins are defined.

  Plain C++ (no Arduino headers) so the host tests in tests/host can check every entry.
  Sources for each pin are listed in docs/BOARDS.md.

  Pin value -1 = not present on this board.
*/

#pragma once

#include <stdint.h>

namespace bridge
{

enum class Chip : uint8_t
{
    ESP32 = 0, // Classic Bluetooth (SPP) + BLE 4.2
    ESP32S3,   // BLE 5 only
    ESP32C3,   // BLE 5 only
    ESP32C6,   // BLE 5 only
};

// Board identifiers used by -DBRIDGE_BOARD=... (see build.sh / boards.h)
#define BRIDGE_BOARD_BLUESMIRF_V2 1
#define BRIDGE_BOARD_ESP32_DEVKIT 2
#define BRIDGE_BOARD_ESP32S3_DEVKIT 3
#define BRIDGE_BOARD_ESP32C3_DEVKIT 4
#define BRIDGE_BOARD_ESP32C6_DEVKIT 5

struct BoardInfo
{
    uint8_t number;              // BRIDGE_BOARD_* value
    const char *id;              // Short id: build target name, OTA manifest "Board", ATI output
    const char *name;            // Human readable
    const char *broadcastPrefix; // Default Bluetooth name prefix, e.g. "BlueSMiRF" -> "BlueSMiRF-BC61"
    Chip chip;

    // Bridge UART (UART0 on every supported board)
    int8_t uartTx;
    int8_t uartRx;
    int8_t cts; // Input. Host drives low when the bridge may send.
    int8_t rts; // Output. Bridge drives low when the host may send.

    // Indicators and button
    int8_t statusLed;  // Plain GPIO LED, active high
    int8_t connectLed; // Plain GPIO LED, active high
    int8_t rgbLed;     // WS2812-style addressable LED data pin (dev kits)
    int8_t pairButton; // Active low, internal pull-up enabled

    bool pinsFixed;    // true = pins are wired to level shifters/connectors and cannot be changed at runtime
    bool ctsHasPullup; // true = CTS has an external pull-up (no internal pull-up needed)
    uint8_t flashMB;   // Flash size the build targets
};

static const BoardInfo BOARDS[] = {
    // SparkFun BlueSMiRF v2 (WRL-24113 / WRL-23287 / WRL-30414): ESP32-PICO-MINI-02, 8 MB flash, 2 MB PSRAM.
    // Pins as used by SparkFun's BlueSMiRF-v2 firmware (Begin.ino) and schematic.
    {BRIDGE_BOARD_BLUESMIRF_V2, "bluesmirf-v2", "SparkFun BlueSMiRF v2", "BlueSMiRF", Chip::ESP32,
     /*tx*/ 1, /*rx*/ 3, /*cts*/ 19, /*rts*/ 22,
     /*status*/ 8, /*connect*/ 13, /*rgb*/ -1, /*button*/ 0,
     /*pinsFixed*/ true, /*ctsPullup*/ true, /*flash*/ 8},

    // Espressif ESP32-DevKitC (ESP32-WROOM-32/32E, 4 MB flash). UART0 is wired to the USB-UART bridge.
    // Espressif's board has no user LED; GPIO2 drives the blue LED on most clone DevKits and is free on the
    // official board. CTS/RTS unassigned by default (set with AT-CtsPin / AT-RtsPin).
    {BRIDGE_BOARD_ESP32_DEVKIT, "esp32-devkit", "ESP32 DevKit (WROOM-32)", "ESP32BT", Chip::ESP32,
     /*tx*/ 1, /*rx*/ 3, /*cts*/ -1, /*rts*/ -1,
     /*status*/ -1, /*connect*/ 2, /*rgb*/ -1, /*button*/ 0,
     /*pinsFixed*/ false, /*ctsPullup*/ false, /*flash*/ 4},

    // Espressif ESP32-S3-DevKitC-1 v1.1. UART0 (USB-UART port). RGB LED on GPIO38 (v1.0 boards: GPIO48,
    // set AT-RgbLedPin=48). Built for 4 MB flash so any S3 module (N4/N8/N16) runs it.
    {BRIDGE_BOARD_ESP32S3_DEVKIT, "esp32s3-devkit", "ESP32-S3-DevKitC-1", "ESP32S3BT", Chip::ESP32S3,
     /*tx*/ 43, /*rx*/ 44, /*cts*/ -1, /*rts*/ -1,
     /*status*/ -1, /*connect*/ -1, /*rgb*/ 38, /*button*/ 0,
     /*pinsFixed*/ false, /*ctsPullup*/ false, /*flash*/ 4},

    // Espressif ESP32-C3-DevKitM-1 / DevKitC-02 (4 MB flash). UART0 on the USB-UART bridge. RGB LED on GPIO8.
    {BRIDGE_BOARD_ESP32C3_DEVKIT, "esp32c3-devkit", "ESP32-C3-DevKitM-1", "ESP32C3BT", Chip::ESP32C3,
     /*tx*/ 21, /*rx*/ 20, /*cts*/ -1, /*rts*/ -1,
     /*status*/ -1, /*connect*/ -1, /*rgb*/ 8, /*button*/ 9,
     /*pinsFixed*/ false, /*ctsPullup*/ false, /*flash*/ 4},

    // Espressif ESP32-C6-DevKitC-1 (8 MB flash, built for 4 MB). UART0 on the USB-UART bridge. RGB LED on GPIO8.
    {BRIDGE_BOARD_ESP32C6_DEVKIT, "esp32c6-devkit", "ESP32-C6-DevKitC-1", "ESP32C6BT", Chip::ESP32C6,
     /*tx*/ 16, /*rx*/ 17, /*cts*/ -1, /*rts*/ -1,
     /*status*/ -1, /*connect*/ -1, /*rgb*/ 8, /*button*/ 9,
     /*pinsFixed*/ false, /*ctsPullup*/ false, /*flash*/ 4},
};

static const int BOARD_COUNT = sizeof(BOARDS) / sizeof(BOARDS[0]);

inline const BoardInfo *findBoard(uint8_t number)
{
    for (int x = 0; x < BOARD_COUNT; x++)
        if (BOARDS[x].number == number)
            return &BOARDS[x];
    return nullptr;
}

inline bool chipHasClassicBluetooth(Chip chip)
{
    return chip == Chip::ESP32;
}

inline const char *chipName(Chip chip)
{
    switch (chip)
    {
    case Chip::ESP32:
        return "ESP32";
    case Chip::ESP32S3:
        return "ESP32-S3";
    case Chip::ESP32C3:
        return "ESP32-C3";
    case Chip::ESP32C6:
        return "ESP32-C6";
    }
    return "?";
}

// GPIO rules per chip, from the Espressif datasheets / GPIO reference (see docs/BOARDS.md).
// Returns true if the pin exists and is usable by the application (not wired to flash/PSRAM).
inline bool chipPinUsable(Chip chip, int pin)
{
    if (pin < 0)
        return false;
    switch (chip)
    {
    case Chip::ESP32:
        // GPIO0-39, no 20, 24, 28-31. GPIO6-11 are the SPI flash. GPIO16/17 are PSRAM on WROVER/PICO-MINI-02
        // modules, but are free on WROOM; they are allowed here and flagged in the docs.
        if (pin > 39)
            return false;
        if ((pin == 20) || (pin == 24) || ((pin >= 28) && (pin <= 31)))
            return false;
        if ((pin >= 6) && (pin <= 11))
            return false;
        return true;
    case Chip::ESP32S3:
        // GPIO0-21, 26-48. 26-32 are the SPI flash; 33-37 are octal flash/PSRAM on R8/R16 modules.
        if (pin > 48)
            return false;
        if ((pin >= 22) && (pin <= 25))
            return false;
        if ((pin >= 26) && (pin <= 37))
            return false;
        return true;
    case Chip::ESP32C3:
        // GPIO0-21. GPIO12-17 are the SPI flash.
        if (pin > 21)
            return false;
        if ((pin >= 12) && (pin <= 17))
            return false;
        return true;
    case Chip::ESP32C6:
        // GPIO0-30. GPIO24-30 are the SPI flash.
        if (pin > 30)
            return false;
        if ((pin >= 24) && (pin <= 30))
            return false;
        return true;
    }
    return false;
}

// Output-capable (ESP32 GPIO34-39 are input only)
inline bool chipPinCanOutput(Chip chip, int pin)
{
    if (!chipPinUsable(chip, pin))
        return false;
    if ((chip == Chip::ESP32) && (pin >= 34))
        return false;
    return true;
}

} // namespace bridge
