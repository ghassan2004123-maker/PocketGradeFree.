// SPDX-License-Identifier: GPL-3.0-or-later
// Pocket Grade Free - plain-data parameter block shared by every backend.
// No OFX types here: a future GPU backend consumes exactly the same struct.
#pragma once
#include "core/ColorSpaces.hpp"

namespace pgf {

enum class OutputMode { Rec709 = 0, SameAsInput = 1 };

// Default values. The OFX layer uses these for its parameter defaults, and the
// unit tests assert that they form an exact identity for Rec.709 footage.
namespace defaults {
constexpr InputProfile kInput        = InputProfile::Rec709;
constexpr OutputMode   kOutput       = OutputMode::Rec709;
constexpr bool         kBypass       = false;
constexpr bool         kGradeEnabled = true;
constexpr double       kExposure     = 0.0;
constexpr double       kContrast     = 0.0;
constexpr double       kTemperature  = 0.0;
constexpr double       kTint         = 0.0;
constexpr double       kSaturation   = 0.0;
}  // namespace defaults

struct GradeParams {
    InputProfile input  = defaults::kInput;
    OutputMode   output = defaults::kOutput;

    bool bypass = defaults::kBypass;  // pass source through untouched
    bool premultiplied = false;       // source RGB is premultiplied by alpha

    bool   gradeEnabled = defaults::kGradeEnabled;  // enable switch for the basic grade module
    double exposure    = defaults::kExposure;       // stops, -5..+5
    double contrast    = defaults::kContrast;       // -100..+100
    double temperature = defaults::kTemperature;    // -100..+100 (+ = warmer)
    double tint        = defaults::kTint;           // -100..+100 (+ = magenta)
    double saturation  = defaults::kSaturation;     // -100..+100 (-100 = monochrome)
};

}  // namespace pgf
