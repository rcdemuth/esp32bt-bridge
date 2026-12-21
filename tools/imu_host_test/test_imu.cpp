// Host unit tests for Firmware/BlueSMiRF-v2/src/Imu (header-only parts).
// Build and run:  tools/imu_host_test/run.sh
#include <assert.h>
#include <stdio.h>
#include <vector>

#include "../../Firmware/BlueSMiRF-v2/src/Imu/ImuModule.h"

using namespace imu;

static int failures = 0;
#define CHECK(cond)                                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond);                                                      \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)
#define NEAR(a, b, tol) CHECK(fabs((double)(a) - (double)(b)) <= (tol))

static bool nmeaChecksumOk(const char *s)
{
    const char *star = strchr(s, '*');
    if (!star)
        return false;
    uint8_t c = 0;
    for (const char *p = s + 1; p < star; p++)
        c ^= (uint8_t)*p;
    unsigned v = 0;
    sscanf(star + 1, "%2X", &v);
    return v == c;
}

static void putF32(std::vector<uint8_t> &p, size_t off, float v)
{
    memcpy(&p[off], &v, 4);
}

static void testHipnuc()
{
    // CRC-16/XMODEM check value
    CHECK(HipnucParser::crc16Xmodem(0, (const uint8_t *)"123456789", 9) == 0x31C3);

    std::vector<uint8_t> payload(76, 0);
    payload[0] = 0x91;
    uint32_t t = 123456;
    memcpy(&payload[8], &t, 4);
    putF32(payload, 12, 0.01f);
    putF32(payload, 20, 0.99f);
    putF32(payload, 48, 1.5f);
    putF32(payload, 52, -2.25f);
    putF32(payload, 56, 270.0f);

    uint8_t header[6] = {0x5A, 0xA5, 76, 0, 0, 0};
    uint16_t crc = HipnucParser::crc16Xmodem(0, header, 4);
    crc = HipnucParser::crc16Xmodem(crc, payload.data(), payload.size());
    header[4] = crc & 0xFF;
    header[5] = crc >> 8;

    HipnucParser parser;
    bool got = false;
    const uint8_t junk[] = {0x00, 0x5A, 0x12, 0xA5};
    for (uint8_t b : junk)
        got |= parser.feed(b);
    for (uint8_t b : header)
        got |= parser.feed(b);
    for (uint8_t b : payload)
        got |= parser.feed(b);
    CHECK(got);
    NEAR(parser.attitude().rollDeg, 1.5, 1e-6);
    NEAR(parser.attitude().pitchDeg, -2.25, 1e-6);
    NEAR(parser.attitude().yawDeg, 270.0, 1e-6);
    NEAR(parser.sample().accelG[2], 0.99, 1e-6);
    CHECK(parser.sample().timestampMs == 123456);

    // Corrupt one byte: must be rejected
    payload[50] ^= 0xFF;
    got = false;
    for (uint8_t b : header)
        got |= parser.feed(b);
    for (uint8_t b : payload)
        got |= parser.feed(b);
    CHECK(!got);
    CHECK(parser.crcErrors() == 1);
}

static void witFrame(uint8_t type, int16_t a, int16_t b, int16_t c, uint8_t out[11])
{
    out[0] = 0x55;
    out[1] = type;
    int16_t v[4] = {a, b, c, 0};
    memcpy(&out[2], v, 8);
    uint8_t sum = 0;
    for (int i = 0; i < 10; i++)
        sum += out[i];
    out[10] = sum;
}

static void testWitMotion()
{
    WitMotionParser parser;
    uint8_t f[11];
    // roll 10 deg, pitch -5 deg, yaw 90 deg
    witFrame(0x53, (int16_t)(10.0 / 180 * 32768), (int16_t)(-5.0 / 180 * 32768), (int16_t)(90.0 / 180 * 32768), f);
    bool got = false;
    parser.feed(0x12); // leading noise
    for (int i = 0; i < 11; i++)
        got |= parser.feed(f[i]);
    CHECK(got);
    NEAR(parser.attitude().rollDeg, 10.0, 0.01);
    NEAR(parser.attitude().pitchDeg, -5.0, 0.01);
    NEAR(parser.attitude().yawDeg, 90.0, 0.01);

    // Bad checksum then a good frame: resync must recover
    uint8_t bad[11];
    memcpy(bad, f, 11);
    bad[10] ^= 1;
    got = false;
    for (int i = 0; i < 11; i++)
        got |= parser.feed(bad[i]);
    for (int i = 0; i < 11; i++)
        got |= parser.feed(f[i]);
    CHECK(got);
    CHECK(parser.checksumErrors() == 1);

    uint8_t cmd[5];
    WitMotionParser::buildWrite(WitMotionParser::regKey, WitMotionParser::unlockKey, cmd);
    const uint8_t expected[5] = {0xFF, 0xAA, 0x69, 0x88, 0xB5};
    CHECK(memcmp(cmd, expected, 5) == 0);
}

