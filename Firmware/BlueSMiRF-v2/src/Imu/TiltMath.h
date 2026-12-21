/*
  TiltMath.h - Attitude filter, sensor mounting, and survey-pole tip offset math.

  Header-only, no Arduino dependencies.

  What this does and does not do:
    * TiltFilter fuses raw gyro + accel (ST 6-axis path) into roll/pitch with a complementary filter
      that only trusts the accelerometer when |a| is close to 1 g. Yaw is integrated gyro only (relative).
    * poleTipOffsetNed() turns roll/pitch/heading + pole length into the North/East/Down vector from the
      antenna reference point (ARP) to the pole tip. This is what a tilt receiver applies to the antenna
      position before it reports the tip position.
    * Heading is the hard part. A 6-axis IMU has no absolute heading and a magnetometer is unreliable on a
      steel/aluminium pole near vehicles and rebar. Commercial units (IM19, UM981S) fuse GNSS velocity while
      the operator rocks the pole ("shake to initialize"). Until that is implemented, use:
        - ElectronicBubble mode: tilt magnitude only; warn/refuse points above a threshold, or
        - an externally supplied heading (e.g. dual-antenna UM982 / LG580P heading, or GNSS course while
          walking) via TiltSolver::setHeading().
    * Static tilt error is dominated by accelerometer bias: 10 mg of bias ~ 0.57 deg of tilt, which on a
      2 m pole is ~2 cm horizontal. Calibrate (AccelCalibration) before relying on it.
*/
#pragma once

#include "ImuTypes.h"

namespace imu
{

static const double kPi = 3.14159265358979323846;
static const double kDegToRad = kPi / 180.0;
static const double kRadToDeg = 180.0 / kPi;

//----------------------------------------------------------------------------------------------
// Mapping from a sensor's own attitude convention to this module's NED convention
//----------------------------------------------------------------------------------------------
struct ImuMounting
{
    bool swapRollPitch = false; // Sensor x axis points along our y axis
    float rollSign = 1.0f;
    float pitchSign = 1.0f;
    float yawSign = 1.0f;
    float rollOffsetDeg = 0;  // Residual mounting misalignment, measured on a level surface
    float pitchOffsetDeg = 0;
    float yawOffsetDeg = 0;   // Angle between sensor forward and the receiver's reference mark

    Attitude apply(const Attitude &in) const
    {
        Attitude out = in;
        float r = swapRollPitch ? in.pitchDeg : in.rollDeg;
        float p = swapRollPitch ? in.rollDeg : in.pitchDeg;
        out.rollDeg = rollSign * r - rollOffsetDeg;
        out.pitchDeg = pitchSign * p - pitchOffsetDeg;
        out.yawDeg = wrap360(yawSign * in.yawDeg + yawOffsetDeg);
        return out;
    }
};

//----------------------------------------------------------------------------------------------
// Six-position accelerometer calibration (bias + scale per axis)
//   Hold the sensor with each axis pointing up and then down; record the mean reading.
//----------------------------------------------------------------------------------------------
struct AccelCalibration
{
    float bias[3] = {0, 0, 0};
    float scale[3] = {1, 1, 1};

    // upG / downG: mean reading on that axis when the axis points up (+1 g expected) or down (-1 g)
    void setAxis(int axis, float upG, float downG)
    {
        bias[axis] = (upG + downG) * 0.5f;
        float half = (upG - downG) * 0.5f;
        scale[axis] = (half > 0.5f && half < 1.5f) ? 1.0f / half : 1.0f;
    }

