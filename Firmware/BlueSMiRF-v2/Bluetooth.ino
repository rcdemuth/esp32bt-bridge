/*
  Bluetooth radio control for esp32bt-bridge.

  Radio types (settings.btType / AT-BluetoothType):
    0 SPP          Classic Bluetooth Serial Port Profile (original ESP32 only)
    1 BLE          Bluetooth Low Energy, Nordic UART Service
    2 OFF
    3 SPP + BLE    Both at once (original ESP32 only). Default on ESP32 boards, as in RTK Everywhere.

  btActiveType is the type actually running this boot. It differs from settings.btType when:
    * the chip has no Classic Bluetooth (ESP32-S3/C3/C6): SPP and SPP+BLE run as BLE
    * SPP+BLE is selected but this unit is paired to another bridge (BluetoothPairedMac/Name) or is pairing: the
      point-to-point link is Classic only, so BLE is not started

  Link state:
    BT_OFF -> bluetoothBegin() -> BT_NOTCONNECTED <-> BT_CONNECTED, BT_PAIRING during ATP / button pairing.
  SPP and BLE callbacks only set btLinkEvent. bluetoothUpdate() (loop) applies the change, so renames, LED changes and
  the forced exit from command mode all happen in one task.
*/

static volatile BTState bluetoothState = BT_OFF;

#ifdef COMPILE_BT
#if BRIDGE_HAS_CLASSIC_BT
BTClassicSerial *bluetoothSerialSpp = nullptr;
#endif
BTBleInterface *bluetoothSerialBle = nullptr; // BTLESerial (Bluedroid) or BTNimbleSerial (NimBLE)

volatile bool btLinkEvent = false;           // Set by SPP/BLE callbacks, handled by bluetoothUpdate()
volatile bool btBusy = false;                // Stack is being restarted (connect/discover); skip state polling
bool btSppMaster = false;                    // SPP link was opened by us to a paired unit (auto-reconnect)
uint32_t btLastReconnectAttempt_ms = 0;      // Paired unit reconnect pacing
volatile bool btPairingConfirmPending = false; // BT_PAIRING_CONFIRM_BUTTON: a host is waiting for the PAIR button
volatile uint32_t btPairingConfirmStart_ms = 0;
uint8_t bleActiveStack = BLE_STACK_DEFAULT;  // BLE host stack running this boot (BLE_STACK_*)
uint32_t bleDroppedBytes = 0;                // Bytes the BLE library did not accept (no client ready / buffer full)
const uint32_t btPairingConfirmTimeout_ms = 30000;
const uint32_t btReconnectInterval_ms = 5000;
#endif // COMPILE_BT

//----------------------------------------
// Radio type helpers
//----------------------------------------

const char *bluetoothTypeName(uint8_t type)
{
    switch (type)
    {
    case BLUETOOTH_RADIO_SPP:
        return "SPP";
    case BLUETOOTH_RADIO_BLE:
        return "BLE";
    case BLUETOOTH_RADIO_OFF:
        return "Off";
    case BLUETOOTH_RADIO_SPP_AND_BLE:
        return "SPP+BLE";
    }
    return "Unknown";
}

bool btUsesSpp()
{
    return (btActiveType == BLUETOOTH_RADIO_SPP) || (btActiveType == BLUETOOTH_RADIO_SPP_AND_BLE);
}

bool btUsesBle()
{
    return (btActiveType == BLUETOOTH_RADIO_BLE) || (btActiveType == BLUETOOTH_RADIO_SPP_AND_BLE);
}

// Decide what runs this boot (see header)
uint8_t bluetoothEffectiveType()
{
    uint8_t type = settings.btType;
    if (type > BLUETOOTH_RADIO_MAX)
        type = BLUETOOTH_RADIO_DEFAULT;

#if !BRIDGE_HAS_CLASSIC_BT
    if ((type == BLUETOOTH_RADIO_SPP) || (type == BLUETOOTH_RADIO_SPP_AND_BLE))
    {
        if (settings.debugBluetooth == true)
        {
            if (bridge::chipHasClassicBluetooth(board.chip))
                systemPrintln("This NimBLE firmware image has no Classic Bluetooth (SPP). Using BLE.");
            else
                systemPrintf("Classic Bluetooth (SPP) does not exist on the %s. Using BLE.\r\n",
                             bridge::chipName(board.chip));
        }
        type = BLUETOOTH_RADIO_BLE;
    }
#endif

    if ((type == BLUETOOTH_RADIO_SPP_AND_BLE) &&
        ((settings.btPairOnStartup == true) || deviceIsPairedMac() || deviceIsPairedName()))
        type = BLUETOOTH_RADIO_SPP; // Bridge-to-bridge pairing is Classic only

    return type;
}

// BLE host stack for this boot: NimBLE only for BLE-only mode with AT-BleStack=1 (or in NimBLE-only images).
// SPP and SPP+BLE always run on Bluedroid.
uint8_t bluetoothEffectiveBleStack(uint8_t radioType)
{
    uint8_t stack = bridge::bleStackFor(radioType, settings.bleStack, BRIDGE_HAS_BLUEDROID, BRIDGE_HAS_NIMBLE);
    if ((stack != settings.bleStack) && BRIDGE_HAS_BLUEDROID && BRIDGE_HAS_NIMBLE &&
        (radioType != BLUETOOTH_RADIO_OFF) && (settings.debugBluetooth == true))
        systemPrintf("AT-BleStack=1 (NimBLE) applies to BLE-only mode. %s runs on Bluedroid.\r\n",
                     bluetoothTypeName(radioType));
    return stack;
}

// Without PSRAM, keep the Bluetooth buffers small enough for internal RAM
uint16_t bluetoothBufferSize(uint16_t requested, uint16_t noPsramLimit)
{
    if (ESP.getPsramSize() == 0 && requested > noPsramLimit)
        return noPsramLimit;
    return requested;
}

#ifdef COMPILE_BT
// BLE connect/disconnect (Bluetooth host task)
static void bleConnectCallback(bool connected)
{
    btLinkEvent = true;
}
#endif

//----------------------------------------
// Start up
//----------------------------------------

