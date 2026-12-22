// If we are printing to all endpoints, BT gets priority
int systemAvailable()
{
    if (printEndpoint == PRINT_ENDPOINT_BLUETOOTH || printEndpoint == PRINT_ENDPOINT_ALL)
        return (bluetoothDataAvailable());
    return (SerialBridge.available());
}

// If we are printing to all endpoints, BT gets priority
int systemRead()
{
    if (printEndpoint == PRINT_ENDPOINT_BLUETOOTH || printEndpoint == PRINT_ENDPOINT_ALL)
        return (bluetoothRead());
    return (SerialBridge.read());
}

// Enable printfs to various endpoints
// https://stackoverflow.com/questions/42131753/wrapper-for-printf
void systemPrintf(const char *format, ...)
{
    va_list args;
    va_start(args, format);

    va_list args2;
    va_copy(args2, args);
    char buf[vsnprintf(nullptr, 0, format, args) + sizeof("\r\n")];

    vsnprintf(buf, sizeof buf, format, args2);

    // Add CR+LF
    buf[sizeof(buf) - 3] = '\r';
    buf[sizeof(buf) - 2] = '\n';
    buf[sizeof(buf) - 1] = '\0';

    systemWrite((const uint8_t *)buf, strlen(buf));

    va_end(args);
    va_end(args2);
}

// Move a buffer of the specified length to the serialTransmitBuffer
void systemWrite(const uint8_t *buffer, uint16_t length)
{
    if (serialTransmitBuffer == nullptr)
    {
        // Print direct to serial port, don't use systemPrint
        SerialBridge.println("serialTransmitBuffer not malloc'd");
        return;
    }

    for (uint16_t x = 0; x < length; x++)
        serialAddToOutputBuffer(buffer[x]); // Add data to serialTransmitBuffer
}

void systemWrite(uint8_t value)
{
    serialAddToOutputBuffer(value); // Add data to serialTransmitBuffer
}

void systemPrint(const char *string)
{
    systemWrite((const uint8_t *)string, strlen(string));
}

// Print a floating point value with a specified number of decimal places
void systemPrint(float value, uint8_t decimals)
{
    char temp[20];
    sprintf(temp, "%.*f", decimals, value);
    systemPrint(temp);
}

// Print an 8-bit value as HEX or decimal
void systemPrint(uint8_t value, uint8_t printType)
{
    char temp[20];

    if (printType == HEX)
        sprintf(temp, "%02X", value);
    else if (printType == DEC)
        sprintf(temp, "%d", value);

    systemPrint(temp);
}

// Print an integer value
void systemPrint(int value)
{
    char temp[20];
    sprintf(temp, "%d", value);
    systemPrint(temp);
}

// Print a string with a carriage return and linefeed
void systemPrintln(const char *value)
{
    systemPrint(value);
    systemPrint((const char *)"\r\n");
}

// Print a carriage return and linefeed
void systemPrintln()
{
    systemPrint((const char *)"\r\n");
}

// Begin the Preferences library and load the current settings in RAM from NVM
// NVM written by SparkFun BlueSMiRF-v2 v1.x (SettingsV1 layout) is migrated, so an update keeps the user's settings.
void loadSettings()
{
    systemSettings.begin("settings"); // Start the preferences library, working within a namespace called settings

    size_t storedLength = systemSettings.getBytesLength("settingsStruct");

    if (storedLength == 0) // Check if the NVM is blank
    {
        // Use the default constructors for settings
        recordSystemSettings();
    }
    else if (storedLength == sizeof(Settings))
    {
        Settings *stored = new Settings;
        systemSettings.getBytes("settingsStruct", stored, sizeof(Settings)); // Load NVM into a temporary struct
        settings = *stored;                                                  // Copy settings into global
        delete stored;
    }
    else if (storedLength == sizeof(SettingsV1))
    {
        SettingsV1 *old = new SettingsV1;
        systemSettings.getBytes("settingsStruct", old, sizeof(SettingsV1));
        migrateSettingsV1(old, &settings);
        delete old;
        recordSystemSettings();

        // We can't use systemPrints here because we haven't malloc'd the buffers yet
        SerialBridge.println("Settings migrated from firmware v1.x");
    }
    else
    {
        // Use the default constructors for settings
        recordSystemSettings();

        // We can't use systemPrints here because we haven't malloc'd the buffers yet
        SerialBridge.printf("NVM was incorrect length! Sizeof(Settings): %d systemSettings.getBytesLength: %d. Settings "
                            "are now default\r\n",
                            sizeof(Settings), storedLength);
    }
}

