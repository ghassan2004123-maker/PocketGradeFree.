// SPDX-License-Identifier: GPL-3.0-or-later
// Pocket Grade Free - processing backend interface.
//
// The OFX layer talks ONLY to this interface. CpuBackend is the reference
// implementation. A future OpenCL (or other) backend implements the same
// interface, consumes the same GradeParams, and is selected in createBackend();
// nothing in src/ofx/ or src/core/ has to change.
#pragma once
#include <memory>
#include "core/GradeParams.hpp"
#include "engine/FrameView.hpp"

namespace pgf {

enum class BackendKind { Cpu };  // + OpenCL later

class IBackend {
public:
    virtual ~IBackend() = default;
    virtual const char* name() const = 0;
    // Must be thread-safe: called concurrently on disjoint windows.
    virtual void process(const FrameView& src, const FrameView& dst,
                         const Rect& window, const GradeParams& params) = 0;
};

std::unique_ptr<IBackend> createBackend(BackendKind kind);

}  // namespace pgf