    void apply(float accelG[3]) const
    {
        for (int i = 0; i < 3; i++)
            accelG[i] = (accelG[i] - bias[i]) * scale[i];
    }
};

// Roll/pitch from gravity alone (sensor at rest). Accel in g, NED body axes (z down: +1 g at rest).
inline void accelToRollPitch(const float accelG[3], float &rollDeg, float &pitchDeg)
{
    rollDeg = (float)(atan2((double)accelG[1], (double)accelG[2]) * kRadToDeg);
    pitchDeg = (float)(atan2(-(double)accelG[0],
                             sqrt((double)accelG[1] * accelG[1] + (double)accelG[2] * accelG[2])) *
                       kRadToDeg);
}

// Angle between the body z axis (the pole) and local vertical
inline float tiltMagnitudeDeg(float rollDeg, float pitchDeg)
{
    double c = cos(rollDeg * kDegToRad) * cos(pitchDeg * kDegToRad);
    if (c > 1.0)
        c = 1.0;
    if (c < -1.0)
        c = -1.0;
    return (float)(acos(c) * kRadToDeg);
}

//----------------------------------------------------------------------------------------------
// Complementary filter for the raw 6-axis path
//----------------------------------------------------------------------------------------------
class TiltFilter
{
  public:
    float accelGain = 0.02f;          // Fraction of the accel estimate blended in per update
    float accelGateG = 0.05f;         // Ignore accel when | |a| - 1 g | exceeds this (pole is moving)
    float stillGyroDps = 0.5f;        // Below this rate on all axes the pole is considered still
    float gyroBiasLearnRate = 0.002f; // Bias tracking while still

    void reset()
    {
        _initialized = false;
        for (int i = 0; i < 3; i++)
            _gyroBias[i] = 0;
        _yawDeg = 0;
    }

    // dtSeconds: time since previous sample
    Attitude update(const InertialSample &s, float dtSeconds)
    {
        float roll, pitch;
        accelToRollPitch(s.accelG, roll, pitch);

        if (!_initialized || dtSeconds <= 0 || dtSeconds > 0.5f)
        {
            _rollDeg = roll;
            _pitchDeg = pitch;
            _initialized = true;
        }
        else
        {
            float g[3];
            bool still = true;
            for (int i = 0; i < 3; i++)
            {
                g[i] = s.gyroDps[i] - _gyroBias[i];
                if (fabsf(g[i]) > stillGyroDps)
                    still = false;
            }

            // Euler angle rates from body rates (valid away from +/-90 deg pitch)
            double r = _rollDeg * kDegToRad;
            double p = _pitchDeg * kDegToRad;
            double cp = cos(p);
            if (fabs(cp) < 1e-3)
                cp = 1e-3;
            double rollRate = g[0] + (g[1] * sin(r) + g[2] * cos(r)) * tan(p);
            double pitchRate = g[1] * cos(r) - g[2] * sin(r);
            double yawRate = (g[1] * sin(r) + g[2] * cos(r)) / cp;

            _rollDeg += (float)(rollRate * dtSeconds);
            _pitchDeg += (float)(pitchRate * dtSeconds);
            _yawDeg = wrap360(_yawDeg + (float)(yawRate * dtSeconds));

            float norm = sqrtf(s.accelG[0] * s.accelG[0] + s.accelG[1] * s.accelG[1] + s.accelG[2] * s.accelG[2]);
            if (fabsf(norm - 1.0f) < accelGateG)
            {
                _rollDeg += accelGain * (roll - _rollDeg);
                _pitchDeg += accelGain * (pitch - _pitchDeg);
            }

            if (still)
                for (int i = 0; i < 3; i++)
                    _gyroBias[i] += gyroBiasLearnRate * (s.gyroDps[i] - _gyroBias[i]);
        }

        Attitude a;
        a.rollDeg = _rollDeg;
        a.pitchDeg = _pitchDeg;
        a.yawDeg = _yawDeg;
        a.yawValid = false;
        a.valid = true;
        a.timestampMs = s.timestampMs;
        return a;
    }

