// SPDX-License-Identifier: GPL-3.0-or-later
// Pocket Grade Free - OpenFX plugin layer (prototype 0.1).
// This file only maps OFX parameters/images to pgf::GradeParams / pgf::FrameView
// and delegates all pixel work to pgf::IBackend.
#include <memory>

#include "ofxsImageEffect.h"
#include "ofxsProcessing.H"

#include "core/GradeParams.hpp"
#include "core/Pipeline.hpp"
#include "engine/FrameView.hpp"
#include "engine/IBackend.hpp"

namespace {

constexpr const char* kPluginName       = "Pocket Grade Free";
constexpr const char* kPluginGroup      = "Pocket Grade Free";
constexpr const char* kPluginIdentifier = "org.pocketgradefree.PocketGradeFree";
constexpr int kVersionMajor = 0;
constexpr int kVersionMinor = 1;

// Parameter script names (stable IDs: changing them breaks saved projects).
constexpr const char* kBypass      = "bypass";
constexpr const char* kInput       = "inputProfile";
constexpr const char* kOutput      = "outputMode";
constexpr const char* kGradeOn     = "gradeEnable";
constexpr const char* kExposure    = "exposure";
constexpr const char* kContrast    = "contrast";
constexpr const char* kTemperature = "temperature";
constexpr const char* kTint        = "tint";
constexpr const char* kSaturation  = "saturation";

// ---- image processor: adapts OFX tiling/threading to the backend ----
class PGProcessor : public OFX::ImageProcessor {
public:
    PGProcessor(OFX::ImageEffect& effect, pgf::IBackend& backend, const pgf::GradeParams& params)
        : OFX::ImageProcessor(effect), backend_(backend), params_(params) {}

    void multiThreadProcessImages(OfxRectI w) override {
        backend_.process(toView(_srcImg), toView(_dstImg), pgf::Rect{w.x1, w.y1, w.x2, w.y2}, params_);
    }

private:
    static pgf::FrameView toView(OFX::Image* img) {
        const OfxRectI b = img->getBounds();
        pgf::FrameView v;
        v.base = img->getPixelData();
        v.rowBytes = static_cast<std::ptrdiff_t>(img->getRowBytes());
        v.bounds = pgf::Rect{b.x1, b.y1, b.x2, b.y2};
        return v;
    }
    pgf::IBackend& backend_;
    pgf::GradeParams params_;
};

// ---- effect instance ----
class PGPlugin : public OFX::ImageEffect {
public:
    explicit PGPlugin(OfxImageEffectHandle handle)
        : OFX::ImageEffect(handle), backend_(pgf::createBackend(pgf::BackendKind::Cpu)) {
        dstClip_ = fetchClip(kOfxImageEffectOutputClipName);
        srcClip_ = fetchClip(kOfxImageEffectSimpleSourceClipName);
        bypass_      = fetchBooleanParam(kBypass);
        input_       = fetchChoiceParam(kInput);
        output_      = fetchChoiceParam(kOutput);
        gradeOn_     = fetchBooleanParam(kGradeOn);
        exposure_    = fetchDoubleParam(kExposure);
        contrast_    = fetchDoubleParam(kContrast);
        temperature_ = fetchDoubleParam(kTemperature);
        tint_        = fetchDoubleParam(kTint);
        saturation_  = fetchDoubleParam(kSaturation);
    }

    void render(const OFX::RenderArguments& args) override {
        std::unique_ptr<OFX::Image> dst(dstClip_->fetchImage(args.time));
        std::unique_ptr<OFX::Image> src(srcClip_->fetchImage(args.time));
        if (!dst || !src) OFX::throwSuiteStatusException(kOfxStatFailed);

        // Prototype supports 32-bit float RGBA only (what Resolve delivers to OFX).
        if (dst->getPixelDepth() != OFX::eBitDepthFloat || dst->getPixelComponents() != OFX::ePixelComponentRGBA ||
            src->getPixelDepth() != OFX::eBitDepthFloat || src->getPixelComponents() != OFX::ePixelComponentRGBA)
            OFX::throwSuiteStatusException(kOfxStatErrUnsupported);

        pgf::GradeParams p = readParams(args.time);
        p.premultiplied = (src->getPreMultiplication() == OFX::eImagePreMultiplied);

        PGProcessor proc(*this, *backend_, p);
        proc.setDstImg(dst.get());
        proc.setSrcImg(src.get());
        proc.setRenderWindow(args.renderWindow);
        proc.process();
    }

