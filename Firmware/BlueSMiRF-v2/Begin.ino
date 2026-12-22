// Resolve a pin: setting override (generic boards), else the board table entry
uint8_t boardPin(uint8_t settingPin, int8_t boardDefault)
{
    if (board.pinsFixed == false)
    {
        if (settingPin == PIN_SETTING_NONE)
            return PIN_UNDEFINED;
        if (settingPin != PIN_SETTING_DEFAULT)
            return settingPin;
    }
    return (boardDefault < 0) ? PIN_UNDEFINED : (uint8_t)boardDefault;
}

// Set up the board pins from src/BridgeCore/BoardTable.h (selected at compile time, see boards.h)
void beginBoard()
{
    // There is only one BlueSMiRF variant right now
    productVariant = BLUESMIRF_01;

    strncpy(platformPrefix, board.broadcastPrefix, sizeof(platformPrefix) - 1);

    pin_pairButton = boardPin(settings.pairButtonPin, board.pairButton);
    pin_cts = boardPin(settings.ctsPin, board.cts); // Input
    pin_rts = boardPin(settings.rtsPin, board.rts); // Output
    pin_statusLED = boardPin(settings.statusLedPin, board.statusLed);
    pin_connectLED = boardPin(settings.connectLedPin, board.connectLed);
    pin_rgbLED = boardPin(settings.rgbLedPin, board.rgbLed);

#if BRIDGE_BOARD == BRIDGE_BOARD_BLUESMIRF_V2
    // The BlueSMiRF module (ESP32-PICO-MINI-02) has PSRAM. Without it, this is a WROOM dev board running the
    // BlueSMiRF build: GPIO8 is a flash pin there.
    if (ESP.getFreePsram() == 0)
    {
        SerialBridge.println("No PSRAM available. Dev board detected. Changing I/O.");

        // Avoid pin 8 on regular WROOM modules
        pin_statusLED = 14;
        pin_connectLED = 13;
    }
#endif

    if (pin_cts != PIN_UNDEFINED)
        pinMode(pin_cts, board.ctsHasPullup ? INPUT : INPUT_PULLUP); // BlueSMiRF has an external pull-up

    if (pin_rts != PIN_UNDEFINED)
    {
        pinMode(pin_rts, OUTPUT);
        rtsDeassert(); // Tell external system we don't want data until we have completed getting setup.
    }

    char versionString[21];
    getFirmwareVersion(versionString, sizeof(versionString));
    systemPrintf("%s-%s\r\n", platformPrefix, versionString); // Report system name/version before starting

    // Get unit MAC address
    // The Bluetooth MAC is the base MAC + 2 on every supported chip; ask for it directly
    // https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/system/misc_system_api.html#mac-address
    esp_read_mac(btMACAddress, ESP_MAC_BT);

    // For all boards, check reset reason. If reset was due to wdt or panic, append last log
    if ((esp_reset_reason() == ESP_RST_POWERON) || (esp_reset_reason() == ESP_RST_SW))
    {
        // Normal start
    }
    else
    {
        systemPrint("Reset reason: ");
        switch (esp_reset_reason())
        {
        case ESP_RST_UNKNOWN:
            systemPrintln("ESP_RST_UNKNOWN");
            break;
        case ESP_RST_POWERON:
            systemPrintln("ESP_RST_POWERON");
            break;
        case ESP_RST_SW:
            systemPrintln("ESP_RST_SW");
            break;
        case ESP_RST_PANIC:
            systemPrintln("ESP_RST_PANIC");
            break;
        case ESP_RST_INT_WDT:
            systemPrintln("ESP_RST_INT_WDT");
            break;
        case ESP_RST_TASK_WDT:
            systemPrintln("ESP_RST_TASK_WDT");
            break;
        case ESP_RST_WDT:
            systemPrintln("ESP_RST_WDT");
            break;
        case ESP_RST_DEEPSLEEP:
            systemPrintln("ESP_RST_DEEPSLEEP");
            break;
        case ESP_RST_BROWNOUT:
            systemPrintln("ESP_RST_BROWNOUT");
            break;
        case ESP_RST_SDIO:
            systemPrintln("ESP_RST_SDIO");
            break;
        default:
            systemPrintln("Unknown");
        }
    }
}

// ATI: one screen with everything needed to debug a link
void printSystemInfo()
{
    char versionString[21];
    getFirmwareVersion(versionString, sizeof(versionString));
    systemPrintf("Firmware: esp32bt-bridge %s (ESP32 Arduino core %d.%d.%d)\r\n", versionString, ESP_ARDUINO_VERSION_MAJOR,
                 ESP_ARDUINO_VERSION_MINOR, ESP_ARDUINO_VERSION_PATCH);
    systemPrintf("Board: %s (%s), chip %s, %s, PSRAM %d KB, flash %d MB\r\n", board.name, board.id,
                 bridge::chipName(board.chip), BRIDGE_HAS_CLASSIC_BT ? "Classic BT + BLE" : "BLE only",
                 (int)(ESP.getPsramSize() / 1024), (int)(ESP.getFlashChipSize() / (1024 * 1024)));
    systemPrintf("Image: BLE stacks %s, update id %s\r\n",
                 (BRIDGE_HAS_BLUEDROID && BRIDGE_HAS_NIMBLE) ? "Bluedroid + NimBLE (AT-BleStack)"
                 : BRIDGE_HAS_NIMBLE                         ? "NimBLE only"
                                                             : "Bluedroid only",
                 otaBoardId());

    bluetoothPrintStatus();

    systemPrintf("UART: %d baud, TX %s, RX %s, CTS %s, RTS %s, flow control %s\r\n", settings.baudRate,
                 pinName(uartTxPin()), pinName(uartRxPin()), pinName(pin_cts), pinName(pin_rts),
                 settings.flowControl ? "on" : "off");
    systemPrintf("Buffers: serial RX %lu (%lu used), serial TX %lu (%lu used), overruns %d\r\n",
                 (unsigned long)serialRxBufferSize, (unsigned long)availableRXBytes(),
                 (unsigned long)serialTxBufferSize, (unsigned long)availableTXBytes(), bufferOverruns);
    systemPrintf("LEDs: status %s, connect %s, RGB %s. PAIR button %s\r\n", pinName(pin_statusLED),
                 pinName(pin_connectLED), pinName(pin_rgbLED), pinName(pin_pairButton));
    systemPrintf("Heap free %lu, min %lu\r\n", (unsigned long)ESP.getFreeHeap(),
                 (unsigned long)xPortGetMinimumEverFreeHeapSize());
}

// "GPIO12" or "-" for a pin that is not used. Returns one of four static buffers.
const char *pinName(uint8_t pin)
{
    static char names[4][8];
    static uint8_t next = 0;
    if (pin == PIN_UNDEFINED)
        return "-";
    char *name = names[next];
    next = (next + 1) % 4;
    snprintf(name, sizeof(names[0]), "GPIO%d", pin);
    return name;
}
