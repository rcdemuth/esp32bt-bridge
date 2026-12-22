// Host-side unit tests for esp32bt-bridge firmware logic that does not need hardware.
// Build and run: tests/host/run.sh (or ./build.sh test). Plain C++17, no framework.

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>

#include "../../Firmware/BlueSMiRF-v2/src/BridgeCore/BoardTable.h"
#include "../../Firmware/BlueSMiRF-v2/src/BridgeCore/Version.h"
#include "../../Firmware/BlueSMiRF-v2/src/BridgeCore/BleStackConfig.h"

// settings.h expects these from the firmware
#define PIN_UNDEFINED 255
#ifndef BRIDGE_HAS_CLASSIC_BT
#define BRIDGE_HAS_CLASSIC_BT 1
#endif
#include "../../Firmware/BlueSMiRF-v2/settings.h"
#include "../../Firmware/BlueSMiRF-v2/settingsMigrate.h"

static int failures = 0;
static int checks = 0;

#define CHECK(cond)                                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        checks++;                                                                                                      \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            failures++;                                                                                                \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                                \
        }                                                                                                              \
    } while (0)

#define CHECK_MSG(cond, ...)                                                                                           \
    do                                                                                                                 \
    {                                                                                                                  \
        checks++;                                                                                                      \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            failures++;                                                                                                \
            std::printf("FAIL %s:%d: %s: ", __FILE__, __LINE__, #cond);                                                \
            std::printf(__VA_ARGS__);                                                                                  \
            std::printf("\n");                                                                                         \
        }                                                                                                              \
    } while (0)

using namespace bridge;

static void testBoardTable()
{
    std::set<std::string> ids;
    std::set<int> numbers;
    for (int b = 0; b < BOARD_COUNT; b++)
    {
        const BoardInfo &board = BOARDS[b];
        CHECK_MSG(ids.insert(board.id).second, "duplicate id %s", board.id);
        CHECK_MSG(numbers.insert(board.number).second, "duplicate number %d", board.number);
        CHECK(findBoard(board.number) == &board);
        CHECK(std::strlen(board.broadcastPrefix) > 0 && std::strlen(board.broadcastPrefix) < 12); // platformPrefix[12]
        CHECK(board.flashMB == 4 || board.flashMB == 8);

        // Every board has a bridge UART
        CHECK_MSG(board.uartTx >= 0 && board.uartRx >= 0, "%s has no UART pins", board.id);

        const int8_t outputs[] = {board.uartTx, board.rts, board.statusLed, board.connectLed, board.rgbLed};
        const int8_t inputs[] = {board.uartRx, board.cts, board.pairButton};

        std::set<int> used;
        for (int8_t pin : outputs)
        {
            if (pin < 0)
                continue;
            CHECK_MSG(used.insert(pin).second, "%s uses GPIO%d twice", board.id, pin);
            // Vendor boards with fixed wiring (BlueSMiRF: ESP32-PICO-MINI-02 exposes GPIO8) are taken from the
            // vendor schematic; generic boards must follow the chip rules.
            if (!board.pinsFixed)
                CHECK_MSG(chipPinCanOutput(board.chip, pin), "%s GPIO%d cannot be an output on %s", board.id, pin,
                          chipName(board.chip));
        }
        for (int8_t pin : inputs)
        {
            if (pin < 0)
                continue;
            CHECK_MSG(used.insert(pin).second, "%s uses GPIO%d twice", board.id, pin);
            if (!board.pinsFixed)
                CHECK_MSG(chipPinUsable(board.chip, pin), "%s GPIO%d not usable on %s", board.id, pin,
                          chipName(board.chip));
        }

        // A board needs at least one way to show connection state
        CHECK_MSG(board.connectLed >= 0 || board.rgbLed >= 0 || board.statusLed >= 0, "%s has no LED", board.id);
    }

    // The BlueSMiRF entry must keep the original SparkFun pins (Begin.ino on main)
    const BoardInfo *smirf = findBoard(BRIDGE_BOARD_BLUESMIRF_V2);
    CHECK(smirf != nullptr);
    if (smirf)
    {
        CHECK(smirf->chip == Chip::ESP32);
        CHECK(smirf->pairButton == 0);
        CHECK(smirf->cts == 19);
        CHECK(smirf->rts == 22);
        CHECK(smirf->statusLed == 8);
        CHECK(smirf->connectLed == 13);
        CHECK(smirf->uartTx == 1 && smirf->uartRx == 3);
        CHECK(smirf->pinsFixed);
        CHECK(std::strcmp(smirf->broadcastPrefix, "BlueSMiRF") == 0);
        CHECK(smirf->flashMB == 8);
    }

    // Classic Bluetooth only on the original ESP32
    CHECK(chipHasClassicBluetooth(Chip::ESP32));
    CHECK(!chipHasClassicBluetooth(Chip::ESP32S3));
    CHECK(!chipHasClassicBluetooth(Chip::ESP32C3));
    CHECK(!chipHasClassicBluetooth(Chip::ESP32C6));

    // Chip pin rules
    CHECK(!chipPinUsable(Chip::ESP32, 6));    // SPI flash
    CHECK(!chipPinUsable(Chip::ESP32, 20));   // Does not exist
    CHECK(chipPinUsable(Chip::ESP32, 34));    // Input only
    CHECK(!chipPinCanOutput(Chip::ESP32, 34));
    CHECK(chipPinCanOutput(Chip::ESP32, 17));
    CHECK(!chipPinUsable(Chip::ESP32S3, 35)); // Octal PSRAM
    CHECK(chipPinUsable(Chip::ESP32S3, 48));
    CHECK(!chipPinUsable(Chip::ESP32S3, 49));
    CHECK(!chipPinUsable(Chip::ESP32C3, 12)); // SPI flash
    CHECK(chipPinUsable(Chip::ESP32C3, 21));
    CHECK(!chipPinUsable(Chip::ESP32C3, 22));
    CHECK(!chipPinUsable(Chip::ESP32C6, 24)); // SPI flash
    CHECK(chipPinUsable(Chip::ESP32C6, 23));
    CHECK(!chipPinUsable(Chip::ESP32, -1));
}