// Determine if we are waiting for an incoming connection or initiating a paired connection
void bluetoothBegin()
{
#ifdef COMPILE_BT
    ledState = LED_BLUETOOTH_STARTING;

    btActiveType = bluetoothEffectiveType();
    if (btActiveType == BLUETOOTH_RADIO_OFF)
    {
        bluetoothState = BT_OFF;
        ledState = LED_OFF;
        if (settings.debugBluetooth == true)
            systemPrintln("Bluetooth is off (AT-BluetoothType=2)");
        return;
    }

    // Create objects
#if BRIDGE_HAS_CLASSIC_BT
    if (btUsesSpp() && (bluetoothSerialSpp == nullptr))
        bluetoothSerialSpp = new BTClassicSerial();
#endif
    if (btUsesBle() && (bluetoothSerialBle == nullptr))
    {
        bleActiveStack = bluetoothEffectiveBleStack(btActiveType);
#if BRIDGE_HAS_NIMBLE
        if (bleActiveStack == BLE_STACK_NIMBLE)
            bluetoothSerialBle = new BTNimbleSerial();
#endif
#if BRIDGE_HAS_BLUEDROID
        if (bluetoothSerialBle == nullptr)
        {
            bleActiveStack = BLE_STACK_BLUEDROID;
            bluetoothSerialBle = new BTLESerial();
        }
#endif
    }

    if (strlen(settings.btNickname) == 0)
    {
        // Default to 'BlueSMiRF-BC61' (board prefix + last two bytes of the Bluetooth MAC)
        snprintf(settings.btNickname, sizeof(settings.btNickname), "%s-%02X%02X", platformPrefix, btMACAddress[4],
                 btMACAddress[5]);
    }

    // BLE-only units keep the '-BLE' suffix of the original firmware. SPP+BLE uses one name for both.
    const char *bluetoothTypeString = (btActiveType == BLUETOOTH_RADIO_BLE) ? "-BLE" : "";

    snprintf(broadcastName, sizeof(broadcastName), "%s%s", settings.btNickname, bluetoothTypeString);

    // broadcastName already carries the "-BLE" suffix (if any). Previously this produced 'BlueSMiRF-50AF-BLE-BLE-Paired'.
    // https://stackoverflow.com/questions/51534284/how-to-circumvent-format-truncation-warning-in-gcc
    snprintf(broadcastNamePaired, sizeof(broadcastNamePaired), "%s-Paired", broadcastName) < 0 ? snprintfAbort()
                                                                                                : (void)0;
    snprintf(broadcastNameConnected, sizeof(broadcastNameConnected), "%s-Connected", broadcastName) < 0
        ? snprintfAbort()
        : (void)0; // BlueSMiRF-50AF-Connected

    if (settings.debugBluetooth == true)
    {
        systemPrintf("Bluetooth type: %s (setting %d)\r\n", bluetoothTypeName(btActiveType), settings.btType);
        systemPrintf("Broadcast name: %s\r\n", broadcastName);
        systemPrintf("settings.btRxSize: %d\r\n", settings.btRxSize);
        systemPrintf("settings.btTxSize: %d\r\n", settings.btTxSize);
    }

#if BRIDGE_HAS_CLASSIC_BT
    if (btUsesSpp())
        bluetoothSppSecurityBeforeBegin(); // SSP capabilities must be set before begin()
#endif

    // Start BT
    bluetoothStartRadio();

#if BRIDGE_HAS_CLASSIC_BT
    // Check for pairing/discovery work around flag
    if (settings.btPairOnStartup == true)
    {
        if (settings.debugBluetooth)
            systemPrintln("Restarting pairing due to reset work around");

        settings.btPairOnStartup = false;
        recordSystemSettings();

        // Broadcast the standard name
        if (bluetoothSetBroadcastName(broadcastName) == false)
        {
            systemPrintln("An error occurred initializing Bluetooth in paired mode");
            return;
        }

        // User has initiated pairing. Begin pairing process before connecting.
        bluetoothBeginPairing();
        return;
    }

    // If this device has been paired (with a valid MAC), attempt to connect to mate's MAC
    else if (deviceIsPairedMac() == true && btActiveType == BLUETOOTH_RADIO_SPP)
    {
        // Attempt to connect to remote device
        if (connectToDeviceMac(settings.btPairedMac, settings.btConnectRetries) == true)
        {
            bluetoothStartTasks();
            bluetoothState = BT_CONNECTED;
            ledState = LED_CONNECTED;

            // Change broadcast name to '-Paired'
            if (bluetoothSetBroadcastName(broadcastNamePaired) == false)
                systemPrintln("An error occurred setting broadcast name");

            return;
        }

        // If we fail to connect, fall through and start general Bluetooth
    }
    // If this device has been paired (with a valid name), attempt to connect to mate's name
    else if (deviceIsPairedName() == true && btActiveType == BLUETOOTH_RADIO_SPP)
    {
        // Attempt to connect to remote device
        if (connectToDeviceName(settings.btPairedName, settings.btConnectRetries) == true)
        {
            bluetoothStartTasks();
            bluetoothState = BT_CONNECTED;
            ledState = LED_CONNECTED;

            // Change broadcast name to '-Paired'
            if (bluetoothSetBroadcastName(broadcastNamePaired) == false)
                systemPrintln("An error occurred setting broadcast name");

            return;
        }

        // If we fail to connect, fall through and start general Bluetooth
    }
#endif // BRIDGE_HAS_CLASSIC_BT

    // Start BT in passive mode
    if (bluetoothSetBroadcastName(broadcastName) == false)
    {
        systemPrintln("An error occurred initializing Bluetooth");
        return;
    }

#if BRIDGE_HAS_CLASSIC_BT
    if (btUsesSpp())
        bluetoothSppSecurityAfterBegin();
#endif

    bluetoothStartTasks();

    bluetoothState = BT_NOTCONNECTED;
    ledState = LED_NOTCONNECTED;
#else
    ledState = LED_OFF;
    systemPrintln("Bluetooth not compiled");
#endif
}

#if defined(COMPILE_BT) && BRIDGE_HAS_CLASSIC_BT

