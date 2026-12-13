// SPDX-License-Identifier: GPL-3.0-or-later
// Pocket Grade Free - camera profiles: transfer functions + gamut primaries.
// Input transforms live here and are deliberately separate from creative ops.
#pragma once
#include "core/Mat3.hpp"

namespace pgf {

enum class TransferFunction { Linear, Rec709, SLog3 };

struct Chromaticity { double x, y; };
struct Primaries { Chromaticity r, g, b, w; };

// Camera/input profile IDs. Order must match the OFX choice-menu order.
enum class InputProfile { Rec709 = 0, SLog3SGamut3Cine = 1, SLog3SGamut3 = 2 };

struct ProfileDesc {
    const char* name;
    TransferFunction transfer;
    const Primaries* primaries;
};

extern const Primaries kPrimariesRec709;
extern const Primaries kPrimariesSGamut3;
extern const Primaries kPrimariesSGamut3Cine;

const ProfileDesc& profileDesc(InputProfile p);

// RGB->XYZ built from primaries + white point (no hard-coded matrices).
Mat3 rgbToXyz(const Primaries& p);
// Linear RGB (gamut 'from') -> linear RGB (gamut 'to'). Whites must match (all D65 here).
Mat3 gamutConversion(const Primaries& from, const Primaries& to);

// Scalar transfer functions. decode: encoded -> scene linear. encode: inverse.
// All are defined for negative/over-range values (no clipping); Rec.709 mirrors the sign.
double decode(TransferFunction tf, double v);
double encode(TransferFunction tf, double v);

}  // namespace pgf
