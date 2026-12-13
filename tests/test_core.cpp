// SPDX-License-Identifier: GPL-3.0-or-later
// Dependency-free unit tests: colour core + CPU backend. Exit code 0 = all passed.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <thread>
#include <vector>

#include "core/Pipeline.hpp"
#include "engine/IBackend.hpp"

using namespace pgf;

static int g_failures = 0, g_checks = 0;
#define CHECK(cond, msg) do { ++g_checks; if (!(cond)) { std::printf("FAIL: %s  (%s:%d)\n", msg, __FILE__, __LINE__); ++g_failures; } } while (0)
static bool closeTo(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
static bool sameBits(float a, float b) { return std::memcmp(&a, &b, sizeof(float)) == 0; }

// Deterministic pseudo-random floats (so failures are reproducible).
struct Lcg {
    uint32_t s = 12345u;
    float next() { s = s * 1664525u + 1013904223u; return static_cast<float>((s >> 8) & 0xFFFF) / 65535.0f; }
};

// ---------------------------------------------------------------- TASK 1 / 4: defaults
static void testDefaults() {
    const GradeParams d;  // default-constructed == the OFX defaults (shared constants)
    CHECK(d.input == InputProfile::Rec709, "default Camera Input is Rec.709");
    CHECK(d.output == OutputMode::Rec709, "default Output is Rec.709");
    CHECK(d.gradeEnabled && !d.bypass, "default: grade enabled, bypass off");
    CHECK(d.exposure == 0 && d.contrast == 0 && d.temperature == 0 && d.tint == 0 && d.saturation == 0,
          "default: all sliders neutral");
    CHECK(isIdentityTransform(d), "default settings are declared an identity");

    // Bit-exact identity over a large sweep: SDR, super-white, negatives, tiny values, alpha, NaN/Inf.
    const PipelineState st = PipelineState::build(d);
    CHECK(st.identity, "default pipeline takes the exact-identity path");
    Lcg rng;
    bool allExact = true;
    for (int i = 0; i < 200000; ++i) {
        float in[4] = {rng.next() * 2.0f - 0.25f, rng.next(), rng.next() * 8.0f, rng.next()}, out[4];
        processRGBA(st, in, out);
        for (int c = 0; c < 4; ++c) allExact &= sameBits(in[c], out[c]);
    }
    const float edge[][4] = {{0,0,0,0},{-1,-1,-1,1},{1e30f,1e-30f,0.5f,1},{NAN,INFINITY,-INFINITY,0.5f}};
    for (const auto& e : edge) { float out[4]; processRGBA(st, e, out); for (int c = 0; c < 4; ++c) allExact &= sameBits(e[c], out[c]); }
    CHECK(allExact, "default settings: output is bit-for-bit identical to input (200k pixels + edge cases)");

    // Same through the full maths (fast path disabled): must still be identity within float rounding.
    const PipelineState full = PipelineState::build(d, /*allowIdentityFastPath=*/false);
    CHECK(!full.identity, "fast path can be disabled for testing");
    double worst = 0;
    Lcg r2;
    for (int i = 0; i < 100000; ++i) {
        float rgb[3] = {r2.next(), r2.next(), r2.next()}, ref[3] = {rgb[0], rgb[1], rgb[2]};
        processRGB(full, rgb);
        for (int c = 0; c < 3; ++c) worst = std::fmax(worst, std::fabs(rgb[c] - ref[c]));
    }
    CHECK(worst < 3e-6, "Rec.709->Rec.709 full-math round trip error < 3e-6");

    // Identity detection must be conservative: any real change turns the fast path off.
    { GradeParams p; p.exposure = 0.01;                    CHECK(!isIdentityTransform(p), "exposure != 0 is not identity"); }
    { GradeParams p; p.contrast = -0.5;                    CHECK(!isIdentityTransform(p), "contrast != 0 is not identity"); }
    { GradeParams p; p.temperature = 1;                    CHECK(!isIdentityTransform(p), "temperature != 0 is not identity"); }
    { GradeParams p; p.tint = 1;                           CHECK(!isIdentityTransform(p), "tint != 0 is not identity"); }
    { GradeParams p; p.saturation = 1;                     CHECK(!isIdentityTransform(p), "saturation != 0 is not identity"); }
    { GradeParams p; p.exposure = 2; p.gradeEnabled = false; CHECK(isIdentityTransform(p), "disabled grade module is identity"); }
    { GradeParams p; p.input = InputProfile::SLog3SGamut3Cine; CHECK(!isIdentityTransform(p), "S-Log3 -> Rec.709 is not identity"); }
    { GradeParams p; p.input = InputProfile::SLog3SGamut3Cine; p.output = OutputMode::SameAsInput;
      CHECK(isIdentityTransform(p), "S-Log3 -> Same as Input with neutral grade is identity"); }
    { GradeParams p; p.bypass = true; p.input = InputProfile::SLog3SGamut3; p.exposure = 3; CHECK(isIdentityTransform(p), "bypass is identity"); }
}

// ---------------------------------------------------------------- S-Log3 / transfer functions
static void testTransfers() {
    const TransferFunction S = TransferFunction::SLog3;
    CHECK(closeTo(decode(S, 420.0 / 1023.0), 0.18, 1e-12), "S-Log3: code 420/1023 -> 18% grey");
    CHECK(closeTo(encode(S, 0.18), 420.0 / 1023.0, 1e-12), "S-Log3: 18% grey -> code 420/1023 (0.410557)");
    CHECK(closeTo(encode(S, 0.18), 0.410557, 1e-6), "S-Log3: 18% grey = 0.410557 (Sony published value)");
    CHECK(closeTo(encode(S, 0.0), 95.0 / 1023.0, 1e-12), "S-Log3: 0 -> code 95/1023 (0.092864)");
    CHECK(closeTo(decode(S, 95.0 / 1023.0), 0.0, 1e-12), "S-Log3: code 95/1023 -> 0");
    CHECK(closeTo(decode(S, 1.0), 38.42, 0.05), "S-Log3: code 1.0 -> ~38.4 linear (Sony: 38.42)");
    // knee continuity at both branches
    const double knee = 171.2102946929 / 1023.0, e = 1e-9;
    CHECK(closeTo(decode(S, knee - e), decode(S, knee + e), 1e-6), "S-Log3 decode continuous at knee");
    CHECK(closeTo(encode(S, 0.01125 - 1e-12), encode(S, 0.01125 + 1e-12), 1e-9), "S-Log3 encode continuous at knee");
    CHECK(closeTo(encode(S, 0.01125), knee, 1e-9), "S-Log3 knee: linear 0.01125 <-> code 171.21/1023");
    // monotonic over a wide range
    bool mono = true; double prev = -1e9;
    for (double y = -0.02; y < 30.0; y += 0.003) { double v = encode(S, y); mono &= (v > prev); prev = v; }
    CHECK(mono, "S-Log3 encode is strictly monotonic");

    const double vals[] = {-0.05, -0.001, 0.0, 0.004, 0.01125, 0.02, 0.18, 0.5, 1.0, 8.0, 40.0};
    for (TransferFunction tf : {TransferFunction::Rec709, TransferFunction::SLog3})
        for (double v : vals)
            CHECK(closeTo(decode(tf, encode(tf, v)), v, 1e-9 * (1 + std::fabs(v))), "transfer round trip");
    CHECK(closeTo(encode(TransferFunction::Rec709, 0.18), 0.4092, 5e-4), "Rec.709 OETF at 18% grey = 0.409");
    CHECK(closeTo(encode(TransferFunction::Rec709, 1.0), 1.0, 1e-12), "Rec.709 OETF: 1.0 -> 1.0");
    CHECK(closeTo(encode(TransferFunction::Rec709, -0.2), -encode(TransferFunction::Rec709, 0.2), 1e-12), "Rec.709 OETF mirrors negatives");
}

// ---------------------------------------------------------------- matrices
static void testGamuts() {
    const Mat3 xyz = rgbToXyz(kPrimariesRec709);
    CHECK(closeTo(xyz.m[0], 0.4124, 5e-4) && closeTo(xyz.m[4], 0.7152, 5e-4) && closeTo(xyz.m[8], 0.9505, 5e-4),
          "Rec.709 RGB->XYZ matches BT.709");
    const Mat3 cine = gamutConversion(kPrimariesSGamut3Cine, kPrimariesRec709);
    CHECK(closeTo(cine.m[0], 1.62695, 2e-4) && closeTo(cine.m[1], -0.54014, 2e-4) && closeTo(cine.m[2], -0.08681, 2e-4),
          "S-Gamut3.Cine -> Rec.709 first row matches Sony published matrix");
    const Mat3 sg3 = gamutConversion(kPrimariesSGamut3, kPrimariesRec709);
    CHECK(closeTo(sg3.m[0], 1.87792, 2e-4) && closeTo(sg3.m[1], -0.79417, 2e-4), "S-Gamut3 -> Rec.709 first row");
    for (const Primaries* p : {&kPrimariesSGamut3, &kPrimariesSGamut3Cine}) {
        const Mat3 m = gamutConversion(*p, kPrimariesRec709);
        for (int r = 0; r < 3; ++r) CHECK(closeTo(m.m[r*3] + m.m[r*3+1] + m.m[r*3+2], 1.0, 1e-9), "gamut matrix preserves white");
        const Mat3 id = m * gamutConversion(kPrimariesRec709, *p);
        for (int i = 0; i < 9; ++i) CHECK(closeTo(id.m[i], (i % 4 == 0) ? 1.0 : 0.0, 1e-9), "gamut matrix round trip");
    }
}

// ---------------------------------------------------------------- input/output transforms
static void testIoTransforms() {
    // Full-math round trip for every input profile with Output = Same as Input.
    for (InputProfile ip : {InputProfile::Rec709, InputProfile::SLog3SGamut3Cine, InputProfile::SLog3SGamut3}) {
        GradeParams p; p.input = ip; p.output = OutputMode::SameAsInput;
        const PipelineState st = PipelineState::build(p, false);
        Lcg rng; double worst = 0;
        for (int i = 0; i < 50000; ++i) {
            float rgb[3] = {rng.next(), rng.next(), rng.next()}, ref[3] = {rgb[0], rgb[1], rgb[2]};
            processRGB(st, rgb);
            for (int c = 0; c < 3; ++c) worst = std::fmax(worst, std::fabs(rgb[c] - ref[c]));
        }
        CHECK(worst < 5e-5, "input->output 'Same as Input' round trip is transparent");
    }
    // S-Log3 mid grey -> Rec.709: 0.410557 -> linear 0.18 -> OETF 0.4092, neutral stays neutral.
    for (InputProfile ip : {InputProfile::SLog3SGamut3Cine, InputProfile::SLog3SGamut3}) {
        GradeParams p; p.input = ip;
        const PipelineState st = PipelineState::build(p);
        for (double lin : {0.0, 0.05, 0.18, 0.5, 1.0, 4.0}) {
            const float code = static_cast<float>(encode(TransferFunction::SLog3, lin));
            float rgb[3] = {code, code, code};
            processRGB(st, rgb);
            CHECK(closeTo(rgb[0], rgb[1], 2e-6) && closeTo(rgb[1], rgb[2], 2e-6), "S-Log3 neutral stays neutral (white preserved)");
            CHECK(closeTo(rgb[1], encode(TransferFunction::Rec709, lin), 2e-5), "S-Log3 neutral -> Rec.709 OETF of the same linear value");
        }
    }
    // The two gamuts must give different results for a saturated colour.
    { GradeParams a, b; a.input = InputProfile::SLog3SGamut3Cine; b.input = InputProfile::SLog3SGamut3;
      float x[3] = {0.5f, 0.35f, 0.3f}, y[3] = {0.5f, 0.35f, 0.3f};
      processRGB(PipelineState::build(a), x); processRGB(PipelineState::build(b), y);
      CHECK(std::fabs(x[0] - y[0]) > 1e-3, "S-Gamut3 and S-Gamut3.Cine are distinct transforms"); }
    // Output=Rec.709 differs from Same as Input for log footage.
    { GradeParams a, b; a.input = b.input = InputProfile::SLog3SGamut3Cine; b.output = OutputMode::SameAsInput;
      float x[3] = {0.5f, 0.4f, 0.3f}, y[3] = {0.5f, 0.4f, 0.3f};
      processRGB(PipelineState::build(a), x); processRGB(PipelineState::build(b), y);
      CHECK(std::fabs(x[1] - y[1]) > 1e-2, "Output=Rec.709 differs from Same as Input"); }
    // Exposure applied to log footage in 'Same as Input': +1 stop doubles scene-linear.
    { GradeParams p; p.input = InputProfile::SLog3SGamut3Cine; p.output = OutputMode::SameAsInput; p.exposure = 1.0;
      const float code = static_cast<float>(encode(TransferFunction::SLog3, 0.18));
      float rgb[3] = {code, code, code}; processRGB(PipelineState::build(p), rgb);
      CHECK(closeTo(decode(TransferFunction::SLog3, rgb[1]), 0.36, 1e-4), "S-Log3 +1 stop exposure doubles linear"); }
    // No clipping, no NaN.
    { GradeParams p; p.input = InputProfile::SLog3SGamut3Cine; const PipelineState st = PipelineState::build(p);
      float hi[3] = {0.95f, 0.95f, 0.95f}; processRGB(st, hi); CHECK(hi[0] > 1.0f, "highlights not clipped at 1.0");
      float sat[3] = {0.1f, 0.6f, 0.1f}; processRGB(st, sat); CHECK(sat[0] < 0.0f, "out-of-gamut negatives preserved");
      float bad[3] = {1e30f, NAN, INFINITY}; processRGB(st, bad);
      for (float c : bad) CHECK(std::isfinite(c), "NaN/Inf never emitted by a transform"); }
}

// ---------------------------------------------------------------- grade ops
static void testGrade() {
    auto grey = [](double lin) { float v = (float)encode(TransferFunction::Rec709, lin); return std::vector<float>{v, v, v}; };
    { GradeParams p; p.exposure = 1.0; auto g = grey(0.18); processRGB(PipelineState::build(p), g.data());
      CHECK(closeTo(decode(TransferFunction::Rec709, g[1]), 0.36, 1e-4), "exposure +1 stop doubles linear"); }
    { GradeParams p; p.contrast = 80.0; auto g = grey(0.18), r = g; processRGB(PipelineState::build(p), g.data());
      CHECK(closeTo(g[0], r[0], 1e-5), "contrast leaves 18% grey fixed");
      auto hi = grey(0.5); processRGB(PipelineState::build(p), hi.data());
      CHECK(hi[0] > encode(TransferFunction::Rec709, 0.5), "positive contrast brightens highlights"); }
    { GradeParams p; p.temperature = 60.0; auto g = grey(0.18); processRGB(PipelineState::build(p), g.data());
      const double y = 0.2126*decode(TransferFunction::Rec709, g[0]) + 0.7152*decode(TransferFunction::Rec709, g[1]) + 0.0722*decode(TransferFunction::Rec709, g[2]);
      CHECK(closeTo(y, 0.18, 1e-4), "temperature preserves luminance"); CHECK(g[0] > g[2], "positive temperature is warmer"); }
    { GradeParams p; p.tint = 60.0; auto g = grey(0.18); processRGB(PipelineState::build(p), g.data());
      CHECK(g[1] < g[0] && g[1] < g[2], "positive tint is magenta (green reduced)"); }
    { GradeParams p; p.saturation = -100.0; float rgb[3] = {0.8f, 0.3f, 0.1f}; processRGB(PipelineState::build(p), rgb);
      CHECK(closeTo(rgb[0], rgb[1], 1e-5) && closeTo(rgb[1], rgb[2], 1e-5), "saturation -100 is monochrome"); }
    { GradeParams p; p.exposure = 1.0; p.gradeEnabled = false; float rgb[3] = {0.8f, 0.3f, 0.1f}, ref[3] = {0.8f, 0.3f, 0.1f};
      processRGB(PipelineState::build(p), rgb); CHECK(sameBits(rgb[0], ref[0]) && sameBits(rgb[2], ref[2]), "disabled grade module changes nothing"); }
}

// ---------------------------------------------------------------- alpha / premultiplication
static void testAlpha() {
    GradeParams p; p.exposure = 1.0; p.premultiplied = true;
    const PipelineState st = PipelineState::build(p);
    const float in[4] = {0.2f, 0.2f, 0.2f, 0.5f}; float out[4];
    processRGBA(st, in, out);
    CHECK(out[3] == 0.5f, "alpha preserved (premultiplied path)");
    float straight[3] = {0.4f, 0.4f, 0.4f}; GradeParams q = p; q.premultiplied = false;
    processRGB(PipelineState::build(q), straight);
    CHECK(closeTo(out[0], straight[0] * 0.5f, 1e-5), "premultiplied path == straight path * alpha");
    const float zero[4] = {0.1f, 0.2f, 0.3f, 0.0f}; processRGBA(st, zero, out);
    CHECK(out[0] == 0.1f && out[3] == 0.0f, "alpha 0 pixels untouched");
    // alpha untouched for every profile/mode, including values outside 0..1
    Lcg rng; bool ok = true;
    for (InputProfile ip : {InputProfile::Rec709, InputProfile::SLog3SGamut3Cine, InputProfile::SLog3SGamut3})
        for (OutputMode om : {OutputMode::Rec709, OutputMode::SameAsInput})
            for (bool pre : {false, true}) {
                GradeParams g; g.input = ip; g.output = om; g.premultiplied = pre; g.saturation = 20;
                const PipelineState s = PipelineState::build(g);
                for (int i = 0; i < 2000; ++i) { float a = rng.next() * 1.5f - 0.2f, v[4] = {rng.next(), rng.next(), rng.next(), a}, o[4];
                    processRGBA(s, v, o); ok &= sameBits(o[3], a); }
            }
    CHECK(ok, "alpha channel is bit-exact in every mode");
}

// ---------------------------------------------------------------- backend: windows, stride, threads, bypass
struct Image {
    int w, h; std::ptrdiff_t stride; bool bottomUp; std::vector<char> mem; FrameView view;
    Image(int w_, int h_, int x0 = 0, int y0 = 0, int pad = 0, bool bu = false) : w(w_), h(h_), bottomUp(bu) {
        stride = static_cast<std::ptrdiff_t>(w) * 16 + pad;
        mem.assign(static_cast<size_t>(stride) * h, 0);
        view.bounds = Rect{x0, y0, x0 + w, y0 + h};
        view.rowBytes = bu ? -stride : stride;
        view.base = bu ? mem.data() + stride * (h - 1) : mem.data();
    }
};
static void fillRandom(Image& im, uint32_t seed) {
    Lcg r; r.s = seed;
    for (int y = im.view.bounds.y1; y < im.view.bounds.y2; ++y)
        for (int x = im.view.bounds.x1; x < im.view.bounds.x2; ++x) { float* p = im.view.pixel(x, y); for (int c = 0; c < 4; ++c) p[c] = r.next(); }
}
static bool imagesEqual(const Image& a, const Image& b, const Rect& r) {
    for (int y = r.y1; y < r.y2; ++y) for (int x = r.x1; x < r.x2; ++x)
        for (int c = 0; c < 4; ++c) if (!sameBits(a.view.pixel(x, y)[c], b.view.pixel(x, y)[c])) return false;
    return true;
}

static void testBackend() {
    auto be = createBackend(BackendKind::Cpu);
    GradeParams p; p.input = InputProfile::SLog3SGamut3Cine; p.exposure = 0.7; p.contrast = 25; p.saturation = 15; p.tint = 10;
    const int W = 67, H = 41;  // odd sizes on purpose

    Image src(W, H); fillRandom(src, 7);
    Image whole(W, H); be->process(src.view, whole.view, Rect{0, 0, W, H}, p);

    // 1. Tiling: any partition of the frame gives bit-identical output.
    Image tiled(W, H);
    for (int ty = 0; ty < H; ty += 13) for (int tx = 0; tx < W; tx += 17)
        be->process(src.view, tiled.view, Rect{tx, ty, std::min(tx + 17, W), std::min(ty + 13, H)}, p);
    CHECK(imagesEqual(whole, tiled, Rect{0, 0, W, H}), "tiled rendering == whole-frame rendering (bit exact)");

    // 2. Multithreading: concurrent bands == single thread.
    Image mt(W, H); std::vector<std::thread> th;
    for (int t = 0; t < 8; ++t) { int y1 = H * t / 8, y2 = H * (t + 1) / 8;
        th.emplace_back([&, y1, y2] { be->process(src.view, mt.view, Rect{0, y1, W, y2}, p); }); }
    for (auto& t : th) t.join();
    CHECK(imagesEqual(whole, mt, Rect{0, 0, W, H}), "8-thread rendering == single-thread (bit exact)");

    // 3. Window is respected: nothing written outside it.
    Image guard(W, H); for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) for (int c = 0; c < 4; ++c) guard.view.pixel(x, y)[c] = 7.0f;
    be->process(src.view, guard.view, Rect{10, 5, 30, 20}, p);
    bool outsideUntouched = true, insideWritten = true;
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) { const bool in = x >= 10 && x < 30 && y >= 5 && y < 20;
        const bool sentinel = guard.view.pixel(x, y)[0] == 7.0f && guard.view.pixel(x, y)[3] == 7.0f;
        if (!in && !sentinel) outsideUntouched = false;
        if (in && sentinel) insideWritten = false;
    }
    CHECK(outsideUntouched, "pixels outside the render window are never written");
    CHECK(insideWritten, "pixels inside the render window are written");

    // 4. Row padding (stride > width*16) and bottom-up images (negative rowBytes), and non-zero origins.
    Image srcP(W, H, -5, 9, 48, false); fillRandom(srcP, 7);
    Image dstP(W, H, -5, 9, 32, true);
    be->process(srcP.view, dstP.view, srcP.view.bounds, p);
    bool sameLogical = true;
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x)
        for (int c = 0; c < 4; ++c) sameLogical &= sameBits(dstP.view.pixel(x - 5, y + 9)[c], whole.view.pixel(x, y)[c]);
    CHECK(sameLogical, "padded stride + bottom-up (negative rowBytes) + offset origin give identical pixels");

    // 5. Source smaller than destination window -> transparent black outside source, no crash.
    Image small(10, 10); fillRandom(small, 3); Image big(20, 20);
    for (int y = 0; y < 20; ++y) for (int x = 0; x < 20; ++x) for (int c = 0; c < 4; ++c) big.view.pixel(x, y)[c] = 9.0f;
    be->process(small.view, big.view, Rect{0, 0, 20, 20}, p);
    CHECK(big.view.pixel(15, 15)[0] == 0.0f && big.view.pixel(15, 15)[3] == 0.0f, "outside source bounds -> transparent black");
    CHECK(big.view.pixel(5, 5)[3] == small.view.pixel(5, 5)[3], "inside source bounds -> alpha preserved");

    // 6. Alpha preserved bit-exactly through the whole backend.
    bool alphaOk = true;
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) alphaOk &= sameBits(whole.view.pixel(x, y)[3], src.view.pixel(x, y)[3]);
    CHECK(alphaOk, "backend preserves alpha bit-exactly");

    // 7. Bypass: bit-exact copy, even with extreme settings.
    GradeParams b = p; b.bypass = true; b.exposure = 5;
    Image byp(W, H); be->process(src.view, byp.view, Rect{0, 0, W, H}, b);
    CHECK(imagesEqual(src, byp, Rect{0, 0, W, H}), "bypass output == source (bit exact)");

    // 8. Default settings through the backend: bit-exact copy (Rec.709 footage untouched).
    GradeParams d; Image def(W, H); be->process(src.view, def.view, Rect{0, 0, W, H}, d);
    CHECK(imagesEqual(src, def, Rect{0, 0, W, H}), "default settings through backend == source (bit exact)");

    // 9. In-place processing (dst == src memory) is safe for a pointwise pipeline.
    Image inplace(W, H); fillRandom(inplace, 7);
    be->process(inplace.view, inplace.view, Rect{0, 0, W, H}, p);
    CHECK(imagesEqual(whole, inplace, Rect{0, 0, W, H}), "in-place render == out-of-place render");
}

int main() {
    testDefaults();
    testTransfers();
    testGamuts();
    testIoTransforms();
    testGrade();
    testAlpha();
    testBackend();
    std::printf("%d checks, %d failed\n", g_checks, g_failures);
    std::printf(g_failures ? "TESTS FAILED\n" : "All tests passed\n");
    return g_failures ? 1 : 0;
}
