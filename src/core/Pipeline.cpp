// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/Pipeline.hpp"
#include <algorithm>
#include <cmath>

namespace pgf {

static constexpr float kPivot = 0.18f;  // scene-linear middle grey
// Rec.709 luma weights (working space primaries are Rec.709).
static constexpr float kLumaR = 0.2126f, kLumaG = 0.7152f, kLumaB = 0.0722f;

static void toFloat(const Mat3& m, float out[9]) {
    for (int i = 0; i < 9; ++i) out[i] = static_cast<float>(m.m[i]);
}

bool isNeutralGrade(const GradeParams& p) {
    return !p.gradeEnabled ||
           (p.exposure == 0.0 && p.contrast == 0.0 && p.temperature == 0.0 &&
            p.tint == 0.0 && p.saturation == 0.0);
}

bool isIdentityTransform(const GradeParams& p) {
    if (p.bypass) return true;
    const bool transformsCancel =
        (p.output == OutputMode::SameAsInput) || (p.input == InputProfile::Rec709);
    return transformsCancel && isNeutralGrade(p);
}

PipelineState PipelineState::build(const GradeParams& p, bool allowIdentityFastPath) {
    PipelineState s;
    s.identity = allowIdentityFastPath && isIdentityTransform(p);
    const ProfileDesc& in = profileDesc(p.input);
    s.inTransfer = in.transfer;
    toFloat(gamutConversion(*in.primaries, kPrimariesRec709), s.inToWork);

    if (p.output == OutputMode::SameAsInput) {
        s.outTransfer = in.transfer;
        toFloat(gamutConversion(kPrimariesRec709, *in.primaries), s.workToOut);
    } else {
        s.outTransfer = TransferFunction::Rec709;  // workToOut stays identity
    }

    s.premultiplied = p.premultiplied;
    s.gradeEnabled  = p.gradeEnabled;

    s.exposureGain = static_cast<float>(std::exp2(p.exposure));
    s.contrastPow  = static_cast<float>(std::exp2(p.contrast / 100.0 * 0.5));  // 0.707..1.414
    s.saturation   = static_cast<float>(std::max(0.0, 1.0 + p.saturation / 100.0));

    // White balance as per-channel gains (max +-0.5 stop), normalised so that
    // luminance of a neutral is unchanged. Temperature: R up / B down. Tint: G down = magenta.
    const double k = p.temperature / 100.0 * 0.5;
    const double t = p.tint / 100.0 * 0.5;
    double gr = std::exp2(k), gg = std::exp2(-t), gb = std::exp2(-k);
    const double norm = kLumaR * gr + kLumaG * gg + kLumaB * gb;
    s.wbGain[0] = static_cast<float>(gr / norm);
    s.wbGain[1] = static_cast<float>(gg / norm);
    s.wbGain[2] = static_cast<float>(gb / norm);
    return s;
}

static inline float pivotPow(float x, float p) {
    const float r = kPivot * std::pow(std::fabs(x) / kPivot, p);
    return x < 0.0f ? -r : r;
}

static inline void applyMat(const float* m, const float in[3], float out[3]) {
    out[0] = m[0] * in[0] + m[1] * in[1] + m[2] * in[2];
    out[1] = m[3] * in[0] + m[4] * in[1] + m[5] * in[2];
    out[2] = m[6] * in[0] + m[7] * in[1] + m[8] * in[2];
}

void processRGB(const PipelineState& s, float rgb[3]) {
    if (s.identity) return;
    float lin[3], w[3];
    for (int i = 0; i < 3; ++i)
        lin[i] = static_cast<float>(decode(s.inTransfer, rgb[i]));
    applyMat(s.inToWork, lin, w);

    if (s.gradeEnabled) {
        // 1. white balance + exposure (pure gains in linear light)
        for (int i = 0; i < 3; ++i) w[i] *= s.wbGain[i] * s.exposureGain;
        // 2. contrast: power curve around scene-linear middle grey
        if (s.contrastPow != 1.0f)
            for (int i = 0; i < 3; ++i) w[i] = pivotPow(w[i], s.contrastPow);
        // 3. saturation: scale chroma around Rec.709 luma
        if (s.saturation != 1.0f) {
            const float y = kLumaR * w[0] + kLumaG * w[1] + kLumaB * w[2];
            for (int i = 0; i < 3; ++i) w[i] = y + s.saturation * (w[i] - y);
        }
    }

    float out[3];
    applyMat(s.workToOut, w, out);
    for (int i = 0; i < 3; ++i) {
        float v = static_cast<float>(encode(s.outTransfer, out[i]));
        rgb[i] = std::isfinite(v) ? v : 0.0f;  // never emit NaN/Inf
    }
}

void processRGBA(const PipelineState& s, const float* in, float* out) {
    if (s.identity) {  // exact copy, including NaN payloads, alpha, premultiplied values
        out[0] = in[0]; out[1] = in[1]; out[2] = in[2]; out[3] = in[3];
        return;
    }
    const float a = in[3];
    float rgb[3] = {in[0], in[1], in[2]};
    if (s.premultiplied) {
        if (a <= 0.0f) {  // fully transparent: nothing to grade
            out[0] = in[0]; out[1] = in[1]; out[2] = in[2]; out[3] = a;
            return;
        }
        for (float& c : rgb) c /= a;
    }
    processRGB(s, rgb);
    if (s.premultiplied)
        for (float& c : rgb) c *= a;
    out[0] = rgb[0]; out[1] = rgb[1]; out[2] = rgb[2];
    out[3] = a;  // alpha is always preserved
}

}  // namespace pgf