static void testBnoRvc()
{
    // Example frame from the BNO08X datasheet UART-RVC section
    const uint8_t frame[19] = {0xAA, 0xAA, 0xDE, 0x01, 0x00, 0x92, 0xFF, 0x25, 0x08, 0x8D,
                               0xFE, 0xEC, 0xFF, 0xD1, 0x03, 0x00, 0x00, 0x00, 0xE7};
    Bno08xRvcParser parser;
    bool got = false;
    for (uint8_t b : frame)
        got |= parser.feed(b);
    CHECK(got);
    NEAR(parser.attitude().yawDeg, 0.01, 1e-4);    // 0x0001
    NEAR(parser.attitude().pitchDeg, -1.10, 1e-4); // 0xFF92 = -110
    NEAR(parser.attitude().rollDeg, 20.85, 1e-4);  // 0x0825 = 2085
}

static void testPoleMath()
{
    // Plumb pole: tip straight down
    NedOffset o = poleTipOffsetNed(0, 0, 0, 2.0);
    NEAR(o.north, 0, 1e-9);
    NEAR(o.east, 0, 1e-9);
    NEAR(o.down, 2.0, 1e-9);

    // Pitch +10 deg (top of the pole leans back toward -x), heading north: tip is north of the antenna
    o = poleTipOffsetNed(0, 10, 0, 2.0);
    NEAR(o.north, 2.0 * sin(10 * kDegToRad), 1e-9);
    NEAR(o.east, 0, 1e-9);
    NEAR(o.down, 2.0 * cos(10 * kDegToRad), 1e-9);

    // Same lean with heading east: tip is east
    o = poleTipOffsetNed(0, 10, 90, 2.0);
    NEAR(o.north, 0, 1e-9);
    NEAR(o.east, 2.0 * sin(10 * kDegToRad), 1e-9);

    // Horizontal offset magnitude depends only on tilt
    o = poleTipOffsetNed(5, 7, 33, 2.0);
    double horiz = sqrt(o.north * o.north + o.east * o.east);
    NEAR(horiz, 2.0 * sin(tiltMagnitudeDeg(5, 7) * kDegToRad), 1e-6);

    // 1 m north at 39 N is ~ 1 / 111030 deg of latitude
    double lat = 39.0, lon = -80.0, h = 300;
    NedOffset north1;
    north1.north = 1.0;
    applyNedOffset(lat, lon, h, north1);
    NEAR((lat - 39.0) * 111030.0, 1.0, 0.002);

    float r, p;
    float level[3] = {0, 0, 1};
    accelToRollPitch(level, r, p);
    NEAR(r, 0, 1e-6);
    NEAR(p, 0, 1e-6);
}

static void testFilter()
{
    TiltFilter f;
    InertialSample s;
    // Static 3 deg roll, with a 0.2 dps gyro bias on x
    s.accelG[0] = 0;
    s.accelG[1] = (float)sin(3 * kDegToRad);
    s.accelG[2] = (float)cos(3 * kDegToRad);
    s.gyroDps[0] = 0.2f;
    Attitude a;
    for (int i = 0; i < 6000; i++) // 60 s at 100 Hz
        a = f.update(s, 0.01f);
    NEAR(a.rollDeg, 3.0, 0.15);
    NEAR(a.pitchDeg, 0.0, 0.05);
}