// Called from the Bluetooth task when a host asks to confirm a 6-digit pairing code (BT_PAIRING_CONFIRM_BUTTON)
void btConfirmRequestCallback(uint32_t numVal)
{
    btPairingConfirmStart_ms = millis();
    btPairingConfirmPending = true;
    systemPrintf("\r\nBluetooth pairing code: %06lu. Press the PAIR button within %d seconds to accept.\r\n",
                 (unsigned long)numVal, btPairingConfirmTimeout_ms / 1000);
}

void btAuthCompleteCallback(boolean success)
{
    btPairingConfirmPending = false;
    if (settings.debugBluetooth == true || settings.btPairingMode == BT_PAIRING_CONFIRM_BUTTON)
        systemPrintln(success ? "Bluetooth pairing complete" : "Bluetooth pairing failed");
}

// Answer a pending pairing confirmation (PAIR button or timeout)
void bluetoothPairingConfirm(bool accept)
{
    if (btPairingConfirmPending == false || bluetoothSerialSpp == nullptr)
        return;
    btPairingConfirmPending = false;
    bluetoothSerialSpp->confirmReply(accept);
    systemPrintln(accept ? "Pairing accepted" : "Pairing rejected");
}

// SSP I/O capabilities, applied by _init_bt() inside begin()
void bluetoothSppSecurityBeforeBegin()
{
    if (settings.btPairingMode == BT_PAIRING_CONFIRM_BUTTON)
    {
        // DisplayYesNo: the host shows a code, we print it and wait for the PAIR button. The server requires an
        // authenticated (MITM-protected) link, so a host cannot fall back to unconfirmed "Just Works".
        bluetoothSerialSpp->enableSSP(true, true);
        bluetoothSerialSpp->onConfirmRequest(btConfirmRequestCallback);
        bluetoothSerialSpp->setServerSecurity(ESP_SPP_SEC_AUTHENTICATE | ESP_SPP_SEC_ENCRYPT | ESP_SPP_SEC_MITM);
    }
    else
    {
        // NoInputNoOutput: Secure Simple Pairing "Just Works", no prompt on modern hosts (as before)
        bluetoothSerialSpp->enableSSP(false, false);
        bluetoothSerialSpp->setServerSecurity(ESP_SPP_SEC_NONE);
    }
    bluetoothSerialSpp->onAuthComplete(btAuthCompleteCallback);
}

// Legacy PIN for hosts older than Bluetooth 2.1 (no SSP). Modern hosts never ask for it.
void bluetoothSppSecurityAfterBegin()
{
    if (settings.btPairingMode == BT_PAIRING_JUST_WORKS)
    {
        esp_bt_sp_param_t param_type = ESP_BT_SP_IOCAP_MODE;
        esp_bt_io_cap_t iocap = ESP_BT_IO_CAP_NONE; // Requires pin 1234 on old BT dongle, No prompt on new BT dongle
        esp_bt_gap_set_security_param(param_type, &iocap, sizeof(uint8_t));
    }

    uint8_t pinLength = strnlen(settings.btPin, sizeof(settings.btPin) - 1);
    if (pinLength > 0)
    {
        esp_bt_pin_code_t pin_code;
        memcpy(pin_code, settings.btPin, pinLength);
        esp_bt_gap_set_pin(ESP_BT_PIN_TYPE_FIXED, pinLength, pin_code);
    }
}

#endif // COMPILE_BT && BRIDGE_HAS_CLASSIC_BT

// Change the name that is being broadcast over Bluetooth
bool bluetoothSetBroadcastName(char *castName)
{
#ifdef COMPILE_BT
    // at-bluetoothnickname=MyReallyLongNameToBreakTheFirmware
    // at-bluetoothnickname=MyReallyLongNameToBreakTheFir
    // at-bluetoothtype=1
    // at-bluetoothtype=0

    // For SPP, if a name is more than 32 characters, it will revert to "ESP32"
    // For BLE, the advertised name is limited by the 31 byte scan response
    // Shorten if needed.
    if (strlen(castName) > 29)
    {
        if (settings.debugBluetooth == true)
            systemPrintf("Warning! The Bluetooth device name '%s' is %d characters long and will not be fully "
                         "displayed.\r\n",
                         castName, strlen(castName));

        castName[29] = '\0'; // Truncate

        if (settings.debugBluetooth == true)
            systemPrintf("Truncated castName: %s\r\n", castName);
    }

    bool response = false;

#if BRIDGE_HAS_CLASSIC_BT
    if (btUsesSpp() && (bluetoothSerialSpp != nullptr))
    {
        if (bluetoothSerialSpp->isRunning() == false)
        {
            // Stack was stopped (pairing flows call end()): start it again as a server with the new name
            response = bluetoothSerialSpp->begin(castName, false, btActiveType == BLUETOOTH_RADIO_SPP,
                                                 bluetoothBufferSize(settings.btRxSize, 4096),
                                                 bluetoothBufferSize(settings.btTxSize, 512));
            if (response == true)
                bluetoothSppSecurityAfterBegin();
        }
        else
            response = bluetoothSerialSpp->setName(castName);

        if (response == false && settings.debugBluetooth == true)
            systemPrintln("Bluetooth SPP name change failed");
    }
#endif

    if (btUsesBle() && (bluetoothSerialBle != nullptr))
        response = bluetoothSerialBle->setName(castName) || response;

    if (response == true && settings.debugBluetooth == true)
    {
        systemPrint("Bluetooth broadcasting as: ");
        systemPrintln(castName);
    }

    return (response);
#else
    return (false);
#endif
}

// Start the bluetooth stack
void bluetoothStartRadio()
{
    bluetoothStartRadio(broadcastName); // Default
}