  private:
    bool _initialized = false;
    float _rollDeg = 0;
    float _pitchDeg = 0;
    float _yawDeg = 0;
    float _gyroBias[3] = {0, 0, 0};
};

//----------------------------------------------------------------------------------------------
// Pole tip offset
//----------------------------------------------------------------------------------------------
struct NedOffset
{
    double north = 0;
    double east = 0;
    double down = 0;
};

// Vector from the antenna reference point to the pole tip, in metres, local North/East/Down.
// poleLengthM: tip to ARP along the pole (pole height + any adapter / ARP offset).
// The pole is the body +z (down) axis, so the tip is R(yaw,pitch,roll) * [0, 0, L].
inline NedOffset poleTipOffsetNed(float rollDeg, float pitchDeg, float headingDeg, double poleLengthM)
{
    double r = rollDeg * kDegToRad;
    double p = pitchDeg * kDegToRad;
    double y = headingDeg * kDegToRad;
    NedOffset o;
    o.north = poleLengthM * (cos(y) * sin(p) * cos(r) + sin(y) * sin(r));
    o.east = poleLengthM * (sin(y) * sin(p) * cos(r) - cos(y) * sin(r));
    o.down = poleLengthM * (cos(p) * cos(r));
    return o;
}

// Apply a NED offset to a WGS84 latitude/longitude (degrees) and height (metres).
inline void applyNedOffset(double &latDeg, double &lonDeg, double &heightM, const NedOffset &o)
{
    const double a = 6378137.0;
    const double e2 = 6.69437999014e-3;
    double lat = latDeg * kDegToRad;
    double s = sin(lat);
    double w = sqrt(1.0 - e2 * s * s);
    double rn = a / w;                       // prime vertical radius
    double rm = a * (1.0 - e2) / (w * w * w); // meridian radius
    latDeg += (o.north / (rm + heightM)) * kRadToDeg;
    double c = cos(lat);
    if (fabs(c) > 1e-9)
        lonDeg += (o.east / ((rn + heightM) * c)) * kRadToDeg;
    heightM -= o.down;
}

//----------------------------------------------------------------------------------------------
// TiltSolver: thread-safe-by-copy holder of the latest attitude + configuration
//----------------------------------------------------------------------------------------------
enum class TiltMode : uint8_t
{
    Off = 0,
    ElectronicBubble = 1, // Report tilt only; output tip height for a vertical pole
    Compensate = 2,       // Full horizontal + vertical compensation (needs a trusted heading)
};

struct TiltConfig
{
    TiltMode mode = TiltMode::ElectronicBubble;
    double poleLengthM = 1.8;     // Tip to ARP
    float maxTiltDeg = 30.0f;     // Refuse compensation beyond this
    float bubbleToleranceDeg = 1.0f; // E-bubble "level" threshold
    bool outputTipAltitude = true; // As RTK Everywhere settings.outputTipAltitude
    uint32_t maxAttitudeAgeMs = 200;
};

struct TiltSolution
{
    bool valid = false;       // Offset may be applied
    bool level = false;       // Within bubbleToleranceDeg
    bool horizontal = false;  // Horizontal correction applied (Compensate + trusted heading)
    float tiltDeg = 0;
    NedOffset offset;         // ARP -> tip
};

inline TiltSolution solveTilt(const TiltConfig &cfg, const Attitude &att, bool headingTrusted, float headingDeg,
                              uint32_t nowMs)
{
    TiltSolution sol;
    if (cfg.mode == TiltMode::Off)
        return sol;
    if (!att.valid || (uint32_t)(nowMs - att.timestampMs) > cfg.maxAttitudeAgeMs)
        return sol;

    sol.tiltDeg = tiltMagnitudeDeg(att.rollDeg, att.pitchDeg);
    sol.level = sol.tiltDeg <= cfg.bubbleToleranceDeg;
    if (sol.tiltDeg > cfg.maxTiltDeg)
        return sol;

    if (cfg.mode == TiltMode::Compensate && headingTrusted)
    {
        sol.offset = poleTipOffsetNed(att.rollDeg, att.pitchDeg, headingDeg, cfg.poleLengthM);
        sol.horizontal = true;
    }
    else
    {
        // No trusted heading: the vertical component (L * cos(tilt)) does not depend on heading, so it is
        // still exact. The horizontal error L * sin(tilt) remains; the caller should use sol.level.
        sol.offset.north = 0;
        sol.offset.east = 0;
        sol.offset.down = cfg.poleLengthM * cos(sol.tiltDeg * kDegToRad);
    }
    sol.valid = true;
    return sol;
}

} // namespace imu
