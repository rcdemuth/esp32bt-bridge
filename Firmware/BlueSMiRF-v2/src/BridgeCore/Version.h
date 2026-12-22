/*
  Firmware version parsing and comparison for esp32bt-bridge OTA updates.
  Plain C++ so tests/host can exercise it.

  Accepted forms: "2.0", "v2.0", "V2.10", "2.1-RC", "v2.1.3" (anything after major.minor is ignored).
  Versions compare numerically: 2.10 is newer than 2.9 (ESP32-OTA-Pull compared them as strings).
*/

#pragma once

#include <stdio.h>
#include <string.h>

namespace bridge
{

inline bool parseVersion(const char *text, int *major, int *minor)
{
    if ((text == nullptr) || (major == nullptr) || (minor == nullptr))
        return false;
    while ((*text == ' ') || (*text == 'v') || (*text == 'V'))
        text++;
    int maj = 0;
    int min = 0;
    if (sscanf(text, "%d.%d", &maj, &min) != 2)
        return false;
    if ((maj < 0) || (min < 0))
        return false;
    *major = maj;
    *minor = min;
    return true;
}

// True if reported is a newer major.minor than current. False if either does not parse.
inline bool isVersionNewer(const char *reported, const char *current)
{
    int rMajor, rMinor, cMajor, cMinor;
    if (!parseVersion(reported, &rMajor, &rMinor) || !parseVersion(current, &cMajor, &cMinor))
        return false;
    if (rMajor != cMajor)
        return rMajor > cMajor;
    return rMinor > cMinor;
}

// Lower-case hex SHA-256 string check (64 hex digits)
inline bool isSha256Hex(const char *text)
{
    if ((text == nullptr) || (strlen(text) != 64))
        return false;
    for (int x = 0; x < 64; x++)
    {
        char c = text[x];
        bool hex = ((c >= '0') && (c <= '9')) || ((c >= 'a') && (c <= 'f')) || ((c >= 'A') && (c <= 'F'));
        if (!hex)
            return false;
    }
    return true;
}

} // namespace bridge