// Copy every v1 field; new fields keep their defaults. btType keeps its stored value (SPP stays SPP).
void migrateSettingsV1(const SettingsV1 *old, Settings *now)
{
    *now = Settings(); // Defaults for everything added since v1

    now->btConnectRetries = old->btConnectRetries;
    now->btConnectTimeoutMs = old->btConnectTimeoutMs;
    now->btEscapeCharacter = old->btEscapeCharacter;
    memcpy(now->btNickname, old->btNickname, sizeof(now->btNickname));
    memcpy(now->btPairedMac, old->btPairedMac, sizeof(now->btPairedMac));
    memcpy(now->btPairedName, old->btPairedName, sizeof(now->btPairedName));
    now->btPairOnStartup = old->btPairOnStartup;
    memcpy(now->btPin, old->btPin, sizeof(now->btPin));
    now->btReadTaskCore = old->btReadTaskCore;
    now->btReadTaskPriority = old->btReadTaskPriority;
    now->btRxSize = old->btRxSize;
    now->btTimeout = old->btTimeout;
    now->btTxSize = old->btTxSize;
    now->btType = old->btType;
    now->btWriteTaskCore = old->btWriteTaskCore;
    now->btWriteTaskPriority = old->btWriteTaskPriority;

    now->flowControl = old->flowControl;
    now->invertCts = old->invertCts;
    now->invertRts = old->invertRts;
    now->serialPartialFrameTimeoutMs = old->serialPartialFrameTimeoutMs;
    now->rtsStartSendingPercent = old->rtsStartSendingPercent;
    now->serialReceiveBufferSize = old->serialReceiveBufferSize;
    now->rtsStopSendingPercent = old->rtsStopSendingPercent;
    now->baudRate = old->baudRate;
    now->serialTransmitBufferSize = old->serialTransmitBufferSize;
    now->uartReceiveBufferSize = old->uartReceiveBufferSize;
    now->serialRxFullThreshold = old->serialRxFullThreshold;
    now->serialTimeout = old->serialTimeout;
    now->serialReadTaskPriority = old->serialReadTaskPriority;
    now->serialReadTaskCore = old->serialReadTaskCore;
    now->serialWriteTaskPriority = old->serialWriteTaskPriority;
    now->serialWriteTaskCore = old->serialWriteTaskCore;

    now->escapeCharacter = old->escapeCharacter;
    now->maxEscapeCharacters = old->maxEscapeCharacters;
    now->ledStyle = old->ledStyle;
    now->maxCommandTime_ms = old->maxCommandTime_ms;
    now->minEscapeTime_ms = old->minEscapeTime_ms;
    now->psramThreshold = old->psramThreshold;
    memcpy(now->wifiSsid, old->wifiSsid, sizeof(now->wifiSsid));
    memcpy(now->wifiPassword, old->wifiPassword, sizeof(now->wifiPassword));

    now->debugSerial = old->debugSerial;
    now->debugBluetooth = old->debugBluetooth;
    now->enableHeapReport = old->enableHeapReport;
}

// Single-core chips (ESP32-C3/C6) only have core 0
BaseType_t taskCore(uint8_t requestedCore)
{
#if CONFIG_FREERTOS_UNICORE
    return 0;
#else
    return (requestedCore > 1) ? 1 : requestedCore;
#endif
}

