/*
  With the provided credentials, attempt to connect to WiFi. If new firmware
  is available, download then reset.
*/

bool wifiCheckNewFirmware()
{
    // Attempt to connect to WiFi
    if (wifiConnect() == false)
        return (false);

    char reportedVersion[50] = {'\0'};

    // Get firmware version from server
    if (otaCheckVersion(reportedVersion, sizeof(reportedVersion)))
    {
        // We got a version number, now determine if it's newer or not
        char currentVersion[21];
        getFirmwareVersion(currentVersion, sizeof(currentVersion));

        systemPrintf("Current firmware version: %s\r\n", currentVersion);
        systemPrintf("New firmware version available: %s\r\n", reportedVersion);

        // Allow update if locally compiled developer version
        if (isReportedVersionNewer(reportedVersion, &currentVersion[1]) == true || FIRMWARE_VERSION_MAJOR == 99)
        {
            return (true);
        }
        else
        {
            systemPrintln("No new firmware available");
        }
    }
    else
    {
        // Failed to get version number
        systemPrintln("Failed to get version number from server.");
    }
    return (false);
}

bool wifiUpdate()
{
    if (wifiConnect() == false)
        return (false);

    systemPrintln("Getting new firmware");

    otaUpdate();

    return (true);
}

bool wifiConnect()
{
    if (strnlen(settings.wifiSsid, sizeof(settings.wifiSsid)) == 0)
    {
        // Check if user just entered the WiFi credentials, they will be in the temp settings struct
        if (strnlen(tempSettings.wifiSsid, sizeof(settings.wifiSsid)) == 0)
        {
            systemPrintln("Please provide WiFi credentials before attempting to update firmware.");
            return (false);
        }
        else
        {
            // Move temp settings into settings
            strncpy(settings.wifiPassword, tempSettings.wifiPassword, sizeof(settings.wifiPassword));
            strncpy(settings.wifiSsid, tempSettings.wifiSsid, sizeof(settings.wifiSsid));
        }
    }

#ifdef COMPILE_WIFI

    reportHeapNow();

    WiFiMulti wifiMulti;
    wifiMulti.addAP(settings.wifiSsid, settings.wifiPassword);

    systemPrintf("Connecting to %s... ", settings.wifiSsid);

    int wifiResponse = wifiMulti.run(10000); // Scan for up to 10s
    if (wifiResponse == WL_CONNECTED)
    {
        systemPrintln("Connected!");
    }
    else if (wifiResponse == WL_DISCONNECTED)
    {
        systemPrintln("No friendly WiFi networks detected.");
        return (false);
    }
    else
    {
        systemPrintf("WiFi failed to connect: error #%d.\r\n", wifiResponse);
        return (false);
    }

    reportHeapNow();

    return (true);
#else
    return (false);
#endif
}

// Get the current firmware version
void getFirmwareVersion(char *buffer, int bufferLength)
{
    formatFirmwareVersion(FIRMWARE_VERSION_MAJOR, FIRMWARE_VERSION_MINOR, buffer, bufferLength);
}

// Format the firmware version
void formatFirmwareVersion(uint8_t major, uint8_t minor, char *buffer, int bufferLength)
{
    char prefix = 'v';

    if (bufferLength >= 9)
        // 123456789
        // pxxx.yyy0
        snprintf(buffer, bufferLength, "%c%d.%d", prefix, major, minor);
    else
    {
        systemPrintf("ERROR: Buffer too small for version number!\r\n");
        if (bufferLength > 0)
            *buffer = 0;
    }
}

// The manifest "Board" this image updates from: board id, plus "-nimble" for NimBLE-only images, so an update
// never replaces a NimBLE image with a Bluedroid one or the reverse
const char *otaBoardId()
{
    static char id[40] = "";
    if (id[0] == '\0')
        snprintf(id, sizeof(id), "%s%s", board.id, bridge::otaVariantSuffix(BRIDGE_HAS_BLUEDROID, BRIDGE_HAS_NIMBLE));
    return id;
}

// BLE stacks in this image, as written in the manifest "Stack" field
const char *otaImageStack()
{
    return (BRIDGE_HAS_BLUEDROID && BRIDGE_HAS_NIMBLE) ? "Bluedroid+NimBLE" : BRIDGE_HAS_NIMBLE ? "NimBLE" : "Bluedroid";
}