void bluetoothStartRadio(char *castName)
{
#ifdef COMPILE_BT
    // For both SPP and BLE, we use begin
    // but BLE cannot be begin() multiple times
    if (bluetoothState == BT_OFF)
    {
        // For SPP, if a name is more than 32 characters, it will revert to "ESP32"
        // Shorten if needed.
        if (strlen(castName) > 29)
        {
            if (settings.debugBluetooth == true)
                systemPrintf("Warning! The Bluetooth device name '%s' is %d characters long and will not be fully "
                             "displayed.\r\n",
                             castName, strlen(castName));

            castName[29] = '\0'; // Truncate

            if (settings.debugBluetooth == true)
                systemPrintf("Truncated castName: %s\r\n", castName);
        }

        bool response = true;

#if BRIDGE_HAS_CLASSIC_BT
        if (btUsesSpp())
        {
            // localName, isMaster, disableBLE (free BLE memory in SPP-only mode), rxQueueSize, txQueueSize
            response &= bluetoothSerialSpp->begin(castName, false, btActiveType == BLUETOOTH_RADIO_SPP,
                                                  bluetoothBufferSize(settings.btRxSize, 4096),
                                                  bluetoothBufferSize(settings.btTxSize, 512));
        }
#endif

        if (btUsesBle())
        {
            bluetoothSerialBle->setLinkCallback(bleConnectCallback);
            response &= bluetoothSerialBle->begin(castName, false, false, bluetoothBufferSize(settings.btRxSize, 4096),
                                                  bluetoothBufferSize(settings.btTxSize, 8192));
        }

        if (response == true)
        {
            if (settings.debugBluetooth == true)
                systemPrintln("Bluetooth started");

            bluetoothState = BT_NOTCONNECTED;
        }
        else
            systemPrintln("An error occurred starting Bluetooth");
    }
#endif
}

// A throw-away function for snprintf warning suppression
void snprintfAbort()
{
    if (settings.debugBluetooth == true)
    {
        systemPrintln("snprintf error");
    }
}

void bluetoothStartTasks()
{
#ifdef COMPILE_BT
#if BRIDGE_HAS_CLASSIC_BT
    if (bluetoothSerialSpp != nullptr)
    {
        bluetoothSerialSpp->register_callback(bluetoothCallback); // Controls Bluetooth state machine
        bluetoothSerialSpp->setTimeout(settings.btTimeout);
    }
#endif
    if (bluetoothSerialBle != nullptr)
        bluetoothSerialBle->setTimeout(settings.btTimeout);

    // Reads data from Bluetooth and sends to serialTransmitBuffer
    if (btReadTaskHandle == nullptr)
        xTaskCreatePinnedToCore(btReadTask,                  // Function to call
                                "btRead",                    // Just for humans
                                btReadTaskStackSize,         // Stack Size
                                nullptr,                     // Task input parameter
                                settings.btReadTaskPriority, // Priority
                                &btReadTaskHandle,           // Task handle
                                taskCore(settings.btReadTaskCore)); // Core where task should run

    if (btWriteTaskHandle == nullptr)
        xTaskCreatePinnedToCore(btWriteTask,                  // Function to call
                                "btWrite",                    // Just for humans
                                btWriteTaskStackSize,         // Stack Size
                                nullptr,                      // Task input parameter
                                settings.btWriteTaskPriority, // Priority
                                &btWriteTaskHandle,           // Task handle
                                taskCore(settings.btWriteTaskCore)); // Core where task should run
#endif
}

#if defined(COMPILE_BT) && BRIDGE_HAS_CLASSIC_BT

// Attempt to connect to a given MAC
// Returns true if successful
bool connectToDeviceMac(uint8_t *macAddress, int maxTries)
{
    if (settings.debugBluetooth == true)
        systemPrintf("Connecting to MAC: %s", stringMac(macAddress));

    ledState = LED_CONNECTING;
    btBusy = true; // end()/begin() below delete the SPP event group that bluetoothUpdate() polls

    for (int x = 0; x < maxTries; x++)
    {
        if (settings.debugBluetooth == true)
            systemPrintf("Try #%d\r\n", x + 1);

        bluetoothSerialSpp->end();

        // Start BT in master mode with the name '-Paired'
        if (bluetoothSerialSpp->begin(broadcastNamePaired, true, true, bluetoothBufferSize(settings.btRxSize, 4096),
                                      bluetoothBufferSize(settings.btTxSize, 512)) == false)
        {
            systemPrintln("An error occurred initializing Bluetooth in master mode");
            return (false);
        }

        bluetoothState = BT_NOTCONNECTED;

        // After discovery, if we immediately try to connect, it will always fail
        // If we wait 250ms, it works ~50% of the time, and usually connects on 2nd attempt
        delay(250);

        // remoteAddress, channel, sec_mask, role, connectTimeout
        if (bluetoothSerialSpp->connect(macAddress, 0, (ESP_SPP_SEC_ENCRYPT | ESP_SPP_SEC_AUTHENTICATE),
                                        ESP_SPP_ROLE_MASTER, settings.btConnectTimeoutMs) == true)
        {
            if (settings.debugBluetooth == true)
                systemPrintln("Connected!");

            btSppMaster = true;
            bluetoothState = BT_CONNECTED;
            btBusy = false;
            return (true);
        }
    }

    if (settings.debugBluetooth == true)
        systemPrintln("Failed to connect to paired device.");

    bluetoothSerialSpp->end(); // Release all resources
    btBusy = false;

    return (false);
}

// Attempt to connect to a given radio Name
// Returns true if successful
bool connectToDeviceName(char *deviceName, int maxTries)
{
    if (settings.debugBluetooth == true)
        systemPrintf("Connecting to name: %s", deviceName);

    ledState = LED_CONNECTING;
    btBusy = true;

    for (int x = 0; x < maxTries; x++)
    {
        if (settings.debugBluetooth == true)
            systemPrintf("Try #%d\r\n", x + 1);

        bluetoothSerialSpp->end();

        // Start BT in master mode with the name '-Paired'
        if (bluetoothSerialSpp->begin(broadcastNamePaired, true, true, bluetoothBufferSize(settings.btRxSize, 4096),
                                      bluetoothBufferSize(settings.btTxSize, 512)) == false)
        {
            systemPrintln("An error occurred initializing Bluetooth in master mode");
            return (false);
        }

        bluetoothState = BT_NOTCONNECTED;

        // After discovery, if we immediately try to connect, it will always fail
        // If we wait 250ms, it works ~50% of the time, and usually connects on 2nd attempt
        delay(250);

        // remoteName, scanTimeoutMs
        if (bluetoothSerialSpp->connect(String(deviceName), settings.btConnectTimeoutMs) == true)
        {
            if (settings.debugBluetooth == true)
                systemPrintln("Connected!");
            btSppMaster = true;
            btBusy = false;
            return (true);
        }
    }

    if (settings.debugBluetooth == true)
        systemPrintln("Failed to connect to paired device.");

    bluetoothSerialSpp->end(); // Release all resources
    btBusy = false;

    return (false);
}