    bool isIdentity(const OFX::IsIdentityArguments& args, OFX::Clip*& identityClip, double& identityTime) override {
        if (pgf::isIdentityTransform(readParams(args.time))) {  // bypass OR neutral settings
            identityClip = srcClip_;
            identityTime = args.time;
            return true;
        }
        return false;
    }

private:
    pgf::GradeParams readParams(double t) const {
        pgf::GradeParams p;
        p.bypass       = bypass_->getValueAtTime(t);
        p.input        = static_cast<pgf::InputProfile>(input_->getValueAtTime(t));
        p.output       = static_cast<pgf::OutputMode>(output_->getValueAtTime(t));
        p.gradeEnabled = gradeOn_->getValueAtTime(t);
        p.exposure     = exposure_->getValueAtTime(t);
        p.contrast     = contrast_->getValueAtTime(t);
        p.temperature  = temperature_->getValueAtTime(t);
        p.tint         = tint_->getValueAtTime(t);
        p.saturation   = saturation_->getValueAtTime(t);
        return p;
    }

    std::unique_ptr<pgf::IBackend> backend_;
    OFX::Clip *dstClip_ = nullptr, *srcClip_ = nullptr;
    OFX::BooleanParam *bypass_ = nullptr, *gradeOn_ = nullptr;
    OFX::ChoiceParam *input_ = nullptr, *output_ = nullptr;
    OFX::DoubleParam *exposure_ = nullptr, *contrast_ = nullptr, *temperature_ = nullptr,
                     *tint_ = nullptr, *saturation_ = nullptr;
};

// ---- descriptor helpers ----
OFX::DoubleParamDescriptor* defineSlider(OFX::ImageEffectDescriptor& d, OFX::PageParamDescriptor* page,
                                         OFX::GroupParamDescriptor* group, const char* name, const char* label,
                                         const char* hint, double def, double lo, double hi, double inc, int digits) {
    OFX::DoubleParamDescriptor* p = d.defineDoubleParam(name);
    p->setLabel(label);
    p->setHint(hint);
    p->setDefault(def);
    p->setRange(lo, hi);
    p->setDisplayRange(lo, hi);
    p->setIncrement(inc);
    p->setDigits(digits);
    p->setDoubleType(OFX::eDoubleTypePlain);
    if (group) p->setParent(*group);
    page->addChild(*p);
    return p;
}

class PGFactory : public OFX::PluginFactoryHelper<PGFactory> {
public:
    PGFactory() : OFX::PluginFactoryHelper<PGFactory>(kPluginIdentifier, kVersionMajor, kVersionMinor) {}
    void load() override {}
    void unload() override {}

    void describe(OFX::ImageEffectDescriptor& desc) override {
        desc.setLabels(kPluginName, kPluginName, kPluginName);
        desc.setPluginGrouping(kPluginGroup);
        desc.setPluginDescription("Free, open-source (GPL-3.0) colour grading with camera input transforms. CPU prototype.");
        desc.addSupportedContext(OFX::eContextFilter);
        desc.addSupportedContext(OFX::eContextGeneral);
        desc.addSupportedBitDepth(OFX::eBitDepthFloat);
        desc.setSingleInstance(false);
        desc.setHostFrameThreading(false);
        desc.setSupportsMultiResolution(true);
        desc.setSupportsTiles(true);
        desc.setTemporalClipAccess(false);
        desc.setRenderTwiceAlways(false);
        desc.setSupportsMultipleClipPARs(false);
        desc.setRenderThreadSafety(OFX::eRenderFullySafe);
    }

