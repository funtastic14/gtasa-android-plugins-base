#pragma once

#include <cstdint>

#include "vehicle_profile.h"

namespace VLS {

struct MatrixPixelOutput {
    uint8_t red = 255;
    uint8_t green = 255;
    uint8_t blue = 255;
    float intensity = 0.0f;
    uint8_t alpha = 255;
    bool visible = false;
};

class MatrixAnimationEngine {
public:
    static void PrepareEffect(const LedEffectConfig& effect, uint32_t timeMs);
    // Forces numbered custom eye PNGs to be decoded again after a user reloads them.
    static void InvalidateCustomTextureCache();

    static bool EvaluatePixel(
        const LedEffectConfig& effect,
        uint16_t column,
        uint16_t row,
        uint32_t timeMs,
        MatrixPixelOutput& output,
        MotionPlaybackMode playback = MotionPlaybackMode::Manual,
        uint32_t motionIntervalMs = 3000,
        const MotionFrameState* motionFrame = nullptr
    );
};

} // namespace VLS