// Call back for SPP events (Bluetooth task). Connect/disconnect handling runs in bluetoothUpdate().
void bluetoothCallback(esp_spp_cb_event_t event, esp_spp_cb_param_t *param)
{
    if ((event == ESP_SPP_SRV_OPEN_EVT) || (event == ESP_SPP_OPEN_EVT) || (event == ESP_SPP_CLOSE_EVT))
        btLinkEvent = true;
}

#else // !(COMPILE_BT && BRIDGE_HAS_CLASSIC_BT)

bool connectToDeviceMac(uint8_t *macAddress, int maxTries)
{
    systemPrintln("Classic Bluetooth not available.");
    return (false);
}

bool connectToDeviceName(char *deviceName, int maxTries)
{
    systemPrintln("Classic Bluetooth not available.");
    return (false);
}

#endif // COMPILE_BT && BRIDGE_HAS_CLASSIC_BT

//----------------------------------------
// Link state
//----------------------------------------

bool bluetoothSppConnected()
{
#if defined(COMPILE_BT) && BRIDGE_HAS_CLASSIC_BT
    return (bluetoothSerialSpp != nullptr) && btUsesSpp() && bluetoothSerialSpp->connected();
#else
    return (false);
#endif
}

bool bluetoothBleConnected()
{
#ifdef COMPILE_BT
    return (bluetoothSerialBle != nullptr) && btUsesBle() && bluetoothSerialBle->connected();
#else
    return (false);
#endif
}

// Apply connect/disconnect events and keep paired links up. Called from loop().
void bluetoothUpdate()
{
#ifdef COMPILE_BT
#if BRIDGE_HAS_CLASSIC_BT
    // Pairing code not confirmed in time
    if (btPairingConfirmPending && (millis() - btPairingConfirmStart_ms > btPairingConfirmTimeout_ms))
        bluetoothPairingConfirm(false);
#endif

    if ((bluetoothState == BT_OFF) || (btBusy == true))
        return;

    static uint32_t lastCheck = 0;
    if ((btLinkEvent == false) && (millis() - lastCheck < 100))
        return;
    btLinkEvent = false;
    lastCheck = millis();

    bool sppLinked = bluetoothSppConnected();
    bool bleLinked = bluetoothBleConnected();
    bool linked = sppLinked || bleLinked;

    // BT_PAIRING: the discoverable unit is waiting for the other bridge. Its connection ends pairing.
    if (((bluetoothState == BT_NOTCONNECTED) || (bluetoothState == BT_PAIRING)) && linked)
    {
        if (settings.debugBluetooth)
            systemPrintf("BT client connected (%s%s%s)\r\n", sppLinked ? "SPP" : "",
                         (sppLinked && bleLinked) ? "+" : "", bleLinked ? "BLE" : "");

        // SPP-only units rename to *-Connected (BlueSMiRF behavior). Not in dual mode: BLE shares the name.
        if ((btActiveType == BLUETOOTH_RADIO_SPP) && (btSppMaster == false) && (bluetoothState != BT_PAIRING))
        {
            if (bluetoothSetBroadcastName(broadcastNameConnected) == false)
                systemPrintln("An error occurred renaming Bluetooth");
        }

        bluetoothState = BT_CONNECTED;
        if (ledState != LED_CONFIG)
            ledState = LED_CONNECTED;
        else
            oldLedState = LED_CONNECTED; // Restore to connected when command mode ends
    }
    else if ((bluetoothState == BT_CONNECTED) && !linked)
    {
        if (settings.debugBluetooth)
            systemPrintln("BT client disconnected");

        // Rename the device to default broadcast name (a unit that connected to its paired mate keeps '-Paired')
        if ((btActiveType == BLUETOOTH_RADIO_SPP) && (btSppMaster == false))
        {
            if (bluetoothSetBroadcastName(broadcastName) == false)
                systemPrintln("An error occurred renaming Bluetooth");
        }

        btPrintEcho = false;
        btPrintEchoExit = true; // Force exit command mode
        printEndpoint = PRINT_ENDPOINT_SERIAL;

        bluetoothState = BT_NOTCONNECTED;
        ledState = LED_NOTCONNECTED;
        btLastReconnectAttempt_ms = millis();
    }

#if BRIDGE_HAS_CLASSIC_BT
    // A unit paired to another bridge reconnects on its own when the link drops (same steps as at power-up)
    if (btSppMaster && (bluetoothState == BT_NOTCONNECTED) &&
        (millis() - btLastReconnectAttempt_ms > btReconnectInterval_ms))
    {
        if (settings.debugBluetooth)
            systemPrintln("Reconnecting to paired device");

        bool connected = false;
        if (deviceIsPairedMac())
            connected = connectToDeviceMac(settings.btPairedMac, 1);
        else if (deviceIsPairedName())
            connected = connectToDeviceName(settings.btPairedName, 1);

        if (connected == true)
        {
            bluetoothStartTasks(); // Re-register the SPP callback on the restarted stack
            bluetoothSetBroadcastName(broadcastNamePaired);
            bluetoothState = BT_CONNECTED;
            ledState = LED_CONNECTED;
        }
        else
        {
            // connectToDevice*() released the stack: listen again so the mate can reach us
            bluetoothSetBroadcastName(broadcastNamePaired);
            bluetoothStartTasks();
            bluetoothState = BT_NOTCONNECTED;
            ledState = LED_NOTCONNECTED;
        }
        btLastReconnectAttempt_ms = millis();
        btLinkEvent = true; // Re-evaluate state now
    }
#endif
#endif // COMPILE_BT
}

