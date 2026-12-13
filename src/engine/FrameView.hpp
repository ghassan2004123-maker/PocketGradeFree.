// SPDX-License-Identifier: GPL-3.0-or-later
// Pocket Grade Free - host-agnostic view of a 32-bit float RGBA image.
#pragma once
#include <cstddef>

namespace pgf {

struct Rect { int x1, y1, x2, y2; };  // x2/y2 exclusive (OFX convention)

struct FrameView {
    void* base = nullptr;     // address of pixel (bounds.x1, bounds.y1)
    std::ptrdiff_t rowBytes = 0;  // may be negative (bottom-up images)
    Rect bounds{0, 0, 0, 0};

    bool contains(int x, int y) const {
        return x >= bounds.x1 && x < bounds.x2 && y >= bounds.y1 && y < bounds.y2;
    }
    float* pixel(int x, int y) const {
        return reinterpret_cast<float*>(static_cast<char*>(base) +
               static_cast<std::ptrdiff_t>(y - bounds.y1) * rowBytes +
               static_cast<std::ptrdiff_t>(x - bounds.x1) * 4 * sizeof(float));
    }
};

}  // namespace pgf
