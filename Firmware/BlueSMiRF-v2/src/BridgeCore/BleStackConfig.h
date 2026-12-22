/*
  Which BLE host stacks this firmware image contains. Set by build.sh with -DBRIDGE_BLE_STACKS=<n>:

    1  Bluedroid only (default, also Arduino IDE builds). SPP, BLE and SPP+BLE.
    2  NimBLE only ("-nimble" images for the ESP32, S3 and C3 dev kits; none for the C6). BLE only, no Classic SPP even on the original ESP32.
    3  Both (bluesmirf-v2). Bluedroid for SPP and SPP+BLE; AT-BleStack picks Bluedroid or NimBLE for BLE-only mode,
       applied at boot.

  Plain C preprocessor + C++ so tests/host can include it.
*/

#pragma once

#include <stdint.h>

#ifndef BRIDGE_BLE_STACKS
#define BRIDGE_BLE_STACKS 1
#endif

#if (BRIDGE_BLE_STACKS < 1) || (BRIDGE_BLE_STACKS > 3)
#error "BRIDGE_BLE_STACKS must be 1 (Bluedroid), 2 (NimBLE) or 3 (both)"
#endif

#define BRIDGE_HAS_BLUEDROID ((BRIDGE_BLE_STACKS & 1) != 0)
#define BRIDGE_HAS_NIMBLE ((BRIDGE_BLE_STACKS & 2) != 0)

// AT-BleStack values
#define BLE_STACK_BLUEDROID 0
#define BLE_STACK_NIMBLE 1

// Factory default: Bluedroid wherever it is in the image (Robert's decision 2026-12-22: NimBLE is opt-in)
#if BRIDGE_HAS_BLUEDROID
#define BLE_STACK_DEFAULT BLE_STACK_BLUEDROID
#else
#define BLE_STACK_DEFAULT BLE_STACK_NIMBLE
#endif

namespace bridge
{

// Stack used at boot for a radio type (AT-BluetoothType) and AT-BleStack setting.
// radioType: 0 SPP, 1 BLE, 2 off, 3 SPP+BLE. Returns BLE_STACK_*.
inline uint8_t bleStackFor(uint8_t radioType, uint8_t bleStackSetting, bool hasBluedroid, bool hasNimble)
{
    if (!hasBluedroid)
        return BLE_STACK_NIMBLE;
    if (!hasNimble)
        return BLE_STACK_BLUEDROID;
    // Both in the image: NimBLE only for BLE-only mode. SPP and SPP+BLE need Bluedroid.
    if ((radioType == 1) && (bleStackSetting == BLE_STACK_NIMBLE))
        return BLE_STACK_NIMBLE;
    return BLE_STACK_BLUEDROID;
}

// OTA manifest "Board" for this image: board id, plus "-nimble" for NimBLE-only images, so an update never swaps
// the stack an image was built with. Images with both stacks (or Bluedroid only) use the plain board id.
inline const char *otaVariantSuffix(bool hasBluedroid, bool hasNimble)
{
    return (hasNimble && !hasBluedroid) ? "-nimble" : "";
}

inline const char *bleStackName(uint8_t stack)
{
    return (stack == BLE_STACK_NIMBLE) ? "NimBLE" : "Bluedroid";
}

} // namespace bridge