// ATH: drop all Bluetooth clients
void bluetoothDisconnectAll()
{
#ifdef COMPILE_BT
    if (bluetoothBleConnected())
    {
        bluetoothSerialBle->flush(); // Hand the "OK" to the library
        delay(250); // BleBufferedSerial sends one queued packet per 20 ms (queue of 10); NimBLE: radio queue
    }
#if BRIDGE_HAS_CLASSIC_BT
    if (bluetoothSppConnected())
        bluetoothSerialSpp->disconnect();
#endif
    if (bluetoothBleConnected())
        bluetoothSerialBle->disconnect();
    btLinkEvent = true;
#endif
}

// ATK: forget all bonded (paired) hosts. Classic bonds are stored by Bluedroid in NVS.
void bluetoothForgetPairings()
{
#if defined(COMPILE_BT) && BRIDGE_HAS_CLASSIC_BT
    if (btUsesSpp() && (bluetoothSerialSpp != nullptr))
    {
        int count = bluetoothSerialSpp->getNumberOfBondedDevices();
        bluetoothSerialSpp->deleteAllBondedDevices();
        systemPrintf("Removed %d bonded Bluetooth device(s)\r\n", count);
        return;
    }
#endif
    systemPrintln("No Classic Bluetooth bonds (BLE uses no bonding)");
}

// This function stops BT so that it can be restarted later
// It also releases as much system resources as possible so that WiFi/caster is more stable
void bluetoothStop()
{
#ifdef COMPILE_BT
    if (bluetoothState == BT_NOTCONNECTED || bluetoothState == BT_CONNECTED)
    {
        // Stop tasks first so nothing writes to a stopped transport
        if (btReadTaskHandle != nullptr)
        {
            vTaskDelete(btReadTaskHandle);
            btReadTaskHandle = nullptr;
        }
        if (btWriteTaskHandle != nullptr)
        {
            vTaskDelete(btWriteTaskHandle);
            btWriteTaskHandle = nullptr;
        }

        if (bluetoothSerialBle != nullptr)
        {
            bluetoothSerialBle->flush();
            bluetoothSerialBle->end(); // Drops the client, stops advertising
        }
#if BRIDGE_HAS_CLASSIC_BT
        if (bluetoothSerialSpp != nullptr)
        {
            bluetoothSerialSpp->register_callback(nullptr);
            bluetoothSerialSpp->flush();      // Complete any transfers
            bluetoothSerialSpp->disconnect(); // Drop any clients
            bluetoothSerialSpp->end();        // Releases significant RAM
        }
#endif

        if (settings.debugBluetooth)
            systemPrintln("Bluetooth turned off");

        bluetoothState = BT_OFF;
        reportHeapNow();
    }
#endif // COMPILE_BT
}

// Return the Bluetooth state
byte bluetoothGetState()
{
#ifdef COMPILE_BT
    return bluetoothState;
#else  // COMPILE_BT
    return BT_OFF;
#endif // COMPILE_BT
}

//----------------------------------------
// Data path. BLE gets read priority (as in RTK Everywhere); writes go to every connected transport.
//----------------------------------------

// Read data from the Bluetooth device
int bluetoothRead(uint8_t *buffer, int length)
{
#ifdef COMPILE_BT
    if ((bluetoothSerialBle != nullptr) && (bluetoothSerialBle->available() > 0))
        return bluetoothSerialBle->readBytes(buffer, length);
#if BRIDGE_HAS_CLASSIC_BT
    if (bluetoothSerialSpp != nullptr && btUsesSpp())
        return bluetoothSerialSpp->readBytes(buffer, length);
#endif
#endif // COMPILE_BT
    return 0;
}

// Read data from the Bluetooth device
uint8_t bluetoothRead()
{
#ifdef COMPILE_BT
    if ((bluetoothSerialBle != nullptr) && (bluetoothSerialBle->available() > 0))
        return bluetoothSerialBle->read();
#if BRIDGE_HAS_CLASSIC_BT
    if (bluetoothSerialSpp != nullptr && btUsesSpp())
        return bluetoothSerialSpp->read();
#endif
#endif // COMPILE_BT
    return 0;
}

// Determine if data is available
bool bluetoothDataAvailable()
{
#ifdef COMPILE_BT
    if ((bluetoothSerialBle != nullptr) && (bluetoothSerialBle->available() > 0))
        return (true);
#if BRIDGE_HAS_CLASSIC_BT
    if ((bluetoothSerialSpp != nullptr) && btUsesSpp() && (bluetoothSerialSpp->available() > 0))
        return (true);
#endif
#endif // COMPILE_BT
    return false;
}

// Write data to the Bluetooth device
// SPP: every byte is delivered while the link is up (the call waits for the radio, which backs up the serial
// buffers and, with flow control, RTS).
// BLE on Bluedroid (ESP32_BleSerial BleBufferedSerial): one write per frame; the library queues or drops by its own
// rules (docs/BLUETOOTH.md). BLE on NimBLE (NimBLEStreamServer): write() returns the bytes the stream accepted, so the
// rest of the frame is kept and retried while the client stays subscribed (backpressure). Bytes a BLE library did not
// take are counted in bleDroppedBytes (ATI).
int bluetoothWrite(const uint8_t *buffer, int length)
{
#ifdef COMPILE_BT
    // BLE write does not handle 0 length requests correctly
    if (length <= 0)
        return 0;

    bool sppLinked = bluetoothSppConnected();
    bool bleLinked = bluetoothBleConnected();

    int written = 0;
#if BRIDGE_HAS_CLASSIC_BT
    if (sppLinked)
        written = bluetoothWriteAll(bluetoothSerialSpp, buffer, length); // SPP sets the pace in SPP+BLE mode
#endif
    if (bleLinked)
    {
        int bleWritten = bluetoothBleWrite(buffer, length);
        if (bleWritten < length)
            bleDroppedBytes += length - bleWritten;
        if (bleWritten > written)
            written = bleWritten;
    }
    return written;
#endif // COMPILE_BT
    return 0;
}