static void testNmea()
{
    TiltConfig cfg;
    cfg.poleLengthM = 2.0;
    cfg.outputTipAltitude = true;

    // Vertical pole: only altitude drops by the pole length
    char gga[160] = "$GNGGA,213441.00,4005.41769994,N,10507.40740734,W,4,12,0.79,1602.348,M,-21.3612,M,1.0,0000*5D\r\n";
    // fix checksum of the test input first
    {
        char *star = strchr(gga, '*');
        uint8_t c = 0;
        for (char *p = gga + 1; p < star; p++)
            c ^= (uint8_t)*p;
        char hex[3];
        snprintf(hex, sizeof(hex), "%02X", c);
        star[1] = hex[0];
        star[2] = hex[1];
    }
    TiltSolution sol;
    sol.valid = true;
    sol.offset.down = 2.0;
    char buf[160];
    strcpy(buf, gga);
    CHECK(nmeaApplyTilt(buf, sizeof(buf), sol, cfg));
    CHECK(strstr(buf, ",4005.41769994,N,10507.40740734,W,") != nullptr);
    CHECK(strstr(buf, ",1600.348,M,") != nullptr);
    CHECK(nmeaChecksumOk(buf));
    CHECK(strcmp(buf + strlen(buf) - 2, "\r\n") == 0);

    // outputTipAltitude=false and plumb pole: unchanged altitude
    cfg.outputTipAltitude = false;
    strcpy(buf, gga);
    CHECK(nmeaApplyTilt(buf, sizeof(buf), sol, cfg));
    CHECK(strstr(buf, ",1602.348,M,") != nullptr);
    cfg.outputTipAltitude = true;

    // 1 m east at 40.09 N, W hemisphere: longitude minutes decrease in magnitude
    sol.offset.east = 1.0;
    sol.offset.down = 0;
    strcpy(buf, gga);
    CHECK(nmeaApplyTilt(buf, sizeof(buf), sol, cfg));
    CHECK(nmeaChecksumOk(buf));
    char *lonField = strstr(buf, ",N,") + 3;
    double lonMin = atof(lonField) - 10500.0; // minutes part
    // 1 m east at lat 40.09: 1 / (111320 * cos(40.09)) deg = 1.1735e-5 deg = 7.041e-4 min
    NEAR((7.40740734 - lonMin), 7.041e-4, 2e-6);

    // RMC
    char rmc[160] = "$GNRMC,214210.00,A,4005.41769994,N,10507.40740734,W,0.000,,070923,,,A,V*01\r\n";
    sol.offset.east = 0;
    sol.offset.north = 1.0;
    CHECK(nmeaApplyTilt(rmc, sizeof(rmc), sol, cfg));
    CHECK(nmeaChecksumOk(rmc));
    CHECK(strstr(rmc, ",4005.4182") != nullptr); // 1 m north = 0.00054 min

    // No fix: empty fields stay untouched
    char empty[100] = "$GNGGA,000000.00,,,,,0,00,99.99,,,,,,*7A\r\n";
    char copy[100];
    strcpy(copy, empty);
    CHECK(!nmeaApplyTilt(empty, sizeof(empty), sol, cfg));
    CHECK(strcmp(empty, copy) == 0);

    // Unrelated sentence
    char gsv[100] = "$GPGSV,3,1,11,10,63,137,17,07,61,098,15,05,59,290,20,08,54,157,30*70\r\n";
    CHECK(!nmeaApplyTilt(gsv, sizeof(gsv), sol, cfg));
}

static std::vector<uint8_t> streamOut;
static void collect(void *, const uint8_t *d, size_t n)
{
    streamOut.insert(streamOut.end(), d, d + n);
}

static void testStream()
{
    NmeaTiltStream s(collect, nullptr);
    TiltConfig cfg;
    TiltSolution sol; // invalid: pass-through
    s.setSolution(sol, cfg);
    std::vector<uint8_t> in;
    const uint8_t rtcm[] = {0xD3, 0x00, 0x13, 0x3E, 0xD7, 0x24, 0x00}; // binary before a sentence
    in.insert(in.end(), rtcm, rtcm + sizeof(rtcm));
    const char *line = "$GNRMC,214210.00,A,4005.41769994,N,10507.40740734,W,0.000,,070923,,,A,V*01\r\n";
    in.insert(in.end(), line, line + strlen(line));
    const uint8_t binWithDollar[] = {'$', 0x01, 0xFF, 0x00};
    in.insert(in.end(), binWithDollar, binWithDollar + sizeof(binWithDollar));
    for (uint8_t b : in)
        s.feed(b);
    s.flushRaw();
    CHECK(streamOut == in);
}

int main()
{
    testHipnuc();
    testWitMotion();
    testBnoRvc();
    testPoleMath();
    testFilter();
    testNmea();
    testStream();
    if (failures == 0)
        printf("All IMU host tests passed\n");
    return failures ? 1 : 0;
}
