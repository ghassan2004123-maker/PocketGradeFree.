// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/IBackend.hpp"
#include "core/Pipeline.hpp"

namespace pgf {

namespace {
class CpuBackend final : public IBackend {
public:
    const char* name() const override { return "CPU"; }

    void process(const FrameView& src, const FrameView& dst,
                 const Rect& w, const GradeParams& params) override {
        const PipelineState st = PipelineState::build(params);
        for (int y = w.y1; y < w.y2; ++y) {
            for (int x = w.x1; x < w.x2; ++x) {
                float* d = dst.pixel(x, y);
                if (!src.contains(x, y)) {  // outside source bounds -> transparent black
                    d[0] = d[1] = d[2] = d[3] = 0.0f;
                    continue;
                }
                const float* s = src.pixel(x, y);
                if (params.bypass) {
                    d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; d[3] = s[3];
                } else {
                    processRGBA(st, s, d);
                }
            }
        }
    }
};
}  // namespace

std::unique_ptr<IBackend> createBackend(BackendKind) {
    return std::make_unique<CpuBackend>();
}

}  // namespace pgf