#ifdef COMPILE_BT
// Hand one frame to the BLE library (see bluetoothWrite)
int bluetoothBleWrite(const uint8_t *buffer, int length)
{
    if (bleActiveStack != BLE_STACK_NIMBLE)
        return bluetoothSerialBle->write(buffer, length);

    int sent = 0;
    while ((sent < length) && bluetoothSerialBle->readyForData())
    {
        size_t accepted = bluetoothSerialBle->write(&buffer[sent], length - sent);
        if (accepted == 0)
            vTaskDelay(1); // Stream buffer full: retry the rest while the client is subscribed
        sent += accepted;
    }
    return sent;
}
#endif

#ifdef COMPILE_BT
// Keep writing until everything is queued or the link drops
int bluetoothWriteAll(BTSerialInterface *link, const uint8_t *buffer, int length)
{
    int sent = 0;
    while ((sent < length) && link->connected())
    {
        size_t written = link->write(&buffer[sent], length - sent);
        if (written == 0)
            vTaskDelay(1); // Transport waited and timed out, try again while the link is up
        sent += written;
    }
    return sent;
}
#endif

// Write data to the Bluetooth device
int bluetoothWrite(uint8_t value)
{
    return bluetoothWrite(&value, 1);
}

// Flush Bluetooth device
void bluetoothFlush()
{
#ifdef COMPILE_BT
    if (bluetoothSerialBle != nullptr && btUsesBle())
        bluetoothSerialBle->flush();
#if BRIDGE_HAS_CLASSIC_BT
    if (bluetoothSerialSpp != nullptr && btUsesSpp())
        bluetoothSerialSpp->flush();
#endif
#endif // COMPILE_BT
}

//----------------------------------------
// Status (ATI)
//----------------------------------------

void bluetoothPrintStatus()
{
    systemPrintf("Bluetooth: %s (AT-BluetoothType=%d", bluetoothTypeName(btActiveType), settings.btType);
    if (btActiveType != settings.btType)
        systemPrint(", adjusted for this chip/pairing");
    systemPrintln(")");
#ifdef COMPILE_BT
    if (btActiveType == BLUETOOTH_RADIO_OFF)
        return;

    systemPrintf("  Name: %s  MAC: %s\r\n", broadcastName, stringMac(btMACAddress));
    systemPrintf("  State: %s\r\n", (bluetoothState == BT_CONNECTED)     ? "Connected"
                                     : (bluetoothState == BT_PAIRING)    ? "Pairing"
                                     : (bluetoothState == BT_NOTCONNECTED) ? "Waiting for connection"
                                                                           : "Off");
#if BRIDGE_HAS_CLASSIC_BT
    if (btUsesSpp())
        systemPrintf("  SPP: %s%s  Pairing mode: %s\r\n", bluetoothSppConnected() ? "connected" : "not connected",
                     btSppMaster ? " (master to paired unit)" : "",
                     (settings.btPairingMode == BT_PAIRING_CONFIRM_BUTTON) ? "confirm with PAIR button"
                                                                           : "Just Works + PIN");
#endif
#if BRIDGE_HAS_BLUEDROID && BRIDGE_HAS_NIMBLE
    if ((settings.bleStack == BLE_STACK_NIMBLE) && (bleActiveStack != BLE_STACK_NIMBLE))
    {
        // Saved settings that select NimBLE at the next boot are pending, not ignored
        if (bridge::bleStackFor(settings.btType, settings.bleStack, true, true) == BLE_STACK_NIMBLE)
            systemPrintln("  AT-BleStack=1 (NimBLE) takes effect after a restart (ATZ)");
        else
            systemPrintln("  AT-BleStack=1 (NimBLE) is ignored: NimBLE runs only in BLE-only mode (AT-BluetoothType=1)");
    }
#endif
    if (btUsesBle() && (bluetoothSerialBle != nullptr))
    {
        bluetoothSerialBle->printStatus();
        systemPrintf("  BLE bytes not accepted by the library: %lu\r\n", (unsigned long)bleDroppedBytes);
    }
#endif
}

//----------------------------------------
// MAC helpers
//----------------------------------------

// Break string MAC into six uint_8's
// Convert "94:e6:86:b6:89:0a" to {0x94, 0xE6, 0x86, 0xB6, 0x89, 0x0A}
// Based on https://forum.arduino.cc/t/conversion-of-mac-addresses-string-to-uint8-t-array-for-esp-now/857512/5
void convertMac(char *charMac, uint8_t *convertedMac)
{
    for (int i = 0; i < 6; ++i)
    {
        int idx = i * 3;
        unsigned int value = 0;
        sscanf(charMac + idx, "%02x", &value);
        convertedMac[i] = (uint8_t)value;
    }
}

// Pretty print a uint_8 array to MAC
// Returns one of four static buffers (the previous version leaked a malloc on every call)
char *stringMac(uint8_t *macAddress)
{
    static char strings[4][sizeof("00:00:00:00:00:00")];
    static uint8_t next = 0;
    char *str = strings[next];
    next = (next + 1) % 4;
    snprintf(str, sizeof(strings[0]), "%02X:%02X:%02X:%02X:%02X:%02X", macAddress[0], macAddress[1], macAddress[2],
             macAddress[3], macAddress[4], macAddress[5]);
    return str;
}

// If we have a valid MAC, return true
// Used to enter connect mode at power-up
bool deviceIsPairedMac()
{
    // Check that the MAC is > 0
    for (int x = 0; x < 6; x++)
    {
        if (settings.btPairedMac[x] > 0)
            return (true);
    }

    return (false);
}

// If we have a valid Name, return true
// Used to enter connect mode at power-up
bool deviceIsPairedName()
{
    // Check that the Name is longer than 0
    if (strlen(settings.btPairedName) > 0)
        return (true);

    return (false);
}

//----------------------------------------
// Bridge-to-bridge pairing (Classic only). Interoperates with stock SparkFun BlueSMiRF v2 units: every board
// advertises 'BlueSMiRF-XXXX-Pairing' while discoverable and looks for 'BlueSMiRF...-Pairing'.
//----------------------------------------

