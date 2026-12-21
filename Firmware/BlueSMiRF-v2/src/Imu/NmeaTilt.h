/*
  NmeaTilt.h - Splice a tilt solution into NMEA GGA / GNS / RMC / GLL sentences.

  Mirrors what SparkFun RTK Everywhere does in Tilt.ino (nmeaApplyCompensation / applyCompensationCommon)
  for the IM19, but takes a NED offset (ARP -> pole tip) instead of an absolute position, so it works
  with any IMU and with any GNSS that outputs standard NMEA (UM980/UM981/UM982, LG290P/LG580P, ZED-F9P/X20P,
  mosaic-X5 ...). The data collector app (SW Maps, QField, Field Genius ...) sees ordinary NMEA.

  Field indices are taken from the upstream comments, e.g.
    $GNGGA,213441.00,4005.41769994,N,10507.40740734,W,1,12,99.99,1602.348,M,-21.3612,M,,*4C
  GGA/GNS altitude is orthometric (MSL). Applying a vertical *difference* to it is valid, so unlike the
  IM19 path (which returns ellipsoidal height) the geoid undulation does not need to be touched.

  Header-only, no Arduino dependencies.
*/
#pragma once

#include <stdio.h>
#include <stdlib.h>

#include "TiltMath.h"

namespace imu
{

namespace nmea_detail
{
static const int maxFields = 24;
static const int maxSentence = 120; // NMEA allows 82; high-precision receivers emit more

inline uint8_t checksum(const char *start, const char *end)
{
    uint8_t c = 0;
    for (const char *p = start; p < end; p++)
        c ^= (uint8_t)*p;
    return c;
}

inline int decimalsIn(const char *field, int length)
{
    for (int i = 0; i < length; i++)
        if (field[i] == '.')
            return length - i - 1;
    return 0;
}

// ddmm.mmmm or dddmm.mmmm + hemisphere -> signed degrees
inline double parseNmeaAngle(const char *field, int length, char hemisphere)
{
    char tmp[24];
    if (length <= 0 || length >= (int)sizeof(tmp))
        return 0;
    memcpy(tmp, field, length);
    tmp[length] = 0;
    double v = atof(tmp);
    int deg = (int)(v / 100.0);
    double result = deg + (v - deg * 100.0) / 60.0;
    if (hemisphere == 'S' || hemisphere == 'W')
        result = -result;
    return result;
}

// Signed degrees -> ddmm.mmmm (intDigits = 4 for latitude, 5 for longitude)
inline int formatNmeaAngle(char *out, int outSize, double degrees, int intDigits, int decimals, char *hemisphere,
                           bool isLatitude)
{
    *hemisphere = isLatitude ? (degrees < 0 ? 'S' : 'N') : (degrees < 0 ? 'W' : 'E');
    double a = fabs(degrees);
    int deg = (int)a;
    double minutes = (a - deg) * 60.0;
    // Guard against 59.9999999 rounding up to 60
    double limit = 60.0 - 0.5 * pow(10.0, -decimals);
    if (minutes >= limit)
    {
        deg += 1;
        minutes = 0;
    }
    int width = intDigits + (decimals > 0 ? decimals + 1 : 0);
    return snprintf(out, outSize, "%0*.*f", width, decimals, deg * 100.0 + minutes);
}
} // namespace nmea_detail

// Modify one NMEA sentence in place. buffer must be NUL terminated; bufferSize is its capacity.
// Returns true if the sentence was modified.
inline bool nmeaApplyTilt(char *buffer, size_t bufferSize, const TiltSolution &sol, const TiltConfig &cfg)
{
    using namespace nmea_detail;
    if (!sol.valid || buffer[0] != '$')
        return false;

    size_t length = strnlen(buffer, bufferSize);
    if (length < 10 || length >= (size_t)maxSentence)
        return false;

    const char *type = &buffer[3];
    int latField = -1, lonField = -1, altField = -1;
    if (strncmp(type, "GGA", 3) == 0 || strncmp(type, "GNS", 3) == 0)
    {
        latField = 2;
        lonField = 4;
        altField = 9;
    }
    else if (strncmp(type, "RMC", 3) == 0)
    {
        latField = 3;
        lonField = 5;
    }
    else if (strncmp(type, "GLL", 3) == 0)
    {
        latField = 1;
        lonField = 3;
    }
    else
        return false;

    // Locate fields
    char *star = strchr(buffer, '*');
    if (star == nullptr)
        return false;
    int starts[maxFields];
    int lengths[maxFields];
    int count = 0;
    starts[0] = 0;
    for (char *p = buffer; p <= star && count < maxFields; p++)
    {
        if (*p == ',' || p == star)
        {
            lengths[count] = (int)(p - buffer) - starts[count];
            count++;
            if (count < maxFields)
                starts[count] = (int)(p - buffer) + 1;
        }
    }
    int needed = (altField > lonField ? altField : lonField + 1) + 1;
    if (count < needed || lengths[latField] == 0 || lengths[lonField] == 0)
        return false; // No fix: leave empty fields alone

    // Current antenna position
    double lat = parseNmeaAngle(&buffer[starts[latField]], lengths[latField], buffer[starts[latField + 1]]);
    double lon = parseNmeaAngle(&buffer[starts[lonField]], lengths[lonField], buffer[starts[lonField + 1]]);
    double alt = 0;
    bool haveAlt = false;
    if (altField > 0 && lengths[altField] > 0)
    {
        char tmp[24];
        int l = lengths[altField] < 23 ? lengths[altField] : 23;
        memcpy(tmp, &buffer[starts[altField]], l);
        tmp[l] = 0;
        alt = atof(tmp);
        haveAlt = true;
    }

    double h = alt;
    applyNedOffset(lat, lon, h, sol.offset);
    if (!cfg.outputTipAltitude)
        h += cfg.poleLengthM; // Report the ARP height as if the pole were plumb (RTK Everywhere behaviour)

    // Format replacement fields with the receiver's own precision
    char latStr[24], lonStr[24], altStr[24];
    char latHemi, lonHemi;
    formatNmeaAngle(latStr, sizeof(latStr), lat, 4, decimalsIn(&buffer[starts[latField]], lengths[latField]),
                    &latHemi, true);
    formatNmeaAngle(lonStr, sizeof(lonStr), lon, 5, decimalsIn(&buffer[starts[lonField]], lengths[lonField]),
                    &lonHemi, false);
    if (haveAlt)
        snprintf(altStr, sizeof(altStr), "%.*f", decimalsIn(&buffer[starts[altField]], lengths[altField]), h);

    // Rebuild
    char out[maxSentence + 8];
    int o = 0;
    for (int f = 0; f < count; f++)
    {
        const char *src = &buffer[starts[f]];
        int srcLen = lengths[f];
        char hemi[2] = {0, 0};
        if (f == latField)
        {
            src = latStr;
            srcLen = (int)strlen(latStr);
        }
        else if (f == latField + 1)
        {
            hemi[0] = latHemi;
            src = hemi;
            srcLen = 1;
        }
        else if (f == lonField)
        {
            src = lonStr;
            srcLen = (int)strlen(lonStr);
        }
        else if (f == lonField + 1)
        {
            hemi[0] = lonHemi;
            src = hemi;
            srcLen = 1;
        }
        else if (haveAlt && f == altField)
        {
            src = altStr;
            srcLen = (int)strlen(altStr);
        }
        if (o + srcLen + 1 >= maxSentence)
            return false;
        memcpy(&out[o], src, srcLen);
        o += srcLen;
        out[o++] = (f == count - 1) ? '*' : ',';
    }
    uint8_t c = checksum(&out[1], &out[o - 1]);
    o += snprintf(&out[o], sizeof(out) - o, "%02X", c);

    // Preserve anything after the original checksum (normally \r\n)
    const char *tail = star + 3 <= buffer + length ? star + 3 : buffer + length;
    int tailLen = (int)(buffer + length - tail);
    if ((size_t)(o + tailLen + 1) > bufferSize)
        return false;
    memcpy(&out[o], tail, tailLen);
    o += tailLen;
    out[o] = 0;
    memcpy(buffer, out, o + 1);
    return true;
}

//----------------------------------------------------------------------------------------------
// Streaming filter for a byte pipe (e.g. UART -> Bluetooth). Bytes that are not part of an NMEA
// sentence (RTCM, Unicore/Quectel binary, command replies) pass through unchanged. NMEA sentences are
// buffered until '\n', modified with the current solution, and emitted.
//----------------------------------------------------------------------------------------------
class NmeaTiltStream
{
  public:
    // emit(ctx, data, length) is called for every output chunk
    typedef void (*EmitFn)(void *ctx, const uint8_t *data, size_t length);

