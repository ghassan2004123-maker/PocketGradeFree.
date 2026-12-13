// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ColorSpaces.hpp"
#include <cmath>

namespace pgf {

// All three gamuts use the D65 white point.
static const Chromaticity kD65{0.3127, 0.3290};

const Primaries kPrimariesRec709     {{0.640, 0.330}, {0.300, 0.600}, {0.150, 0.060}, kD65};
const Primaries kPrimariesSGamut3    {{0.730, 0.280}, {0.140, 0.855}, {0.100, -0.050}, kD65};
const Primaries kPrimariesSGamut3Cine{{0.766, 0.275}, {0.225, 0.800}, {0.089, -0.087}, kD65};

static const ProfileDesc kProfiles[] = {
    {"Rec.709",                        TransferFunction::Rec709, &kPrimariesRec709},
    {"Sony S-Log3 / S-Gamut3.Cine",    TransferFunction::SLog3,  &kPrimariesSGamut3Cine},
    {"Sony S-Log3 / S-Gamut3",         TransferFunction::SLog3,  &kPrimariesSGamut3},
};

const ProfileDesc& profileDesc(InputProfile p) {
    int i = static_cast<int>(p);
    if (i < 0 || i > 2) i = 0;
    return kProfiles[i];
}

static void xyzOf(const Chromaticity& c, double out[3]) {
    out[0] = c.x / c.y;
    out[1] = 1.0;
    out[2] = (1.0 - c.x - c.y) / c.y;
}

Mat3 rgbToXyz(const Primaries& p) {
    double r[3], g[3], b[3], w[3];
    xyzOf(p.r, r); xyzOf(p.g, g); xyzOf(p.b, b); xyzOf(p.w, w);
    const Mat3 P{{r[0], g[0], b[0], r[1], g[1], b[1], r[2], g[2], b[2]}};
    const Mat3 Pi = inverse(P);
    double S[3];
    for (int i = 0; i < 3; ++i)
        S[i] = Pi.m[i * 3] * w[0] + Pi.m[i * 3 + 1] * w[1] + Pi.m[i * 3 + 2] * w[2];
    return Mat3{{r[0] * S[0], g[0] * S[1], b[0] * S[2],
                 r[1] * S[0], g[1] * S[1], b[1] * S[2],
                 r[2] * S[0], g[2] * S[1], b[2] * S[2]}};
}

Mat3 gamutConversion(const Primaries& from, const Primaries& to) {
    return inverse(rgbToXyz(to)) * rgbToXyz(from);
}

// ---- Sony S-Log3 (published formulas; code values normalised 0..1) ----
static const double kSLog3Cut = 171.2102946929;  // 10-bit code value at the knee

static double slog3Decode(double x) {
    if (x >= kSLog3Cut / 1023.0)
        return std::pow(10.0, (x * 1023.0 - 420.0) / 261.5) * (0.18 + 0.01) - 0.01;
    return (x * 1023.0 - 95.0) * 0.01125 / (kSLog3Cut - 95.0);
}

static double slog3Encode(double y) {
    if (y >= 0.01125)
        return (420.0 + std::log10((y + 0.01) / (0.18 + 0.01)) * 261.5) / 1023.0;
    return (y * (kSLog3Cut - 95.0) / 0.01125 + 95.0) / 1023.0;
}

// ---- ITU-R BT.709 OETF (scene-referred), sign-mirrored for out-of-range values ----
static const double kR709Alpha = 1.099296826809440;
static const double kR709Beta  = 0.018053968510807;

static double r709Decode(double v) {
    const double a = std::fabs(v);
    const double l = (a < 4.5 * kR709Beta) ? a / 4.5
                                           : std::pow((a + (kR709Alpha - 1.0)) / kR709Alpha, 1.0 / 0.45);
    return v < 0.0 ? -l : l;
}

static double r709Encode(double l) {
    const double a = std::fabs(l);
    const double v = (a < kR709Beta) ? 4.5 * a
                                     : kR709Alpha * std::pow(a, 0.45) - (kR709Alpha - 1.0);
    return l < 0.0 ? -v : v;
}

double decode(TransferFunction tf, double v) {
    switch (tf) {
        case TransferFunction::SLog3:  return slog3Decode(v);
        case TransferFunction::Rec709: return r709Decode(v);
        default:                       return v;
    }
}

double encode(TransferFunction tf, double v) {
    switch (tf) {
        case TransferFunction::SLog3:  return slog3Encode(v);
        case TransferFunction::Rec709: return r709Encode(v);
        default:                       return v;
    }
}

}  // namespace pgf