// Look for devices called "BlueSMiRF-Pairing"
// Return true if MAC address has been obtained/stored
bool scanForFriendlyDevices(uint16_t maxScanTimeMs)
{
#if defined(COMPILE_BT) && BRIDGE_HAS_CLASSIC_BT
    // Select Bluetooth setup
    if (btActiveType == BLUETOOTH_RADIO_OFF)
        return (false);
    else if (btUsesSpp() == false)
    {
        systemPrintln("Discover not supported in BLE mode.");
        return (false);
    }
    if (bluetoothSerialSpp == nullptr)
        bluetoothSerialSpp = new BTClassicSerial();

    friendlyDeviceFound = false;

    // Prep LED values for fading
    statusLedBrightness = 0;
    statusFadeAmount = startingFadeAmount;
    ledState = LED_SCANNING;

    if (settings.debugBluetooth == true)
        systemPrintln("Starting discover process");

    if (bluetoothSerialSpp->discoverAsync(btAdvertisedDeviceFound) == false)
    {
        systemPrintln("Error starting discoverAsync");
    }
    else
    {
        // Allow for devices to be found. 2s works, but should probably be longer like 5 or 8 seconds.
        for (int x = 0; x < maxScanTimeMs; x++)
        {
            if (friendlyDeviceFound == true)
            {
                if (settings.debugBluetooth == true)
                    systemPrintf("Friendly device found in %dms\r\n", x);
                break;
            }
            delay(1);
        }

        bluetoothSerialSpp->discoverAsyncStop();
    }

    return (friendlyDeviceFound);
#else
    systemPrintln("Classic Bluetooth not available");
    return (false);
#endif
}

#if defined(COMPILE_BT) && BRIDGE_HAS_CLASSIC_BT

// The remote device will advertise as 'BlueSMiRF-ABCD-Pairing' during pairing discovery mode
// Look for BlueSMiRF and -Pairing in a name
void btAdvertisedDeviceFound(BTAdvertisedDevice *pDevice)
{
    if (settings.debugBluetooth == true)
        systemPrintf("Found a device Name: %s\n\r", pDevice->getName().c_str());

    char search1[] = "BlueSMiRF";
    char search2[] = "-Pairing";

    char *ptr = strstr(pDevice->getName().c_str(), search1);

    if (ptr != NULL) // Found first search
    {
        char *ptr2 = strstr(pDevice->getName().c_str(), search2);

        if (ptr2 != NULL) // Found
        {
            // Convert "94:e6:86:b6:89:0a" to {0x94, 0xE6, 0x86, 0xB6, 0x89, 0x0A}
            convertMac((char *)pDevice->getAddress().toString().c_str(), settings.btPairedMac);

            recordSystemSettings(); // Store this MAC

            if (settings.debugBluetooth == true)
                systemPrintf("Found a friendly device MAC: %s", stringMac(settings.btPairedMac));

            friendlyDeviceFound = true; // Indicate we can stop scanning
        }
    }
}

#endif

// Restart Bluetooth and broadcast as "BlueSMiRF-Pairing" so that this unit
// can be discovered
void becomeDiscoverable()
{
#if defined(COMPILE_BT) && BRIDGE_HAS_CLASSIC_BT
    // Select Bluetooth setup
    if (btActiveType == BLUETOOTH_RADIO_OFF)
        return;
    else if (btUsesSpp() == false)
    {
        systemPrintln("Discoverable not supported in BLE mode.");
        return;
    }

    // Prep LED values for fading
    connectLedBrightness = 0;
    connectFadeAmount = startingFadeAmount;
    ledState = LED_DISCOVERABLE;

    btBusy = true; // The stack restarts below
    bluetoothSerialSpp->end();

    char broadcastNamePairing[50] = "";

    // During discovery, broadcast as 'BlueSMiRF-BC61-Pairing', regardless of nickname setting or board,
    // so stock SparkFun BlueSMiRF units find us
    snprintf(broadcastNamePairing, sizeof(broadcastNamePairing), "BlueSMiRF-%02X%02X-Pairing", btMACAddress[4],
             btMACAddress[5]);

    // Move to passive mode with buffers
    bluetoothSetBroadcastName(broadcastNamePairing);

    // The SPP callback and bridge tasks must exist so the other bridge's connection ends pairing (bluetoothUpdate)
    bluetoothStartTasks();
    btBusy = false;

    if (settings.debugBluetooth == true)
        systemPrintf("Device now discoverable as %s\r\n", broadcastNamePairing);

#else
    ledState = LED_OFF;
    return;
#endif
}

// ATP / PAIR button (3 s hold): start bridge-to-bridge pairing.
// Discovery cannot start after the stack has connected (https://github.com/espressif/arduino-esp32/issues/8448), and
// pairing runs Classic only, so in those cases set a flag and reboot into pairing.
void bluetoothRequestPairing()
{
    if (btActiveType == BLUETOOTH_RADIO_OFF)
        return;
    if (btUsesSpp() == false)
    {
        systemPrintln("Pairing not supported in BLE mode.");
        return;
    }

    if ((bluetoothConnected() == true) || (btActiveType == BLUETOOTH_RADIO_SPP_AND_BLE))
    {
        if (settings.debugBluetooth == true)
        {
            systemPrintln("Reset for pairing work around");
            delay(50); // Allow print to finish
        }
        settings.btPairOnStartup = true;
        recordSystemSettings();
        systemFlush();
        ESP.restart();
    }

    bluetoothBeginPairing();
}

// Start the pairing process
// Scan for friendly devices
// If one is found, initiate a connection
// If one is not found, become discoverable
void bluetoothBeginPairing()
{
    bluetoothState = BT_PAIRING;

    // Look for devices called "BlueSMiRF-Pairing"
    // Return true if MAC address has been obtained/stored
    if (scanForFriendlyDevices(2000) == true)
    {
        // We have a MAC address, restart Bluetooth and it will use it
        bluetoothBegin();
    }
    else
    {
        becomeDiscoverable();
    }
}

// Returns true if a connection is open
// (Previously tested '#ifdef BT_COMPILE', a macro that is never defined, so it always returned false.)
bool bluetoothConnected()
{
    return (bluetoothSppConnected() || bluetoothBleConnected());
}