    void describeInContext(OFX::ImageEffectDescriptor& desc, OFX::ContextEnum) override {
        OFX::ClipDescriptor* src = desc.defineClip(kOfxImageEffectSimpleSourceClipName);
        src->addSupportedComponent(OFX::ePixelComponentRGBA);
        src->setTemporalClipAccess(false);
        src->setSupportsTiles(true);
        src->setIsMask(false);
        OFX::ClipDescriptor* dst = desc.defineClip(kOfxImageEffectOutputClipName);
        dst->addSupportedComponent(OFX::ePixelComponentRGBA);
        dst->setSupportsTiles(true);

        OFX::PageParamDescriptor* page = desc.definePageParam("Controls");

        // --- global ---
        OFX::BooleanParamDescriptor* bypass = desc.defineBooleanParam(kBypass);
        bypass->setLabel("Bypass (Before)");
        bypass->setHint("Show the untouched source for before/after comparison.");
        bypass->setDefault(pgf::defaults::kBypass);
        page->addChild(*bypass);

        // --- input / output transforms (kept separate from creative ops) ---
        OFX::GroupParamDescriptor* gio = desc.defineGroupParam("groupIO");
        gio->setLabel("Input / Output");
        gio->setOpen(true);
        page->addChild(*gio);

        OFX::ChoiceParamDescriptor* in = desc.defineChoiceParam(kInput);
        in->setLabel("Camera Input");
        in->setHint("Colour space of the incoming clip. Must match the footage.");
        in->appendOption("Rec.709");
        in->appendOption("Sony S-Log3 / S-Gamut3.Cine");
        in->appendOption("Sony S-Log3 / S-Gamut3");
        in->setDefault(static_cast<int>(pgf::defaults::kInput));  // Rec.709
        in->setParent(*gio);
        page->addChild(*in);

        OFX::ChoiceParamDescriptor* out = desc.defineChoiceParam(kOutput);
        out->setLabel("Output");
        out->setHint("Rec.709: display-ready output. Same as Input: grade without changing the clip's colour space.");
        out->appendOption("Rec.709");
        out->appendOption("Same as Input");
        out->setDefault(static_cast<int>(pgf::defaults::kOutput));
        out->setParent(*gio);
        page->addChild(*out);

        // --- basic grade module ---
        OFX::GroupParamDescriptor* gg = desc.defineGroupParam("groupGrade");
        gg->setLabel("Basic Grade");
        gg->setOpen(true);
        page->addChild(*gg);

        OFX::BooleanParamDescriptor* on = desc.defineBooleanParam(kGradeOn);
        on->setLabel("Enable");
        on->setDefault(pgf::defaults::kGradeEnabled);
        on->setParent(*gg);
        page->addChild(*on);

        defineSlider(desc, page, gg, kExposure, "Exposure", "Stops of scene-linear exposure.", pgf::defaults::kExposure, -5.0, 5.0, 0.01, 2);
        defineSlider(desc, page, gg, kContrast, "Contrast", "Power curve around 18% grey.", pgf::defaults::kContrast, -100.0, 100.0, 0.5, 1);
        defineSlider(desc, page, gg, kTemperature, "Temperature", "Negative = cooler, positive = warmer.", pgf::defaults::kTemperature, -100.0, 100.0, 0.5, 1);
        defineSlider(desc, page, gg, kTint, "Tint", "Negative = green, positive = magenta.", pgf::defaults::kTint, -100.0, 100.0, 0.5, 1);
        defineSlider(desc, page, gg, kSaturation, "Saturation", "-100 = monochrome, +100 = double.", pgf::defaults::kSaturation, -100.0, 100.0, 0.5, 1);
    }

    OFX::ImageEffect* createInstance(OfxImageEffectHandle handle, OFX::ContextEnum) override {
        return new PGPlugin(handle);
    }
};

}  // namespace

// Plugin registration entry point required by the OFX Support library.
namespace OFX {
namespace Plugin {
void getPluginIDs(OFX::PluginFactoryArray& ids) {
    static PGFactory factory;
    ids.push_back(&factory);
}
}  // namespace Plugin
}  // namespace OFX