// Returns true if we successfully got the versionAvailable
// Modifies versionAvailable with the version listed for this board in the release manifest
bool otaCheckVersion(char *versionAvailable, uint8_t versionAvailableLength)
{
    bool gotVersion = false;
#ifdef COMPILE_WIFI
    const char *url = OTA_FIRMWARE_JSON_URL;
    systemPrintf("Checking to see if an update is available from %s\r\n", url);

    ota::Release release;
    int httpCode = 0;
    ota::Result result = ota::fetchManifest(url, otaBoardId(), otaImageStack(), release, httpCode);

    if (result == ota::OTA_OK)
    {
        gotVersion = true;
        release.version.toCharArray(versionAvailable, versionAvailableLength);
        log_d("Available OTA firmware version: %s (%s)", versionAvailable, release.url.c_str());
    }
    else if (result == ota::OTA_HTTP_FAILED)
    {
        if (httpCode == 404)
            systemPrintln("Firmware server has no release manifest yet (HTTP 404)");
        else
            systemPrintf("Firmware server not available (HTTP %d)\r\n", httpCode);
    }
    else
    {
        systemPrintf("OTA failed: %s\r\n", ota::resultText(result));
    }
#endif // COMPILE_WIFI
    return (gotVersion);
}

// Install the firmware listed for this board in the release manifest
// Exits by either updating firmware and resetting, or failing
void otaUpdate()
{
#ifdef COMPILE_WIFI
    ota::Release release;
    int httpCode = 0;
    ota::Result result = ota::fetchManifest(OTA_FIRMWARE_JSON_URL, otaBoardId(), otaImageStack(), release, httpCode);
    if (result != ota::OTA_OK)
    {
        systemPrintf("OTA Update: %s (HTTP %d)\r\n", ota::resultText(result), httpCode);
        return;
    }

    systemPrintf("Installing firmware %s for %s\r\n", release.version.c_str(), otaBoardId());
    if (release.sha256.length() == 0)
        systemPrintln("Warning: manifest has no SHA-256, image integrity is not checked");

    result = ota::install(release, otaPullCallback, httpCode);
    if (result == ota::OTA_OK)
    {
        systemPrintln("\r\nFirmware updated. Rebooting.");
        systemFlush();
        delay(500);
        ESP.restart();
    }
    else
        systemPrintf("\r\nOTA Update failed: %s (HTTP %d)\r\n", ota::resultText(result), httpCode);
#endif // COMPILE_WIFI
}

// Called while the OTA Pull update is happening
void otaPullCallback(int bytesWritten, int totalLength)
{
    otaDisplayPercentage(bytesWritten, totalLength, false);
}

void otaDisplayPercentage(int bytesWritten, int totalLength, bool alwaysDisplay)
{
    static int previousPercent = -1;
    if (totalLength <= 0)
        return;
    int percent = (int)((100LL * bytesWritten) / totalLength);
    if (alwaysDisplay || (percent != previousPercent))
    {
        // Indicate progress
        const int barWidthInCharacters = 20; // Width of progress bar, ie [###### % complete
        int barWidth = (int)(((long long)bytesWritten * barWidthInCharacters) / totalLength);

        // Indicate progress
        systemPrint("\r\n[");
        for (int x = 0; x < barWidth; x++)
            systemPrint("=");
        systemPrintf(" %d%%", percent);
        if (bytesWritten == totalLength)
            systemPrintln("]");

        previousPercent = percent;
    }
}

// Returns true if reportedVersion is newer than currentVersion
// Version number comes in as v2.7-Jan 5 2023
// 2.7-Jan 5 2023 is newer than v2.7-Jan 1 2023
// We can't use just the float number: v3.12 is a greater version than v3.9 but it is a smaller float number
bool isReportedVersionNewer(char *reportedVersion, char *currentVersion)
{
    return bridge::isVersionNewer(reportedVersion, currentVersion);
}

// Version number comes in as v2.7-Jan 5 2023
// Given a char string, break into version number, year, month, day
// Returns false if parsing failed
bool breakVersionIntoParts(char *version, int *versionNumberMajor, int *versionNumberMinor, int *year, int *month,
                           int *day)
{
    int placed = 0;

    placed = sscanf(version, "%d.%d", versionNumberMajor, versionNumberMinor);
    if (placed != 2)
    {
        log_d("Failed to sscanf basic");
        return (false); // Something went wrong
    }

    return (true);
}

void wifiStop()
{
#ifdef COMPILE_WIFI
    if (WiFi.getMode() != WIFI_OFF)
        WiFi.mode(WIFI_OFF);
#endif

    log_d("WiFi Stopped");
}