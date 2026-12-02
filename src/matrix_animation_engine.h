#pragma once

#include <cstdint>
#include <string>

#include "vehicle_profile.h"

namespace VLS {

struct EyeOverlayState {
    std::string textureName;
    EyeShape eyeShape = EyeShape::Original;
    EyeMotion motion = EyeMotion::Idle;
    float gazeX = 0.0f;
    float gazeY = 0.0f;
    float blinkAmount = 0.0f;
    float irisScaleX = 1.0f;
    float irisScaleY = 1.0f;
    float irisRotationRadians = 0.0f;
    bool irisRotationOppositeEyes = false;

    float pupilScaleX = 1.0f;
    float pupilScaleY = 1.0f;
    float irisOffsetX = 0.0f;
    float irisOffsetY = 0.0f;
    float pupilOffsetX = 0.0f;
    float pupilOffsetY = 0.0f;
    bool valid = false;
};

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
    static bool GetEyeOverlayState(const LedEffectConfig& effect, uint32_t timeMs, EyeOverlayState& state);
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
        const MotionFrameState* motionFrame = nullptr,
        bool highResolutionEyeOverlay = false
    );
};

} // namespace VLS