    NmeaTiltStream(EmitFn emit, void *ctx) : _emit(emit), _ctx(ctx) {}

    void setSolution(const TiltSolution &sol, const TiltConfig &cfg)
    {
        _sol = sol;
        _cfg = cfg;
    }

    void feed(uint8_t b)
    {
        if (_length == 0)
        {
            if (b == '$')
                _line[_length++] = (char)b;
            else
                _emit(_ctx, &b, 1);
            return;
        }

        // Non-printable byte inside a "sentence": it was binary data, flush as-is
        if ((b < 0x20 && b != '\r' && b != '\n') || b > 0x7E)
        {
            _line[_length++] = (char)b;
            flushRaw();
            return;
        }

        _line[_length++] = (char)b;
        if (b == '\n')
        {
            _line[_length] = 0;
            nmeaApplyTilt(_line, sizeof(_line), _sol, _cfg);
            _emit(_ctx, (const uint8_t *)_line, strlen(_line));
            _length = 0;
        }
        else if (_length >= sizeof(_line) - 2)
            flushRaw();
    }

    void flushRaw()
    {
        if (_length)
            _emit(_ctx, (const uint8_t *)_line, _length);
        _length = 0;
    }

  private:
    EmitFn _emit;
    void *_ctx;
    char _line[nmea_detail::maxSentence + 8];
    size_t _length = 0;
    TiltSolution _sol;
    TiltConfig _cfg;
};

} // namespace imu