// Allocator used by the RTK Everywhere BluetoothSerial copy (src/BluetoothSerial): prefer PSRAM, else internal RAM.
// RTK Everywhere provides these in System.ino; the names are kept so the library copy stays unmodified.
void *rtkMalloc(size_t sizeInBytes, const char *text)
{
    void *data = nullptr;
    if (ESP.getPsramSize() > 0)
        data = heap_caps_malloc(sizeInBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (data == nullptr)
        data = heap_caps_malloc(sizeInBytes, MALLOC_CAP_8BIT);
    if ((data == nullptr) && (settings.debugBluetooth == true))
        SerialBridge.printf("Failed to allocate %d bytes for %s\r\n", sizeInBytes, text);
    return data;
}

void rtkFree(void *data, const char *text)
{
    free(data);
}

void recordSystemSettings()
{
    settings.length = sizeof(Settings);
    systemSettings.putBytes("settingsStruct", &settings, sizeof(Settings)); // Write current settings to NVM
}

// Set setting struct to the default settings
// Settings struct is not recorded to NVM here
void factoryDefaults()
{
    Settings *defaultSettings = new Settings;
    memcpy(&settings, defaultSettings, sizeof(Settings));
    delete defaultSettings;
}

void clearSerialBuffer()
{
    systemFlush();
    delay(20);
    while (systemAvailable() > 0)
        systemRead(); // Clear buffer
}

// Gathers raw characters from user until \n or \r is received
// Handles backspace
// Used for raw mixed entry (SSID, pws, etc)
// Used by other menu input methods that use sscanf
// Returns INPUT_RESPONSE_TIMEOUT, INPUT_RESPONSE_OVERFLOW, INPUT_RESPONSE_EMPTY, or INPUT_RESPONSE_VALID
InputResponse getString(char *userString, uint8_t stringSize)
{
    clearSerialBuffer();

    long startTime = millis();
    uint8_t spot = 0;

    while ((millis() - startTime) / 1000 <= menuTimeout)
    {
        delay(1); // Yield to processor

        // Get the next input character
        while (SerialBridge.available() > 0)
        {
            byte incoming = SerialBridge.read();

            if ((incoming == '\r') || (incoming == '\n'))
            {
                systemPrintln();         // Echo
                userString[spot] = '\0'; // Null terminate

                if (spot == 0)
                    return INPUT_RESPONSE_EMPTY;

                return INPUT_RESPONSE_VALID;
            }
            else
            {
                SerialBridge.write(incoming); // Echo

                userString[spot++] = incoming;
                if (spot == (stringSize - 1)) // Leave room for termination
                    return INPUT_RESPONSE_OVERFLOW;
            }
        }
    }

    return INPUT_RESPONSE_TIMEOUT;
}

// Gets a single character or number (0-32) from the user. Negative numbers become the positive equivalent.
// Numbers larger than 32 are allowed but will be confused with characters: ie, 74 = 'J'.
// Returns 255 if timeout
// Returns 0 if no data, only carriage return or newline
byte getCharacterNumber()
{
    char userEntry[50]; // Allow user to enter more than one char. sscanf will remove extra.
    int userByte = 0;

    InputResponse response = getString(userEntry, sizeof(userEntry));
    if (response == INPUT_RESPONSE_VALID)
    {
        int filled = sscanf(userEntry, "%d", &userByte);
        if (filled == 0) // Not a number
            sscanf(userEntry, "%c", (byte *)&userByte);
        else
        {
            if (userByte == 255)
                userByte = 0; // Not allowed
            else if (userByte > 128)
                userByte *= -1; // Drop negative sign
        }
    }
    else if (response == INPUT_RESPONSE_TIMEOUT)
    {
        systemPrintln("\r\nNo user response - Do you have line endings turned on?");
        userByte = INPUT_RESPONSE_GETCHARACTERNUMBER_TIMEOUT; // Timeout
    }
    else if (response == INPUT_RESPONSE_EMPTY)
    {
        userByte = 0; // Empty
    }

    return userByte;
}

// Get a long int from user, uses sscanf to obtain 64-bit int
// Returns INPUT_RESPONSE_GETNUMBER_EXIT if user presses 'x' or doesn't enter data
// Returns INPUT_RESPONSE_GETNUMBER_TIMEOUT if input times out
long getNumber()
{
    char userEntry[50]; // Allow user to enter more than one char. sscanf will remove extra.
    long userNumber = 0;

    InputResponse response = getString(userEntry, sizeof(userEntry));
    if (response == INPUT_RESPONSE_VALID)
    {
        if (strcmp(userEntry, "x") == 0 || strcmp(userEntry, "X") == 0)
            userNumber = INPUT_RESPONSE_GETNUMBER_EXIT;
        else
            sscanf(userEntry, "%ld", &userNumber);
    }
    else if (response == INPUT_RESPONSE_TIMEOUT)
    {
        systemPrintln("\r\nNo user response - Do you have line endings turned on?");
        userNumber = INPUT_RESPONSE_GETNUMBER_TIMEOUT; // Timeout
    }
    else if (response == INPUT_RESPONSE_EMPTY)
    {
        userNumber = INPUT_RESPONSE_GETNUMBER_EXIT; // Empty
    }

    return userNumber;
}

// Gets a double (float) from the user
// Returns INPUT_RESPONSE_GETNUMBER_TIMEOUT for timeout and 0 for empty response
double getDouble()
{
    char userEntry[50];
    double userFloat = 0.0;

    InputResponse response = getString(userEntry, sizeof(userEntry));
    if (response == INPUT_RESPONSE_VALID)
    {
        if (strcmp(userEntry, "x") == 0 || strcmp(userEntry, "X") == 0)
            userFloat = INPUT_RESPONSE_GETNUMBER_EXIT;
        else
            sscanf(userEntry, "%lf", &userFloat);
    }
    else if (response == INPUT_RESPONSE_TIMEOUT)
    {
        systemPrintln("No user response - Do you have line endings turned on?");
        userFloat = INPUT_RESPONSE_GETNUMBER_TIMEOUT;
    }
    else if (response == INPUT_RESPONSE_EMPTY)
    {
        userFloat = 0.0;
    }

    return userFloat;
}

// Option not known
void printUnknown(uint8_t unknownChoice)
{
    systemPrint("Unknown choice: ");
    SerialBridge.write(unknownChoice);
    systemPrintln();
}

void printUnknown(int unknownValue)
{
    systemPrint("Unknown value: ");
    systemPrint((uint8_t)unknownValue, DEC);
    systemPrintln();
}

// Case independent string comparison
int stricmp(const char *str1, const char *str2)
{
    char char1;
    char char2;

    // Do a case insensitive comparison between the two strings
    do
    {
        char1 = toupper(*str1++);
        char2 = toupper(*str2++);
    } while (char1 && (char1 == char2));

    // Return the difference between the two strings
    return char1 - char2;
}

// Case independent string comparison with specified maximum length
int strnicmp(const char *str1, const char *str2, int length)
{
    char char1;
    char char2;

    // Do a case insensitive comparison between the two strings
    do
    {
        char1 = toupper(*str1++);
        char2 = toupper(*str2++);
    } while (char1 && (char1 == char2) && --length);

    // Return the difference between the two strings
    return char1 - char2;
}

// Ensure all serial output has been transmitted, FIFOs are empty
void systemFlush()
{
    // Wait for btWriteTask task to clear serialReceiveBuffer
    if (bluetoothState == BT_CONNECTED)
    {
        if (settings.debugBluetooth == true)
            SerialBridge.println("Flushing Bluetooth characters");

        // This pushes the data to the Bluetooth radio, but there
        // may be a time delay for the radio to complete sending it out.
        // This is important if a system reset is about to be issued
        while (availableRXBytes() > 0)
            delay(1);

        bluetoothFlush();

        delay(50); // Allow Bluetooth stack to transmit waiting data
    }

    // Wait for serialWriteTask task to clear serialTransmitBuffer
    while (availableTXBytes() > 0)
        delay(1);

    if (printEndpoint == PRINT_ENDPOINT_ALL)
    {
        SerialBridge.flush();
        bluetoothFlush();
    }
    else if (printEndpoint == PRINT_ENDPOINT_BLUETOOTH)
        bluetoothFlush();
    else
        SerialBridge.flush();
}

// If debug option is on, print available heap
void reportHeapNow()
{
    if (settings.enableHeapReport == true)
    {
        lastHeapReport = millis();

        if (ESP.getPsramSize() > 0)
            systemPrintf("FreeHeap: %d / HeapLowestPoint: %d / LargestBlock: %d / Used PSRAM: %d\r\n",
                         ESP.getFreeHeap(), xPortGetMinimumEverFreeHeapSize(),
                         heap_caps_get_largest_free_block(MALLOC_CAP_8BIT), ESP.getPsramSize() - ESP.getFreePsram());
        else
            systemPrintf("FreeHeap: %d / HeapLowestPoint: %d / LargestBlock: %d\r\n", ESP.getFreeHeap(),
                         xPortGetMinimumEverFreeHeapSize(), heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    }
}

// If debug option is on, print available heap
void reportHeap()
{
    if (settings.enableHeapReport == true && inBluetoothCommandMode == false && inLocalCommandMode == false)
    {
        if (millis() - lastHeapReport > 2000)
        {
            reportHeapNow();
        }
    }
}

void psramBegin()
{
    if (psramInit() == false)
    {
        if (settings.debugSerial == true)
            SerialBridge.println("PSRAM not detected");
        return;
    }

    // Print direct to serial port, don't use systemPrint
    if (settings.debugSerial == true)
        SerialBridge.printf("PSRAM initialized. Available (bytes): %d\r\n", ESP.getFreePsram());

    heap_caps_malloc_extmem_enable(settings.psramThreshold); // Use PSRAM for memory requests larger than X bytes
}