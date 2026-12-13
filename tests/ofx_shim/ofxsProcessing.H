// SPDX-License-Identifier: GPL-3.0-or-later
// DEV-ONLY stand-in (see ofxsImageEffect.h). Not the SDK.
#pragma once
#include "ofxsImageEffect.h"
namespace OFX {
class ImageProcessor {
protected: Image* _dstImg = nullptr; Image* _srcImg = nullptr;
public:
    explicit ImageProcessor(ImageEffect&); virtual ~ImageProcessor() {}
    void setDstImg(Image* i) { _dstImg = i; } void setSrcImg(Image* i) { _srcImg = i; }
    void setRenderWindow(OfxRectI) {} void process() {}
    virtual void multiThreadProcessImages(OfxRectI) = 0;
};
}  // namespace OFX
