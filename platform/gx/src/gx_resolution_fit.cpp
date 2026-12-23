// The internal resolution that fits the picture as it is on screen, for FSR 1 and NIS's modes
// (gx_platform.cpp) and the Auto resolution: the internal resolution as wide as the picture on screen,
// set again when the window changes size.
#include "gx_internal.h"
#include "gx_glthread.h"
#include "sms_gx/gx_pc.h"

#include <math.h>
#include <algorithm>

namespace gx {

bool upscalingFilter(int filter) {
    return filter == 3 || filter == 4;
}

float fitScale(float ratio, float outW, float outH, bool stretch, float* picWidth) {
    const float wide = GXPC_GetWidescreen();
    const float aspect = 4.0f / 3.0f * wide;
    const float picW = stretch ? outW : std::min(outW, outH * aspect);
    if (picWidth) {
        *picWidth = picW;
    }
    return std::max(1.0f, std::min(8.0f, picW / (640.0f * wide * ratio)));
}

namespace {

// A drag resizes the window on every frame; the resolution follows once the size has held this many presents.
inline constexpr int kSettlePresents = 10;

class AutoResolution {
public:
    bool on() const { return on_; }

    void set(bool on) {
        on_ = on;
        w_ = 0;
        h_ = 0;
        steady_ = 0;
        refused_ = 0.0f;
    }

    // At every present: once the size has held, the scale it makes replaces the one in force (after
    // FSR 1 or NIS, or a change of the picture's shape too).
    void follow(int w, int h) {
        if (!on_ || w <= 0 || h <= 0 || upscalingFilter(postSettings().filter)) {
            return;
        }
        const float wide = GXPC_GetWidescreen();
        if (w != w_ || h != h_ || wide != wide_) {
            w_ = w;
            h_ = h;
            wide_ = wide;
            steady_ = 0;
            refused_ = 0.0f;
            return;
        }
        if (steady_ < kSettlePresents) {
            steady_++;
            return;
        }
        const float scale = fitScale(1.0f, float(w), float(h), postSettings().aspect == 1, nullptr);
        if (fabsf(scale - efbScale()) < 0.005f || scale == refused_) {
            return;
        }
        bool ok = false;
        glt::sync([&] {
            ok = rendererResize(scale, rendererMsaa());
            if (ok) {
                textureResetSamplers(textureAniso());  // an effect's LOD bias follows the resolution
            }
        });
        if (!ok) {
            refused_ = scale;
        }
        logmsg("auto resolution: %dx%d on screen, internal resolution scale %.2f%s", w, h, double(scale),
               ok ? "" : " does not fit in the graphics card's memory");
    }

private:
    bool on_ = false;
    int w_ = 0;
    int h_ = 0;
    float wide_ = 0.0f;
    int steady_ = 0;
    float refused_ = 0.0f;  // a scale the renderer could not make at this size
};

AutoResolution s_auto;

}  // namespace

bool autoResolution() {
    return s_auto.on();
}

void setAutoResolution(bool on) {
    s_auto.set(on);
}

void autoResolutionFollow(int w, int h) {
    s_auto.follow(w, h);
}

}  // namespace gx
