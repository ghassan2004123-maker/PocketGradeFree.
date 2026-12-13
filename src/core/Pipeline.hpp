// SPDX-License-Identifier: GPL-3.0-or-later
// Pocket Grade Free - per-pixel colour pipeline.
//
//   encoded input -> scene-linear -> linear Rec.709 working space
//     -> [grade modules] -> output gamut -> output encoding
//
// Working space is unbounded float: nothing is clamped anywhere.
#pragma once
#include "core/GradeParams.hpp"

namespace pgf {

// Everything derived from GradeParams that is constant across a frame.
struct PipelineState {
    TransferFunction inTransfer  = TransferFunction::Rec709;
    TransferFunction outTransfer = TransferFunction::Rec709;
    float inToWork[9]  = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    float workToOut[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};

    bool  gradeEnabled = true;
    bool  premultiplied = false;
    float exposureGain = 1.0f;       // 2^stops
    float wbGain[3]    = {1, 1, 1};  // luminance-normalised white-balance gains
    float contrastPow  = 1.0f;
    float saturation   = 1.0f;       // 1 = unchanged

    // True when the whole pipeline is an exact identity: pixels are copied
    // bit-for-bit (no decode/encode round trip, so no rounding error at all).
    bool identity = false;

    // allowIdentityFastPath=false forces the full maths even for neutral settings
    // (used by tests to verify the transforms themselves).
    static PipelineState build(const GradeParams& p, bool allowIdentityFastPath = true);
};

// True if every grade control is at its neutral value (or the module is disabled).
bool isNeutralGrade(const GradeParams& p);

// True if these settings leave every pixel unchanged:
//   bypass, or (Input==Rec.709 or Output==Same as Input) with a neutral grade.
bool isIdentityTransform(const GradeParams& p);

// Process one pixel. rgb is straight (un-premultiplied) in/out.
void processRGB(const PipelineState& s, float rgb[3]);

// Process one RGBA pixel, handling premultiplication; alpha is passed through unchanged.
void processRGBA(const PipelineState& s, const float* in, float* out);

}  // namespace pgf
