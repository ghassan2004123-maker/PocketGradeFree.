// SPDX-License-Identifier: GPL-3.0-or-later
// DEV-ONLY STAND-IN for the OpenFX Support library, written from memory of its API.
// Used ONLY for `g++ -fsyntax-only` typo checks of src/ofx/PocketGradePlugin.cpp.
// It is NOT the SDK and proves nothing about compatibility with the real SDK.
#pragma once
#include <string>
#include <vector>
struct OfxRectI { int x1, y1, x2, y2; };
typedef void* OfxImageEffectHandle;
#define kOfxStatFailed 1
#define kOfxStatErrUnsupported 3
#define kOfxImageEffectOutputClipName "Output"
#define kOfxImageEffectSimpleSourceClipName "Source"
namespace OFX {
enum ContextEnum { eContextFilter, eContextGeneral };
enum BitDepthEnum { eBitDepthNone, eBitDepthFloat };
enum PixelComponentEnum { ePixelComponentNone, ePixelComponentRGBA };
enum PreMultiplicationEnum { eImageOpaque, eImagePreMultiplied, eImageUnPreMultiplied };
enum RenderThreadSafetyEnum { eRenderUnsafe, eRenderFullySafe };
enum DoubleTypeEnum { eDoubleTypePlain };
struct RenderArguments { double time; OfxRectI renderWindow; };
struct IsIdentityArguments { double time; };
void throwSuiteStatusException(int);
class Image {
public:
    void* getPixelData(); int getRowBytes() const; OfxRectI getBounds() const;
    BitDepthEnum getPixelDepth() const; PixelComponentEnum getPixelComponents() const;
    PreMultiplicationEnum getPreMultiplication() const;
};
class Clip { public: Image* fetchImage(double); };
class BooleanParam { public: bool getValueAtTime(double) const; };
class ChoiceParam { public: int getValueAtTime(double) const; };
class DoubleParam { public: double getValueAtTime(double) const; };
class ParamDescriptor { public: void setLabel(const std::string&); void setHint(const std::string&); };
class GroupParamDescriptor : public ParamDescriptor { public: void setOpen(bool); };
class PageParamDescriptor : public ParamDescriptor { public: void addChild(const ParamDescriptor&); };
class BooleanParamDescriptor : public ParamDescriptor { public: void setDefault(bool); void setParent(const GroupParamDescriptor&); };
class ChoiceParamDescriptor : public ParamDescriptor { public: void setDefault(int); void appendOption(const std::string&); void setParent(const GroupParamDescriptor&); };
class DoubleParamDescriptor : public ParamDescriptor {
public: void setDefault(double); void setRange(double, double); void setDisplayRange(double, double);
        void setIncrement(double); void setDigits(int); void setDoubleType(DoubleTypeEnum); void setParent(const GroupParamDescriptor&); };
class ClipDescriptor { public: void addSupportedComponent(PixelComponentEnum); void setTemporalClipAccess(bool); void setSupportsTiles(bool); void setIsMask(bool); };
class ImageEffectDescriptor {
public:
    void setLabels(const std::string&, const std::string&, const std::string&); void setPluginGrouping(const std::string&);
    void setPluginDescription(const std::string&); void addSupportedContext(ContextEnum); void addSupportedBitDepth(BitDepthEnum);
    void setSingleInstance(bool); void setHostFrameThreading(bool); void setSupportsMultiResolution(bool); void setSupportsTiles(bool);
    void setTemporalClipAccess(bool); void setRenderTwiceAlways(bool); void setSupportsMultipleClipPARs(bool); void setRenderThreadSafety(RenderThreadSafetyEnum);
    ClipDescriptor* defineClip(const std::string&); PageParamDescriptor* definePageParam(const std::string&);
    GroupParamDescriptor* defineGroupParam(const std::string&); BooleanParamDescriptor* defineBooleanParam(const std::string&);
    ChoiceParamDescriptor* defineChoiceParam(const std::string&); DoubleParamDescriptor* defineDoubleParam(const std::string&);
};
class ImageEffect {
public:
    explicit ImageEffect(OfxImageEffectHandle); virtual ~ImageEffect() {}
    Clip* fetchClip(const std::string&); BooleanParam* fetchBooleanParam(const std::string&);
    ChoiceParam* fetchChoiceParam(const std::string&); DoubleParam* fetchDoubleParam(const std::string&);
    virtual void render(const RenderArguments&) = 0;
    virtual bool isIdentity(const IsIdentityArguments&, Clip*&, double&) { return false; }
};
class PluginFactory {
public:
    virtual ~PluginFactory() {}
    virtual void load() = 0; virtual void unload() = 0;
    virtual void describe(ImageEffectDescriptor&) = 0;
    virtual void describeInContext(ImageEffectDescriptor&, ContextEnum) = 0;
    virtual ImageEffect* createInstance(OfxImageEffectHandle, ContextEnum) = 0;
};
template <class T> class PluginFactoryHelper : public PluginFactory {
public: PluginFactoryHelper(const std::string&, unsigned, unsigned) {}
};
typedef std::vector<PluginFactory*> PluginFactoryArray;
namespace Plugin { void getPluginIDs(PluginFactoryArray&); }
}  // namespace OFX