static void testVersion()
{
    int major = -1, minor = -1;
    CHECK(parseVersion("2.0", &major, &minor) && major == 2 && minor == 0);
    CHECK(parseVersion("v2.10", &major, &minor) && major == 2 && minor == 10);
    CHECK(parseVersion("V1.1-RC", &major, &minor) && major == 1 && minor == 1);
    CHECK(parseVersion("v3.4.1", &major, &minor) && major == 3 && minor == 4);
    CHECK(!parseVersion("", &major, &minor));
    CHECK(!parseVersion("abc", &major, &minor));
    CHECK(!parseVersion("2", &major, &minor));
    CHECK(!parseVersion(nullptr, &major, &minor));

    CHECK(isVersionNewer("2.10", "2.9")); // String compare gets this wrong
    CHECK(!isVersionNewer("2.9", "2.10"));
    CHECK(isVersionNewer("3.0", "2.99"));
    CHECK(!isVersionNewer("2.0", "2.0"));
    CHECK(!isVersionNewer("v2.0", "2.0"));
    CHECK(isVersionNewer("v2.1", "2.0"));
    CHECK(!isVersionNewer("1.1", "2.0"));
    CHECK(!isVersionNewer("garbage", "1.0"));
    CHECK(!isVersionNewer("2.0", "garbage"));

    CHECK(isSha256Hex("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
    CHECK(isSha256Hex("E3B0C44298FC1C149AFBF4C8996FB92427AE41E4649B934CA495991B7852B855"));
    CHECK(!isSha256Hex("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b85"));  // 63
    CHECK(!isSha256Hex("g3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")); // not hex
    CHECK(!isSha256Hex(""));
    CHECK(!isSha256Hex(nullptr));
}

static void testSettings()
{
    // The v1 layout is frozen: firmware v1.x stored exactly this many bytes. The Xtensa and x86-64 layouts are the
    // same (no pointer or long members).
    CHECK_MSG(sizeof(SettingsV1) == 280, "sizeof(SettingsV1) = %zu", sizeof(SettingsV1));
    CHECK_MSG(sizeof(SettingsV2) == 292, "sizeof(SettingsV2) = %zu", sizeof(SettingsV2)); // PR #4 builds, frozen
    CHECK(sizeof(Settings) != sizeof(SettingsV1)); // loadSettings() tells layouts apart by length
    CHECK(sizeof(Settings) != sizeof(SettingsV2));

    // Defaults
    Settings defaults;
    CHECK(defaults.btType == BLUETOOTH_RADIO_DEFAULT);
    CHECK(defaults.btPairingMode == BT_PAIRING_JUST_WORKS);
    CHECK(defaults.serialPartialFrameTimeoutMs == 0); // Robert's decision 2026-12-22
    CHECK(defaults.bleStack == BLE_STACK_BLUEDROID);    // NimBLE is opt-in
    CHECK(defaults.uartTxPin == PIN_SETTING_DEFAULT);
    CHECK(defaults.baudRate == 115200);
    CHECK(std::strcmp(defaults.btPin, "1234") == 0);
    CHECK(defaults.escapeCharacter == '$');
    CHECK(defaults.btEscapeCharacter == '+');

    // AT-BluetoothType values are unchanged from v1.1 (0 SPP, 1 BLE, 2 off) plus 3 SPP+BLE
    CHECK(BLUETOOTH_RADIO_SPP == 0);
    CHECK(BLUETOOTH_RADIO_BLE == 1);
    CHECK(BLUETOOTH_RADIO_OFF == 2);
    CHECK(BLUETOOTH_RADIO_SPP_AND_BLE == 3);

    // Migration keeps every user value, including btType = SPP
    SettingsV1 old;
    old.btConnectRetries = 7;
    old.btConnectTimeoutMs = 4321;
    old.btEscapeCharacter = '#';
    std::strcpy(old.btNickname, "MyBridge");
    const uint8_t mac[6] = {0x94, 0xE6, 0x86, 0xB6, 0x89, 0x0A};
    std::memcpy(old.btPairedMac, mac, 6);
    std::strcpy(old.btPairedName, "Mate");
    old.btPairOnStartup = true;
    std::strcpy(old.btPin, "9876");
    old.btReadTaskCore = 0;
    old.btReadTaskPriority = 2;
    old.btRxSize = 2048;
    old.btTimeout = 123;
    old.btTxSize = 4096;
    old.btType = BLUETOOTH_RADIO_SPP;
    old.btWriteTaskCore = 0;
    old.btWriteTaskPriority = 3;
    old.flowControl = true;
    old.invertCts = true;
    old.invertRts = true;
    old.serialPartialFrameTimeoutMs = 10;
    old.rtsStartSendingPercent = 30;
    old.serialReceiveBufferSize = 12345;
    old.rtsStopSendingPercent = 6;
    old.baudRate = 921600;
    old.serialTransmitBufferSize = 23456;
    old.uartReceiveBufferSize = 34567;
    old.serialRxFullThreshold = 60;
    old.serialTimeout = 2;
    old.serialReadTaskPriority = 2;
    old.serialReadTaskCore = 0;
    old.serialWriteTaskPriority = 2;
    old.serialWriteTaskCore = 0;
    old.escapeCharacter = '!';
    old.maxEscapeCharacters = 4;
    old.ledStyle = LEDS_SERIAL_TRAFFIC;
    old.maxCommandTime_ms = 30000;
    old.minEscapeTime_ms = 1000;
    old.psramThreshold = 2000;
    std::strcpy(old.wifiSsid, "ssid");
    std::strcpy(old.wifiPassword, "secret");
    old.debugSerial = true;
    old.debugBluetooth = true;
    old.enableHeapReport = true;

    Settings now;
    now.baudRate = 1; // Must be overwritten
    migrateSettingsV1(&old, &now);

    CHECK(now.btConnectRetries == 7);
    CHECK(now.btConnectTimeoutMs == 4321);
    CHECK(now.btEscapeCharacter == '#');
    CHECK(std::strcmp(now.btNickname, "MyBridge") == 0);
    CHECK(std::memcmp(now.btPairedMac, mac, 6) == 0);
    CHECK(std::strcmp(now.btPairedName, "Mate") == 0);
    CHECK(now.btPairOnStartup == true);
    CHECK(std::strcmp(now.btPin, "9876") == 0);
    CHECK(now.btReadTaskCore == 0 && now.btReadTaskPriority == 2);
    CHECK(now.btRxSize == 2048 && now.btTxSize == 4096 && now.btTimeout == 123);
    CHECK(now.btType == BLUETOOTH_RADIO_SPP); // An upgraded SPP unit stays SPP
    CHECK(now.btWriteTaskCore == 0 && now.btWriteTaskPriority == 3);
    CHECK(now.flowControl && now.invertCts && now.invertRts);
    CHECK(now.serialPartialFrameTimeoutMs == 0); // v1.x never applied it: 0 keeps how those units behaved
    CHECK(now.rtsStartSendingPercent == 30 && now.rtsStopSendingPercent == 6);
    CHECK(now.serialReceiveBufferSize == 12345 && now.serialTransmitBufferSize == 23456);
    CHECK(now.uartReceiveBufferSize == 34567);
    CHECK(now.baudRate == 921600);
    CHECK(now.serialRxFullThreshold == 60 && now.serialTimeout == 2);
    CHECK(now.serialReadTaskPriority == 2 && now.serialReadTaskCore == 0);
    CHECK(now.serialWriteTaskPriority == 2 && now.serialWriteTaskCore == 0);
    CHECK(now.escapeCharacter == '!' && now.maxEscapeCharacters == 4);
    CHECK(now.ledStyle == LEDS_SERIAL_TRAFFIC);
    CHECK(now.maxCommandTime_ms == 30000 && now.minEscapeTime_ms == 1000);
    CHECK(now.psramThreshold == 2000);
    CHECK(std::strcmp(now.wifiSsid, "ssid") == 0 && std::strcmp(now.wifiPassword, "secret") == 0);
    CHECK(now.debugSerial && now.debugBluetooth && now.enableHeapReport);

    // New fields start at their defaults
    CHECK(now.btPairingMode == BT_PAIRING_JUST_WORKS);
    CHECK(now.bleStack == BLE_STACK_BLUEDROID);
    CHECK(now.uartTxPin == PIN_SETTING_DEFAULT && now.uartRxPin == PIN_SETTING_DEFAULT);
    CHECK(now.ctsPin == PIN_SETTING_DEFAULT && now.rtsPin == PIN_SETTING_DEFAULT);
    CHECK(now.statusLedPin == PIN_SETTING_DEFAULT && now.connectLedPin == PIN_SETTING_DEFAULT);
    CHECK(now.rgbLedPin == PIN_SETTING_DEFAULT && now.pairButtonPin == PIN_SETTING_DEFAULT);
}

static void testSettingsV2()
{
    // Layout 2 (PR #4 pre-release builds): every value kept except bleWriteTimeoutMs (removed) and a partial-frame
    // timeout still at the old default 50 (becomes 0)
    SettingsV2 old;
    std::strcpy(old.btNickname, "Rover");
    old.btType = BLUETOOTH_RADIO_BLE;
    old.baudRate = 460800;
    old.serialPartialFrameTimeoutMs = 50;
    old.btPairingMode = BT_PAIRING_CONFIRM_BUTTON;
    old.bleWriteTimeoutMs = 999;
    old.uartTxPin = 17;
    old.uartRxPin = 16;
    old.ctsPin = 18;
    old.rtsPin = 19;
    old.statusLedPin = 4;
    old.connectLedPin = 5;
    old.rgbLedPin = 48;
    old.pairButtonPin = 0;

    Settings now;
    migrateSettingsV2(&old, &now);
    CHECK(std::strcmp(now.btNickname, "Rover") == 0);
    CHECK(now.btType == BLUETOOTH_RADIO_BLE);
    CHECK(now.baudRate == 460800);
    CHECK(now.serialPartialFrameTimeoutMs == 0);
    CHECK(now.btPairingMode == BT_PAIRING_CONFIRM_BUTTON);
    CHECK(now.uartTxPin == 17 && now.uartRxPin == 16 && now.ctsPin == 18 && now.rtsPin == 19);
    CHECK(now.statusLedPin == 4 && now.connectLedPin == 5 && now.rgbLedPin == 48 && now.pairButtonPin == 0);
    CHECK(now.bleStack == BLE_STACK_BLUEDROID);

    old.serialPartialFrameTimeoutMs = 20; // Explicitly set by the user: kept
    migrateSettingsV2(&old, &now);
    CHECK(now.serialPartialFrameTimeoutMs == 20);
}

static void testBleStacks()
{
    // Images with both stacks: NimBLE only for BLE-only mode with AT-BleStack=1
    CHECK(bleStackFor(1, BLE_STACK_NIMBLE, true, true) == BLE_STACK_NIMBLE);
    CHECK(bleStackFor(1, BLE_STACK_BLUEDROID, true, true) == BLE_STACK_BLUEDROID);
    CHECK(bleStackFor(0, BLE_STACK_NIMBLE, true, true) == BLE_STACK_BLUEDROID); // SPP needs Bluedroid
    CHECK(bleStackFor(3, BLE_STACK_NIMBLE, true, true) == BLE_STACK_BLUEDROID); // SPP+BLE needs Bluedroid
    // Single-stack images use what they have
    CHECK(bleStackFor(1, BLE_STACK_NIMBLE, true, false) == BLE_STACK_BLUEDROID);
    CHECK(bleStackFor(1, BLE_STACK_BLUEDROID, false, true) == BLE_STACK_NIMBLE);
    // Update ids: only NimBLE-only images get "-nimble", so an update never swaps the stack
    CHECK(std::strcmp(otaVariantSuffix(true, false), "") == 0);
    CHECK(std::strcmp(otaVariantSuffix(true, true), "") == 0);
    CHECK(std::strcmp(otaVariantSuffix(false, true), "-nimble") == 0);
    CHECK(std::strcmp(bleStackName(BLE_STACK_NIMBLE), "NimBLE") == 0);
}

int main()
{
    testBoardTable();
    testVersion();
    testSettings();
    testSettingsV2();
    testBleStacks();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
