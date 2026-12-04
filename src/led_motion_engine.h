#pragma once

#include "effect_transition_engine.h"

#include "vehicle_profile.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace VLS {

inline float GetColorPosition(
    LedColorDirection direction,
    float x,
    float y,
    float spread
) {
    const auto clamp01 = [](float value) {
        return value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
    };
    float position = x;
    switch (direction) {
    case LedColorDirection::LeftToRight: position = x; break;
    case LedColorDirection::RightToLeft: position = 1.0f - x; break;
    case LedColorDirection::TopToBottom: position = y; break;
    case LedColorDirection::BottomToTop: position = 1.0f - y; break;
    case LedColorDirection::DiagonalDown: position = (x + y) * 0.5f; break;
    case LedColorDirection::DiagonalUp: position = (x + (1.0f - y)) * 0.5f; break;
    case LedColorDirection::CenterOut: position = std::fabs(x - 0.5f) * 2.0f; break;
    case LedColorDirection::EdgeToCenter: position = 1.0f - std::fabs(x - 0.5f) * 2.0f; break;
    }
    (void)spread;
    return clamp01(position);
}

// Single source of truth for spatial motion. Both the strip renderer and
// matrix renderer sample this field using normalized placement coordinates.
inline LedMotionPattern ResolveMotionPattern(
    const LedEffectConfig& effect,
    uint32_t timeMs,
    MotionPlaybackMode playback,
    uint32_t intervalMs
) {
    if (playback == MotionPlaybackMode::Manual)
        return effect.motionPattern;
    const uint32_t interval = intervalMs < 500 ? 500 : intervalMs;
    const uint32_t step = timeMs / interval;
    const uint32_t count = static_cast<uint32_t>(LedMotionPattern::GatlingConvergeScatter) + 1u;
    if (playback == MotionPlaybackMode::Sequential)
        return static_cast<LedMotionPattern>(step % count);
    if (playback == MotionPlaybackMode::Automatic) {
        static const LedMotionPattern automaticOrder[] = {
            LedMotionPattern::LeftToRight, LedMotionPattern::CenterOut,
            LedMotionPattern::ZoomIn, LedMotionPattern::Wave,
            LedMotionPattern::Ripple, LedMotionPattern::Windmill,
            LedMotionPattern::Spiral, LedMotionPattern::Starburst,
            LedMotionPattern::LaserWrite, LedMotionPattern::LaserWeld,
            LedMotionPattern::ArrowLeft, LedMotionPattern::ArrowRight,
            LedMotionPattern::ArrowUp, LedMotionPattern::ArrowDown,
            LedMotionPattern::OpposingArrows,
            LedMotionPattern::CenterCollision, LedMotionPattern::CenterBurst,
            LedMotionPattern::DiagonalCollision, LedMotionPattern::DiagonalCenterBurst,
            LedMotionPattern::MultiCollision, LedMotionPattern::CrossBurst,
            LedMotionPattern::RadialBurst, LedMotionPattern::PingPong,
            LedMotionPattern::MirrorReflection, LedMotionPattern::ReflectiveWave,
            LedMotionPattern::CollisionRebound, LedMotionPattern::CenterSplit,
            LedMotionPattern::DualFlow, LedMotionPattern::MirroredDiagonal,
            LedMotionPattern::DoubleRebound,
            LedMotionPattern::VerticalSweep, LedMotionPattern::SideCollision,
            LedMotionPattern::CornerBurst, LedMotionPattern::TwinSpiral,
            LedMotionPattern::OrbitRing,
            LedMotionPattern::MeteorShower, LedMotionPattern::CometChase,
            LedMotionPattern::KnightScanner, LedMotionPattern::Heartbeat,
            LedMotionPattern::AuroraFlow, LedMotionPattern::PrismPulse,
            LedMotionPattern::FlameFlicker, LedMotionPattern::Waterfall,
            LedMotionPattern::Vortex, LedMotionPattern::PoliceFlash,
            LedMotionPattern::OrbitingBeacons, LedMotionPattern::CurvedSweep,
            LedMotionPattern::SquareExpand, LedMotionPattern::SquareCollapse,
            LedMotionPattern::CircleExpand, LedMotionPattern::CircleCollapse,
            LedMotionPattern::TriangleConverge, LedMotionPattern::CometOrbit,
            LedMotionPattern::RightToLeft, LedMotionPattern::EdgeToCenter,
            LedMotionPattern::ZoomOut, LedMotionPattern::Flow,
            LedMotionPattern::LadderSweepPulse, LedMotionPattern::ChevronCascade,
            LedMotionPattern::LadderSweep, LedMotionPattern::MultiAxisCenterBurst,
            LedMotionPattern::TripleMirrorWave, LedMotionPattern::SegmentedCenterExpand,
            LedMotionPattern::AccumulateLeftToRight, LedMotionPattern::AccumulateRightToLeft,
            LedMotionPattern::AccumulateCenterOut, LedMotionPattern::AccumulateEdgesToCenter,
            LedMotionPattern::SideAnchoredCenterSlider, LedMotionPattern::CenterAnchoredSideSlider,
            LedMotionPattern::TetrisDrop, LedMotionPattern::DnaHelix,
            LedMotionPattern::MorseSignal, LedMotionPattern::GlyphMorph,
            LedMotionPattern::PixelShuffle, LedMotionPattern::EqualizerBars,
            LedMotionPattern::CellularPulse,
            LedMotionPattern::LadderSweepReverse, LedMotionPattern::LadderSweepCenterOut,
            LedMotionPattern::LadderSweepCenterIn, LedMotionPattern::LadderSweepDoubleRunner,
            LedMotionPattern::GatlingGun, LedMotionPattern::LadderSweepDiagonal,
            LedMotionPattern::LadderSweepVertical, LedMotionPattern::LadderSweepAlternating,
            LedMotionPattern::MirrorDiagonalCross, LedMotionPattern::MirrorDiagonalConverge,
            LedMotionPattern::MirrorDiagonalDiverge, LedMotionPattern::MirrorDiagonalParallel,
            LedMotionPattern::MirrorDiagonalReverse, LedMotionPattern::MirrorDiagonalDouble,
            LedMotionPattern::MirrorDiagonalDiamond, LedMotionPattern::BulletBarrage,
            LedMotionPattern::ReactorHelixStorm, LedMotionPattern::PhotonTempest,
            LedMotionPattern::GatlingConvergeScatter
        };
        const uint32_t size = static_cast<uint32_t>(sizeof(automaticOrder) / sizeof(automaticOrder[0]));
        return automaticOrder[step % size];
    }
    uint32_t value = step ^ (effect.motionPattern == LedMotionPattern::LeftToRight ? 0x9E3779B9u : 0x85EBCA6Bu);
    value ^= value >> 16;
    value *= 0x7FEB352Du;
    value ^= value >> 15;
    value *= 0x846CA68Bu;
    value ^= value >> 16;
    return static_cast<LedMotionPattern>(value % count);
}

inline float GetMotionPhase(uint32_t timeMs, float speed) {
    const double cycles = static_cast<double>(timeMs) *
        static_cast<double>(speed) / 1800.0;
    return static_cast<float>(cycles - std::floor(cycles));
}

inline MotionFrameState BuildMotionFrameState(
    const LedEffectConfig& effect,
    uint32_t timeMs,
    MotionPlaybackMode playback,
    uint32_t intervalMs
) {
    MotionFrameState state;
    state.timeMs = timeMs;
    state.intervalMs = intervalMs < 500u ? 500u : intervalMs;
    state.cycleIndex = timeMs / state.intervalMs;
    state.phase = GetMotionPhase(timeMs, effect.speed);
    state.pattern = ResolveMotionPattern(effect, timeMs, playback, state.intervalMs);
    state.previousPattern = state.pattern;
    state.transitionProgress = 1.0f;
    // Smoothly blend automatic/sequential/random pattern changes. This is
    // resolved once per placement frame and shared by all its pixels.
    // Manual playback deliberately remains immediate because the user has
    // explicitly selected one fixed pattern.
    if (playback != MotionPlaybackMode::Manual && state.cycleIndex > 0u) {
        const uint32_t transitionMs = std::min<uint32_t>(
            360u, std::max<uint32_t>(120u, state.intervalMs / 3u));
        const uint32_t phaseMs = timeMs % state.intervalMs;
        if (phaseMs < transitionMs) {
            state.previousPattern = ResolveMotionPattern(
                effect, timeMs - phaseMs - state.intervalMs,
                playback, state.intervalMs);
            const float p = static_cast<float>(phaseMs) /
                static_cast<float>(transitionMs);
            // Smooth Step avoids the abrupt brightness/color discontinuity
            // at either end of the transition.
            state.transitionProgress = TransitionEngine::SmoothStep(p);
        }
    }
    return state;
}

inline float EvaluateMotionIntensity(
    LedMotionPattern pattern,
    float x,
    float y,
    float phase,
    uint16_t column,
    uint16_t row,
    uint16_t columns,
    uint16_t rows,
    float aspectScaleX = 1.0f,
    float aspectScaleY = 1.0f,
    float elapsedCycles = 0.0f
) {
    constexpr float PI2 = 6.28318530717958647692f;
    const float wavePhase = PI2 * phase;
    // Optional physical-aspect correction keeps radial geometry circular on
    // non-square shared canvases (including tall multi-panel stacks).
    aspectScaleX = std::max(0.001f, aspectScaleX);
    aspectScaleY = std::max(0.001f, aspectScaleY);
    const float dx = (x - 0.5f) * aspectScaleX;
    const float dy = (y - 0.5f) * aspectScaleY;
    const float radialNormalization = 1.41421356f /
        std::sqrt((aspectScaleX * aspectScaleX +
                   aspectScaleY * aspectScaleY) * 0.5f);
    const float radius = std::sqrt(dx * dx + dy * dy) * radialNormalization;
    const auto fract = [](float value) {
        return value - std::floor(value);
    };
    const auto clamp01 = [](float value) {
        return value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
    };

    switch (pattern) {
    case LedMotionPattern::LeftToRight: {
        const float d = fract(phase - x);
        return d < 0.24f ? 1.0f - d / 0.24f : 0.035f;
    }
    case LedMotionPattern::RightToLeft: {
        const float d = fract(phase - (1.0f - x));
        return d < 0.24f ? 1.0f - d / 0.24f : 0.035f;
    }
    case LedMotionPattern::CenterOut: {
        // Matrix layouts radiate from the true two-dimensional center;
        // one-row strips retain the familiar left/right center spread.
        const float distance = rows > 1u
            ? clamp01(radius) : std::fabs(x - 0.5f) * 2.0f;
        const float d = fract(phase - distance);
        return d < 0.22f ? 1.0f - d / 0.22f : 0.025f;
    }
    case LedMotionPattern::EdgeToCenter: {
        const float distance = rows > 1u
            ? clamp01(radius) : std::fabs(x - 0.5f) * 2.0f;
        const float d = fract(phase - (1.0f - distance));
        return d < 0.22f ? 1.0f - d / 0.22f : 0.025f;
    }
    case LedMotionPattern::ZoomIn:
        return clamp01(1.0f - std::fabs(radius - phase) * 5.0f);
    case LedMotionPattern::ZoomOut:
        return clamp01(1.0f - std::fabs(radius - (1.0f - phase)) * 5.0f);
    case LedMotionPattern::FadeIn:
        return phase;
    case LedMotionPattern::FadeOut:
        return 1.0f - phase;
    case LedMotionPattern::Rolling:
        return fract(x * 3.0f - phase) < 0.48f ? 1.0f : 0.04f;
    case LedMotionPattern::Flow:
        return 0.15f + 0.85f * (0.5f + 0.5f *
            std::sin(wavePhase - (x + y) * PI2 * 2.0f));
    case LedMotionPattern::Wave:
        // One broad wave across the placement instead of two tightly packed cycles.
        return 0.5f + 0.5f * std::sin(wavePhase + x * PI2);
    case LedMotionPattern::Diagonal: {
        const float d = fract(phase - fract(x + y));
        return d < 0.25f ? 1.0f - d / 0.25f : 0.03f;
    }
    case LedMotionPattern::CenterCollision:
    case LedMotionPattern::DiagonalCollision: {
        // Two opposing fronts converge on the center, flash at impact,
        // then send one expanding shockwave back along the same axis.
        const float axis = pattern == LedMotionPattern::DiagonalCollision
            ? (x + y) * 0.5f : x;
        const float distanceFromCenter = std::fabs(axis - 0.5f);
        if (phase < 0.68f) {
            const float front = 0.5f * (1.0f - phase / 0.68f);
            const float beam = clamp01(1.0f -
                std::fabs(distanceFromCenter - front) * 20.0f);
            return 0.025f + 0.975f * beam;
        }
        if (phase < 0.78f) {
            const float flashPhase = (phase - 0.68f) / 0.10f;
            return 0.35f + 0.65f * (0.5f + 0.5f *
                std::sin(flashPhase * PI2));
        }
        const float shockPhase = (phase - 0.78f) / 0.22f;
        const float shockFront = shockPhase * 0.5f;
        const float shock = clamp01(1.0f -
            std::fabs(distanceFromCenter - shockFront) * 17.0f);
        return 0.025f + 0.975f * shock;
    }
    case LedMotionPattern::CenterBurst:
    case LedMotionPattern::DiagonalCenterBurst: {
        // A center-originating wave expands outward. The diagonal variant
        // adds a moving diagonal ignition sweep before the radial burst.
        const float radialDistance = radius;
        if (pattern == LedMotionPattern::DiagonalCenterBurst && phase < 0.28f) {
            const float sweep = fract(phase / 0.28f - fract(x + y));
            return sweep < 0.18f ? 1.0f - sweep / 0.18f : 0.025f;
        }
        const float burstPhase = pattern == LedMotionPattern::DiagonalCenterBurst
            ? (phase - 0.28f) / 0.72f : phase;
        const float front = burstPhase;
        const float wave = clamp01(1.0f -
            std::fabs(radialDistance - front) * 13.0f);
        return 0.025f + 0.975f * wave;
    }
    case LedMotionPattern::MultiCollision: {
        const float edgeDistance = std::min(std::min(x, 1.0f - x), std::min(y, 1.0f - y));
        if (phase < 0.62f) {
            const float front = (phase / 0.62f) * 0.5f;
            const float beam = clamp01(1.0f - std::fabs(edgeDistance - front) * 18.0f);
            return 0.025f + 0.975f * beam;
        }
        if (phase < 0.72f) return 1.0f;
        const float shock = (phase - 0.72f) / 0.28f;
        return 0.025f + 0.975f * clamp01(1.0f - std::fabs(radius - shock) * 14.0f);
    }
    case LedMotionPattern::CrossBurst: {
        const float front = phase * 0.5f;
        const float horizontal = clamp01(1.0f - std::fabs(std::fabs(y - 0.5f) - front) * 20.0f);
        const float vertical = clamp01(1.0f - std::fabs(std::fabs(x - 0.5f) - front) * 20.0f);
        return 0.025f + 0.975f * std::max(horizontal, vertical);
    }
    case LedMotionPattern::RadialBurst: {
        const float first = clamp01(1.0f - std::fabs(radius - phase) * 18.0f);
        const float second = clamp01(1.0f - std::fabs(radius - (phase * 0.72f + 0.22f)) * 18.0f);
        return 0.025f + 0.975f * std::max(first, second * 0.72f);
    }
    case LedMotionPattern::PingPong: {
        const float travel = phase < 0.5f ? phase * 2.0f : (1.0f - phase) * 2.0f;
        const float d = std::fabs(x - travel);
        return d < 0.13f ? 1.0f - d / 0.13f : 0.035f;
    }
    case LedMotionPattern::MirrorReflection: {
        const float unfolded = fract(phase * 2.0f + x);
        const float reflected = unfolded < 0.5f ? unfolded * 2.0f : (1.0f - unfolded) * 2.0f;
        const float d = std::fabs(reflected - 0.5f);
        return clamp01(1.0f - d * 3.8f);
    }
    case LedMotionPattern::ReflectiveWave: {
        const float standing = std::sin(x * PI2 * 3.0f) * std::cos(wavePhase * 1.5f);
        const float moving = std::sin(x * PI2 * 2.0f - wavePhase);
        return 0.08f + 0.92f * (0.5f + 0.25f * standing + 0.25f * moving);
    }
    case LedMotionPattern::CollisionRebound: {
        if (phase < 0.34f) {
            const float front = 0.5f * (1.0f - phase / 0.34f);
            return 0.025f + 0.975f * clamp01(1.0f - std::fabs(std::fabs(x - 0.5f) - front) * 22.0f);
        }
        if (phase < 0.43f) return 1.0f;
        const float reboundPhase = (phase - 0.43f) / 0.57f;
        const float front = reboundPhase < 0.62f
            ? reboundPhase / 0.62f * 0.5f
            : (1.0f - (reboundPhase - 0.62f) / 0.38f) * 0.5f;
        return 0.025f + 0.975f * clamp01(1.0f - std::fabs(std::fabs(x - 0.5f) - front) * 18.0f);
    }
    case LedMotionPattern::CenterSplit: {
        const float front = phase * 0.5f;
        const float d = std::fabs(std::fabs(x - 0.5f) - front);
        return d < 0.12f ? 1.0f - d / 0.12f : 0.03f;
    }
    case LedMotionPattern::DualFlow: {
        const float left = fract(x * 2.0f - phase * 2.0f);
        const float right = fract((1.0f - x) * 2.0f - phase * 2.0f);
        const float a = left < 0.24f ? 1.0f - left / 0.24f : 0.04f;
        const float b = right < 0.24f ? 1.0f - right / 0.24f : 0.04f;
        return std::max(a, b);
    }
    case LedMotionPattern::MirroredDiagonal:
    case LedMotionPattern::MirrorDiagonalCross:
    case LedMotionPattern::MirrorDiagonalConverge:
    case LedMotionPattern::MirrorDiagonalDiverge:
    case LedMotionPattern::MirrorDiagonalParallel:
    case LedMotionPattern::MirrorDiagonalReverse:
    case LedMotionPattern::MirrorDiagonalDouble:
    case LedMotionPattern::MirrorDiagonalDiamond:
    case LedMotionPattern::BulletBarrage: {
        // Symmetric diagonal fronts use the complete shared-canvas coordinate space.
        const float mirroredX = std::fabs(x - 0.5f) * 2.0f;
        const float diagonalA = (mirroredX + y) * 0.5f;
        const float diagonalB = (mirroredX + (1.0f - y)) * 0.5f;
        float coordinate = diagonalA;
        float localPhase = phase;
        float width = 0.22f;
        if (pattern == LedMotionPattern::MirrorDiagonalCross) {
            const float da = fract(phase - diagonalA);
            const float db = fract(phase - diagonalB);
            const float wa = da < width ? 1.0f - da / width : 0.0f;
            const float wb = db < width ? 1.0f - db / width : 0.0f;
            return 0.025f + 0.975f * std::max(wa, wb);
        } else if (pattern == LedMotionPattern::MirrorDiagonalConverge) {
            coordinate = 1.0f - diagonalA;
        } else if (pattern == LedMotionPattern::MirrorDiagonalDiverge) {
            coordinate = diagonalA;
        } else if (pattern == LedMotionPattern::MirrorDiagonalParallel) {
            coordinate = fract((x + y) * 1.65f);
            width = 0.18f;
        } else if (pattern == LedMotionPattern::MirrorDiagonalReverse) {
            coordinate = diagonalB;
            localPhase = 1.0f - phase;
        } else if (pattern == LedMotionPattern::MirrorDiagonalDouble) {
            const float da = fract(phase - diagonalA * 1.25f);
            const float db = fract(phase - diagonalB * 1.25f);
            const float wa = da < 0.18f ? 1.0f - da / 0.18f : 0.0f;
            const float wb = db < 0.18f ? 1.0f - db / 0.18f : 0.0f;
            return 0.025f + 0.975f * std::max(wa, wb);
        } else if (pattern == LedMotionPattern::MirrorDiagonalDiamond) {
            coordinate = (std::fabs(x - 0.5f) + std::fabs(y - 0.5f)) * 0.92f;
        } else if (pattern == LedMotionPattern::BulletBarrage) {
            // Slow, full-field rotating barrage: two luminous spiral tracks
            // sweep from the center to the outer edges while paired projectile
            // heads orbit around the complete panel stack.
            constexpr float TWO_PI = 6.28318530717958647692f;
            const float rotation = fract(elapsedCycles * 0.28f);
            const float angle = std::atan2(dy, dx);
            const float angle01 = fract(angle / TWO_PI + 0.5f);
            const float spiralA = fract(angle01 - rotation + radius * 1.12f);
            const float spiralB = fract(spiralA + 0.5f);
            const float distanceA = std::min(spiralA, 1.0f - spiralA);
            const float distanceB = std::min(spiralB, 1.0f - spiralB);
            const float width = std::max<float>(0.035f,
                0.95f / static_cast<float>(std::max<uint16_t>(columns, rows)));
            const float trailA = clamp01(1.0f - distanceA / width);
            const float trailB = clamp01(1.0f - distanceB / width);
            const float trail = std::max(trailA, trailB) * 0.66f;

            // Projectile heads orbit slowly while their radius breathes
            // across the field, preventing a center-only circular effect.
            const float headRadius = 0.10f + 0.84f *
                (0.5f + 0.5f * std::sin(elapsedCycles * TWO_PI * 0.12f));
            const float headAngleA = rotation * TWO_PI;
            const float headAngleB = headAngleA + 3.14159265358979323846f;
            const auto projectileHead = [&](float headAngle) {
                const float hx = std::cos(headAngle) * headRadius;
                const float hy = std::sin(headAngle) * headRadius;
                const float headDistance = std::sqrt(
                    (dx - hx) * (dx - hx) + (dy - hy) * (dy - hy));
                return clamp01(1.0f - headDistance /
                    std::max<float>(0.055f, width * 2.2f));
            };
            const float heads = std::max(
                projectileHead(headAngleA), projectileHead(headAngleB));
            const float rotatingCore = clamp01(1.0f -
                std::fabs(radius - (0.10f + 0.78f * rotation)) * 7.0f);
            return 0.018f + 0.982f *
                std::max(std::max(trail, heads), rotatingCore * 0.48f);
        }
        const float d = fract(localPhase - coordinate);
        return d < width ? 0.025f + 0.975f * (1.0f - d / width) : 0.025f;
    }
    case LedMotionPattern::ReactorHelixStorm: {
        // Composite field: counter-rotating helices, an expanding reactor ring,
        // a breathing core and sparse radial sparks, all in one canvas pass.
        constexpr float TWO_PI = 6.28318530717958647692f;
        const float angle = std::atan2(dy, dx);
        const float angle01 = angle / TWO_PI;
        const float rotation = elapsedCycles * 0.115f;
        const float helixA = std::sin((angle01 + radius * 2.15f - rotation) * TWO_PI);
        const float helixB = std::sin((angle01 - radius * 2.15f + rotation + 0.5f) * TWO_PI);
        const float helix = std::max(
            clamp01(1.0f - std::fabs(helixA) * 8.0f),
            clamp01(1.0f - std::fabs(helixB) * 8.0f));
        const float ringRadius = 0.12f + 0.72f *
            (0.5f + 0.5f * std::sin(wavePhase * 0.55f));
        const float ring = clamp01(1.0f -
            std::fabs(radius - ringRadius) * 18.0f);
        const float innerRing = clamp01(1.0f -
            std::fabs(radius - (0.28f + 0.12f *
                std::sin(wavePhase * 0.8f))) * 13.0f);
        const float core = clamp01(1.0f -
            radius * (7.0f + 2.0f * std::sin(wavePhase)));
        const float sparkAngle = std::atan2(dy, dx) * 8.0f -
            elapsedCycles * TWO_PI * 0.19f;
        const float sparkRay = clamp01(1.0f -
            std::fabs(std::sin(sparkAngle)) * 18.0f);
        const float sparks = sparkRay *
            (0.5f + 0.5f * std::sin(radius * 42.0f - wavePhase * 1.7f));
        return 0.018f + 0.982f * std::max(
            std::max(helix * 0.92f, ring),
            std::max(innerRing * 0.72f, std::max(core, sparks * 0.48f)));
    }
    case LedMotionPattern::PhotonTempest: {
        // Four crossing photon paths with moving heads, fading trails and
        // a short central impact flash. No particle allocation is required.
        const float travel = phase;
        const float width = std::max<float>(0.045f,
            1.0f / static_cast<float>(std::max<uint16_t>(columns, rows)));
        const auto headAt = [&](float sx, float sy, float ex, float ey, float t) {
            const float px = sx + (ex - sx) * t;
            const float py = sy + (ey - sy) * t;
            const float ddx = x - px, ddy = y - py;
            return clamp01(1.0f - std::sqrt(ddx * ddx + ddy * ddy) / (width * 1.8f));
        };
        const auto trailAt = [&](float sx, float sy, float ex, float ey, float t) {
            const float startT = std::max(0.0f, t - 0.26f);
            const float ax = sx + (ex - sx) * startT;
            const float ay = sy + (ey - sy) * startT;
            const float bx = sx + (ex - sx) * t;
            const float by = sy + (ey - sy) * t;
            const float vx = bx - ax, vy = by - ay;
            const float wx = x - ax, wy = y - ay;
            const float len2 = vx * vx + vy * vy;
            const float q = len2 > 0.0001f
                ? clamp01((wx * vx + wy * vy) / len2) : 0.0f;
            const float exd = x - (ax + vx * q);
            const float eyd = y - (ay + vy * q);
            return clamp01(1.0f - std::sqrt(exd * exd + eyd * eyd) /
                (width * 1.25f)) * (0.35f + 0.65f * q);
        };
        const float tA = travel;
        const float tB = fract(travel + 0.5f);
        float projectiles = 0.0f;
        const float starts[4][2] = {
            {0.02f, 0.05f}, {0.98f, 0.95f},
            {0.02f, 0.95f}, {0.98f, 0.05f}
        };
        const float ends[4][2] = {
            {0.98f, 0.95f}, {0.02f, 0.05f},
            {0.98f, 0.05f}, {0.02f, 0.95f}
        };
        for (int i = 0; i < 4; ++i) {
            const float t = (i & 1) ? tB : tA;
            projectiles = std::max(projectiles,
                std::max(headAt(starts[i][0], starts[i][1], ends[i][0], ends[i][1], t),
                         trailAt(starts[i][0], starts[i][1], ends[i][0], ends[i][1], t)));
        }
        const float impact = clamp01(1.0f -
            std::fabs(phase - 0.5f) * 8.0f) *
            clamp01(1.0f - radius * 4.5f);
        const float vortex = clamp01(1.0f -
            std::fabs(std::sin(std::atan2(dy, dx) * 2.0f -
                elapsedCycles * 0.8f + radius * 9.0f)) * 11.0f) *
            (0.25f + 0.75f * (1.0f - radius));
        return 0.018f + 0.982f *
            std::max(projectiles, std::max(impact, vortex * 0.38f));
    }
    case LedMotionPattern::GatlingConvergeScatter: {
        // Per-panel sequence: paired curved feeds converge, split horizontally,
        // then burst along four chevron arms (< and >) before repeating.
        const float centerX = 0.5f, centerY = 0.5f;
        const float width = std::max<float>(0.055f,
            1.15f / static_cast<float>(std::max<uint16_t>(columns, rows)));
        const auto pointGlow = [&](float px, float py) {
            const float qx = x - px, qy = y - py;
            return clamp01(1.0f - std::sqrt(qx * qx + qy * qy) /
                (width * 1.8f));
        };
        const auto segmentGlow = [&](float ax, float ay, float bx, float by) {
            const float vx = bx - ax, vy = by - ay;
            const float wx = x - ax, wy = y - ay;
            const float len2 = vx * vx + vy * vy;
            const float t = len2 > 0.0001f
                ? clamp01((wx * vx + wy * vy) / len2) : 0.0f;
            const float qx = x - (ax + vx * t);
            const float qy = y - (ay + vy * t);
            return clamp01(1.0f - std::sqrt(qx * qx + qy * qy) / width);
        };
        float firing = 0.0f;
        if (phase < 0.38f) {
            const float t = phase / 0.38f;
            for (int side = 0; side < 2; ++side) {
                const float angle = t * 6.28318530718f + (side ? 3.14159265f : 0.0f);
                const float previousT = std::max(0.0f, t - 0.22f);
                const float previousAngle = previousT * 6.28318530718f +
                    (side ? 3.14159265f : 0.0f);
                const float r = 0.66f * (1.0f - t);
                const float oldR = 0.66f * (1.0f - previousT);
                const float px = centerX + std::cos(angle) * r;
                const float py = centerY + std::sin(angle) * r * 0.78f;
                const float ox = centerX + std::cos(previousAngle) * oldR;
                const float oy = centerY + std::sin(previousAngle) * oldR * 0.78f;
                firing = std::max(firing,
                    std::max(pointGlow(px, py), segmentGlow(ox, oy, px, py) * 0.72f));
            }
            firing = std::max(firing, pointGlow(centerX, centerY) * t);
        } else if (phase < 0.60f) {
            const float t = (phase - 0.38f) / 0.22f;
            const float reach = 0.48f * t;
            for (int side = 0; side < 2; ++side) {
                const float sign = side ? 1.0f : -1.0f;
                const float px = centerX + sign * reach;
                firing = std::max(firing,
                    std::max(pointGlow(px, centerY),
                        segmentGlow(centerX, centerY, px, centerY) * 0.82f));
            }
            firing = std::max(firing, pointGlow(centerX, centerY) * (1.0f - t));
        } else {
            const float t = (phase - 0.60f) / 0.40f;
            // Expand two mirrored chevrons from the center into a clear < > silhouette.
            const float leftTip = centerX - 0.42f * t;
            const float rightTip = centerX + 0.42f * t;
            const float leftShoulder = centerX - 0.10f * t;
            const float rightShoulder = centerX + 0.10f * t;
            const float upperY = centerY - 0.30f * t;
            const float lowerY = centerY + 0.30f * t;
            const float armA = segmentGlow(leftShoulder, upperY, leftTip, centerY);
            const float armB = segmentGlow(leftTip, centerY, leftShoulder, lowerY);
            const float armC = segmentGlow(rightShoulder, upperY, rightTip, centerY);
            const float armD = segmentGlow(rightTip, centerY, rightShoulder, lowerY);
            firing = std::max(std::max(armA, armB), std::max(armC, armD));
            firing = std::max(firing, pointGlow(centerX, centerY) * (1.0f - t));
        }
        return 0.018f + 0.982f * firing;
    }
    case LedMotionPattern::DoubleRebound: {
        const float triangle = phase < 0.25f ? phase * 4.0f :
            (phase < 0.5f ? 1.0f - (phase - 0.25f) * 4.0f :
             (phase < 0.75f ? (phase - 0.5f) * 4.0f : 1.0f - (phase - 0.75f) * 4.0f));
        const float d = std::fabs(x - triangle);
        return d < 0.11f ? 1.0f - d / 0.11f : 0.03f;
    }
    case LedMotionPattern::VerticalSweep: {
        const float d = fract(phase - (1.0f - y));
        return d < 0.20f ? 1.0f - d / 0.20f : 0.025f;
    }
    case LedMotionPattern::SideCollision: {
        const float distanceFromCenter = std::fabs(y - 0.5f);
        if (phase < 0.62f) {
            const float front = 0.5f * (1.0f - phase / 0.62f);
            return 0.025f + 0.975f * clamp01(
                1.0f - std::fabs(distanceFromCenter - front) * 22.0f
            );
        }
        if (phase < 0.72f) return 1.0f;
        const float rebound = (phase - 0.72f) / 0.28f;
        return 0.025f + 0.975f * clamp01(
            1.0f - std::fabs(distanceFromCenter - rebound * 0.5f) * 18.0f
        );
    }
    case LedMotionPattern::CornerBurst: {
        const float cx = 0.5f - std::fabs(x - 0.5f);
        const float cy = 0.5f - std::fabs(y - 0.5f);
        const float cornerDx = cx * aspectScaleX;
        const float cornerDy = cy * aspectScaleY;
        const float cornerRadius = std::sqrt(
            cornerDx * cornerDx + cornerDy * cornerDy) * radialNormalization;
        const float wave = clamp01(1.0f - std::fabs(cornerRadius - phase) * 16.0f);
        return 0.025f + 0.975f * wave;
    }
    case LedMotionPattern::TwinSpiral: {
        const float angle = std::atan2(dy, dx);
        const float armA = std::cos(radius * 24.0f - angle * 2.0f - wavePhase);
        const float armB = std::cos(radius * 24.0f + angle * 2.0f - wavePhase);
        return 0.04f + 0.96f * (0.5f + 0.5f * std::max(armA, armB));
    }
    case LedMotionPattern::OrbitRing: {
        const float angle = std::atan2(dy, dx);
        float angularDistance = std::fabs(angle - wavePhase);
        if (angularDistance > 3.14159265f)
            angularDistance = 6.28318530f - angularDistance;
        const float ring = clamp01(1.0f - std::fabs(radius - 0.62f) * 12.0f);
        const float orbitHead = clamp01(1.0f - angularDistance * 2.5f);
        return 0.035f + 0.965f * ring * (0.35f + 0.65f * orbitHead);
    }
    case LedMotionPattern::Ripple:
        return 0.5f + 0.5f * std::sin(radius * 18.0f - wavePhase * 2.0f);
    case LedMotionPattern::Pulse:
        return 0.08f + 0.92f * (0.5f + 0.5f * std::sin(wavePhase));
    case LedMotionPattern::AlternateRows:
        return ((row + static_cast<uint16_t>(phase * 4.0f)) % 2u) ? 0.08f : 1.0f;
    case LedMotionPattern::AlternateColumns:
        return ((column + static_cast<uint16_t>(phase * 4.0f)) % 2u) ? 0.08f : 1.0f;
    case LedMotionPattern::Checkerboard: {
        // Use larger 3x3 pixel tiles; the matrix renderer adds a wider
        // physical gap between each illuminated tile.
        const uint16_t blockColumn = column / 3u;
        const uint16_t blockRow = row / 3u;
        const uint16_t phaseStep = static_cast<uint16_t>(phase * 4.0f);
        return ((blockColumn + blockRow + phaseStep) % 2u) ? 0.08f : 1.0f;
    }
    case LedMotionPattern::Windmill: {
        const float angle = std::atan2(dy, dx);
        const float blade = std::cos(angle * 4.0f - wavePhase);
        return blade > 0.15f ? 1.0f : 0.08f;
    }
    case LedMotionPattern::Spiral: {
        const float angle = std::atan2(dy, dx);
        const float spiral = std::cos(radius * 24.0f - angle * 3.0f - wavePhase);
        return 0.08f + 0.92f * (0.5f + 0.5f * spiral);
    }
    case LedMotionPattern::Starburst: {
        const float angle = std::atan2(dy, dx);
        const float rays = std::fabs(std::cos(angle * 6.0f - wavePhase * 0.5f));
        const float radial = clamp01(1.0f - radius * 0.55f);
        return 0.06f + 0.94f * rays * radial;
    }
    case LedMotionPattern::LaserWrite: {
        // A bright writing head leaves a short, fading trail behind it.
        const float distance = phase - x;
        if (std::fabs(distance) < 0.025f)
            return 1.0f;
        if (distance >= 0.0f && distance < 0.30f)
            return 0.12f + 0.88f * (1.0f - distance / 0.30f);
        return 0.025f;
    }
    case LedMotionPattern::LaserWeld: {
        // A diagonal welding path with a hot core, molten trail and tiny sparks.
        const float path = (x + y) * 0.5f;
        const float distance = phase - path;
        if (std::fabs(distance) < 0.035f)
            return 1.0f;
        if (distance >= 0.0f && distance < 0.19f) {
            const float trail = 1.0f - distance / 0.19f;
            const float spark = fract(x * 37.0f + y * 19.0f + phase * 11.0f);
            return spark > 0.88f ? 1.0f : 0.18f + 0.72f * trail;
        }
        return 0.025f;
    }
    case LedMotionPattern::MeteorShower: {
        // Three diagonal meteor lanes with a bright head and fading tail.
        const float lane = fract(y * 3.0f + x * 0.72f);
        const float head = fract(phase * 1.35f + std::floor(y * 3.0f) * 0.31f);
        const float d = fract(head - x * 0.82f);
        const float tail = d < 0.34f ? 1.0f - d / 0.34f : 0.0f;
        const float sparkle = 0.82f + 0.18f * std::sin(wavePhase * 2.0f + lane * PI2);
        return 0.025f + 0.975f * tail * sparkle;
    }
    case LedMotionPattern::CometChase: {
        // Two comet heads chase around the strip with unequal tail lengths.
        const float a = fract(phase - x);
        const float b = fract(phase - x + 0.5f);
        const float ta = a < 0.30f ? 1.0f - a / 0.30f : 0.0f;
        const float tb = b < 0.18f ? 1.0f - b / 0.18f : 0.0f;
        return 0.025f + 0.975f * std::max(ta, tb * 0.78f);
    }
    case LedMotionPattern::KnightScanner: {
        // A single scanner bar travels to each end and reverses smoothly.
        const float travel = phase < 0.5f ? phase * 2.0f : 2.0f - phase * 2.0f;
        const float distance = std::fabs(x - travel);
        const float head = clamp01(1.0f - distance * 16.0f);
        const float trail = distance < 0.42f ? (1.0f - distance / 0.42f) * 0.48f : 0.0f;
        return 0.025f + 0.975f * std::max(head, trail);
    }
    case LedMotionPattern::Heartbeat: {
        // Two short pulses with a pause, shaped like a lub-dub heartbeat.
        const float beat = phase < 0.18f
            ? std::sin((phase / 0.18f) * 3.14159265f)
            : (phase >= 0.27f && phase < 0.43f
                ? 0.78f * std::sin(((phase - 0.27f) / 0.16f) * 3.14159265f)
                : 0.0f);
        return 0.025f + 0.975f * beat;
    }
    case LedMotionPattern::AuroraFlow: {
        // Layered, slow-moving luminous curtains; best on multi-row matrices.
        const float curtainA = std::sin(x * 8.0f + wavePhase + std::sin(y * 5.0f - wavePhase) * 1.4f);
        const float curtainB = std::sin(x * 13.0f - wavePhase * 0.72f + y * 3.2f);
        const float verticalFade = 0.35f + 0.65f * std::sin(y * 3.14159265f);
        return clamp01((0.18f + 0.42f * (0.5f + 0.5f * curtainA)
            + 0.40f * (0.5f + 0.5f * curtainB)) * verticalFade);
    }
    case LedMotionPattern::PrismPulse: {
        // Three crisp diamond/prism frames expand in staggered pulses.
        // The facets stay readable on compact 21x7-style LED panels.
        const float prismRadius = (std::fabs(dx) + std::fabs(dy)) * 1.41421356f;
        float result = 0.0f;
        for (int layer = 0; layer < 3; ++layer) {
            const float travel = fract(phase + layer / 3.0f);
            const float target = 0.10f + travel * 0.88f;
            const float edge = clamp01(1.0f -
                std::fabs(prismRadius - target) * 13.0f);
            const float innerFacet = clamp01(1.0f -
                std::fabs((std::fabs(dx) * 0.72f + std::fabs(dy) * 1.28f) -
                    target * 0.70f) * 15.0f);
            result = std::max(result, std::max(edge, innerFacet * 0.62f));
        }
        return 0.018f + 0.982f * result;
    }
    case LedMotionPattern::FlameFlicker: {
        // Fast, irregular-looking flame tongues with a brighter lower edge.
        const float noiseA = std::sin(x * 31.0f + wavePhase * 2.7f);
        const float noiseB = std::sin(x * 57.0f - wavePhase * 1.9f + y * 8.0f);
        const float tongue = 0.5f + 0.25f * noiseA + 0.25f * noiseB;
        const float base = 1.0f - y * 0.72f;
        return clamp01((tongue * 0.72f + base * 0.48f) * (0.72f + 0.28f * std::sin(wavePhase * 3.0f + x * 9.0f)));
    }
    case LedMotionPattern::Waterfall: {
        // Independent vertical streams fall at staggered speeds.
        const float column = std::floor(x * 8.0f);
        const float stream = fract(y * 2.6f - phase * (1.1f + fract(column * 0.37f)));
        const float head = stream < 0.16f ? 1.0f - stream / 0.16f : 0.0f;
        const float tail = stream < 0.48f ? (1.0f - stream / 0.48f) * 0.42f : 0.0f;
        return 0.025f + 0.975f * std::max(head, tail);
    }
    case LedMotionPattern::Vortex: {
        // Rotating spiral arms tighten and loosen around the center.
        const float angle = std::atan2(dy, dx);
        const float twist = radius * 22.0f - angle * 2.6f - wavePhase;
        const float arm = 0.5f + 0.5f * std::cos(twist);
        const float breathing = 0.72f + 0.28f * std::sin(wavePhase * 0.5f);
        return 0.035f + 0.965f * std::pow(arm, 2.0f) * breathing;
    }
    case LedMotionPattern::PoliceFlash: {
        // Alternating left/right warning blocks with a brief center blackout.
        const bool left = x < 0.5f;
        const float local = phase < 0.46f ? phase / 0.46f : (phase < 0.54f ? 0.0f : (phase - 0.54f) / 0.46f);
        const bool activeSide = phase < 0.46f ? left : !left;
        const float pulse = local < 0.18f ? 1.0f : (local < 0.34f ? 0.12f : 0.82f);
        const float block = (static_cast<int>(std::floor(x * 8.0f)) % 2 == 0) ? 1.0f : 0.58f;
        return activeSide ? pulse * block : 0.025f;
    }
    case LedMotionPattern::OrbitingBeacons: {
        // Three independent beacon heads orbit the center on a shared ring.
        // Each leaves a short luminous arc; no square outline is drawn.
        const float pixelAngle = std::atan2(dy, dx);
        float result = 0.0f;
        const float orbitRadius = 0.34f;
        const float pixelRadius = std::sqrt(dx * dx + dy * dy);
        for (int beacon = 0; beacon < 3; ++beacon) {
            const float headAngle = wavePhase + beacon * (PI2 / 3.0f);
            const float headX = std::cos(headAngle) * orbitRadius;
            const float headY = std::sin(headAngle) * orbitRadius;
            const float headDx = dx - headX;
            const float headDy = dy - headY;
            const float headDistance = std::sqrt(headDx * headDx + headDy * headDy);
            const float head = clamp01(1.0f - headDistance * 13.0f);
            float behind = std::fmod(headAngle - pixelAngle + PI2, PI2);
            const float arc = behind < 0.72f
                ? (1.0f - behind / 0.72f) *
                    clamp01(1.0f - std::fabs(pixelRadius - orbitRadius) * 13.0f)
                : 0.0f;
            result = std::max(result, std::max(head, arc * 0.72f));
        }
        return 0.018f + 0.982f * result;
    }
    case LedMotionPattern::CurvedSweep: {
        // A travelling curved front; the wave bends differently at each row.
        float front = phase + 0.19f * std::sin(y * PI2 + wavePhase * 0.5f);
        front = fract(front);
        float distance = std::fabs(x - front);
        if (distance > 0.5f) distance = 1.0f - distance;
        const float core = clamp01(1.0f - distance * 24.0f);
        const float trail = distance < 0.22f ? 0.42f * (1.0f - distance / 0.22f) : 0.0f;
        return 0.025f + 0.975f * std::max(core, trail);
    }
    case LedMotionPattern::SquareExpand:
    case LedMotionPattern::SquareCollapse: {
        // A crisp square frame grows from the center or contracts from the edges.
        const float squareRadius = std::max(std::fabs(dx), std::fabs(dy)) * 2.0f;
        const float travel = pattern == LedMotionPattern::SquareExpand
            ? phase : 1.0f - phase;
        const float target = 0.025f + travel * 0.94f;
        const float frame = clamp01(1.0f - std::fabs(squareRadius - target) * 34.0f);
        const float tailDistance = pattern == LedMotionPattern::SquareExpand
            ? target - squareRadius : squareRadius - target;
        const float tail = tailDistance > 0.0f && tailDistance < 0.12f
            ? 0.34f * (1.0f - tailDistance / 0.12f) : 0.0f;
        return 0.025f + 0.975f * std::max(frame, tail);
    }
    case LedMotionPattern::CircleExpand:
    case LedMotionPattern::CircleCollapse: {
        // A round luminous object/ring travels outward from or inward to center.
        const float travel = pattern == LedMotionPattern::CircleExpand
            ? phase : 1.0f - phase;
        const float target = 0.035f + travel * 0.67f;
        const float frame = clamp01(1.0f - std::fabs(radius - target) * 30.0f);
        const float tailDistance = pattern == LedMotionPattern::CircleExpand
            ? target - radius : radius - target;
        const float tail = tailDistance > 0.0f && tailDistance < 0.15f
            ? 0.32f * (1.0f - tailDistance / 0.15f) : 0.0f;
        return 0.025f + 0.975f * std::max(frame, tail);
    }
    case LedMotionPattern::TriangleConverge: {
        // Three bright triangular spokes travel from the outer vertices and meet at center.
        const float vertices[3][2] = {
            {0.5f, 0.02f}, {0.04f, 0.92f}, {0.96f, 0.92f}
        };
        float result = 0.0f;
        for (int i = 0; i < 3; ++i) {
            const float vx = vertices[i][0];
            const float vy = vertices[i][1];
            const float tx = vx + (0.5f - vx) * phase;
            const float ty = vy + (0.5f - vy) * phase;
            const float headDx = x - tx;
            const float headDy = y - ty;
            const float headDistance = std::sqrt(headDx * headDx + headDy * headDy);
            const float head = clamp01(1.0f - headDistance * 24.0f);
            const float lineX = x - vx;
            const float lineY = y - vy;
            const float lengthX = 0.5f - vx;
            const float lengthY = 0.5f - vy;
            const float length2 = lengthX * lengthX + lengthY * lengthY;
            const float along = (lineX * lengthX + lineY * lengthY) / length2;
            const float perpendicular = std::fabs(lineX * lengthY - lineY * lengthX)
                / std::sqrt(length2);
            const float trail = along >= std::max(0.0f, phase - 0.22f) &&
                along <= phase && perpendicular < 0.018f
                ? 0.48f * (1.0f - (phase - along) / 0.22f) : 0.0f;
            result = std::max(result, std::max(head, trail));
        }
        return 0.025f + 0.975f * result;
    }
    case LedMotionPattern::CometOrbit: {
        // One comet circles the canvas with a curved, fading tail.
        const float headAngle = wavePhase;
        const float orbitRadius = 0.36f;
        const float headX = std::cos(headAngle) * orbitRadius;
        const float headY = std::sin(headAngle) * orbitRadius * 0.88f;
        const float headDx = dx - headX;
        const float headDy = dy - headY;
        const float headDistance = std::sqrt(headDx * headDx + headDy * headDy);
        const float head = clamp01(1.0f - headDistance * 12.0f);
        const float pixelAngle = std::atan2(dy / 0.88f, dx);
        const float pixelRadius = std::sqrt(dx * dx +
            (dy / 0.88f) * (dy / 0.88f));
        const float behind = std::fmod(headAngle - pixelAngle + PI2, PI2);
        const float tail = behind < 1.35f
            ? (1.0f - behind / 1.35f) *
                clamp01(1.0f - std::fabs(pixelRadius - orbitRadius) * 10.0f)
            : 0.0f;
        return 0.018f + 0.982f * std::max(head, tail * 0.82f);
    }
    case LedMotionPattern::LadderSweepPulse: {
        // Fixed crossbars with a bright pulse travelling along every rung.
        const float rungCount = static_cast<float>(std::max<uint16_t>(1u,
            std::min<uint16_t>(7u, rows)));
        const float rungIndex = std::min(rungCount - 1.0f, std::floor(y * rungCount));
        const float rungCenter = (rungIndex + 0.5f) / rungCount;
        const float rungLine = clamp01(1.0f - std::fabs(y - rungCenter) * rungCount * 2.2f);
        const float head = fract(phase - rungIndex * 0.17f);
        const float beam = clamp01(1.0f - std::fabs(x - head) * std::max<float>(7.0f, columns * 0.82f));
        const float rail = std::max(
            clamp01(1.0f - std::fabs(x - 0.08f) * std::max<float>(8.0f, columns)),
            clamp01(1.0f - std::fabs(x - 0.92f) * std::max<float>(8.0f, columns)));
        return 0.025f + 0.975f * std::max(rungLine * (0.22f + 0.78f * beam), rail * 0.32f);
    }
    case LedMotionPattern::ChevronCascade: {
        // Repeated V-shaped chevrons travel sideways in staggered row lanes.
        const float lane = std::floor(y * 3.0f);
        const float u = fract(x * 2.35f - phase * 2.35f + lane * 0.34f);
        const float v = fract(y * 3.0f);
        const auto segmentDistance = [](float px, float py,
            float ax, float ay, float bx, float by) {
            const float vx = bx - ax, vy = by - ay;
            const float wx = px - ax, wy = py - ay;
            const float length2 = vx * vx + vy * vy;
            const float t = length2 > 0.0001f
                ? std::max(0.0f, std::min(1.0f,
                    (wx * vx + wy * vy) / length2)) : 0.0f;
            const float qx = ax + vx * t, qy = ay + vy * t;
            const float ex = px - qx, ey = py - qy;
            return std::sqrt(ex * ex + ey * ey);
        };
        const float leftArm = segmentDistance(u, v, 0.08f, 0.18f, 0.50f, 0.82f);
        const float rightArm = segmentDistance(u, v, 0.50f, 0.82f, 0.92f, 0.18f);
        const float shape = clamp01(1.0f - std::min(leftArm, rightArm) * 15.0f);
        const float pulse = 0.72f + 0.28f *
            std::sin(wavePhase + lane * (PI2 / 3.0f));
        return 0.018f + 0.982f * shape * pulse;
    }
    case LedMotionPattern::GatlingGun: {
        // Rapid Gatling fire: staggered horizontal lanes emit bright bullet
        // heads, short fading trails and a brief muzzle flash at the origin.
        const uint16_t laneCount = std::max<uint16_t>(1u,
            std::min<uint16_t>(7u, rows));
        float firing = 0.0f;
        for (uint16_t lane = 0; lane < laneCount; ++lane) {
            const float laneY = (static_cast<float>(lane) + 0.5f) /
                static_cast<float>(laneCount);
            const float laneBand = clamp01(1.0f -
                std::fabs(y - laneY) * static_cast<float>(laneCount) * 2.15f);
            const float shot = fract(phase * 6.0f -
                static_cast<float>(lane) * 0.19f);
            const float headX = 0.07f + shot * 0.86f;
            const float head = clamp01(1.0f -
                std::fabs(x - headX) * std::max<float>(9.0f, columns * 1.25f));
            const float behind = headX - x;
            const float trail = behind >= 0.0f && behind < 0.19f
                ? (1.0f - behind / 0.19f) * 0.72f : 0.0f;
            const float muzzleFlash = shot < 0.075f
                ? (1.0f - shot / 0.075f) *
                    clamp01(1.0f - std::fabs(x - 0.055f) *
                        std::max<float>(9.0f, columns * 1.4f))
                : 0.0f;
            firing = std::max(firing,
                laneBand * std::max(std::max(head, trail), muzzleFlash));
        }
        return 0.018f + 0.982f * firing;
    }
    case LedMotionPattern::LadderSweep:
    case LedMotionPattern::LadderSweepReverse:
    case LedMotionPattern::LadderSweepCenterOut:
    case LedMotionPattern::LadderSweepCenterIn:
    case LedMotionPattern::LadderSweepDoubleRunner:
    case LedMotionPattern::LadderSweepDiagonal:
    case LedMotionPattern::LadderSweepVertical:
    case LedMotionPattern::LadderSweepAlternating: {
        // Local ladder geometry: each panel calculates its own rungs and phase.
        const bool vertical = pattern == LedMotionPattern::LadderSweepVertical;
        const uint16_t rungCount = std::max<uint16_t>(1u,
            std::min<uint16_t>(7u, vertical ? columns : rows));
        const float rungCoordinate = vertical ? x : y;
        const uint16_t rung = static_cast<uint16_t>(std::min<float>(
            rungCount - 1u, std::floor(rungCoordinate * rungCount)));
        const float rungCenter = (static_cast<float>(rung) + 0.5f) / static_cast<float>(rungCount);
        float rungDistance = std::fabs(rungCoordinate - rungCenter);
        if (pattern == LedMotionPattern::LadderSweepDiagonal && !vertical)
            rungDistance = std::fabs(y - (rungCenter + (x - 0.5f) * 0.30f));
        const float rungLine = clamp01(1.0f - rungDistance * static_cast<float>(rungCount) * 2.15f);
        const float along = vertical ? y : x;
        float localPhase = phase;
        if (pattern == LedMotionPattern::LadderSweepReverse ||
            (pattern == LedMotionPattern::LadderSweep && (rung & 1u)))
            localPhase = 1.0f - phase;
        if (pattern == LedMotionPattern::LadderSweepAlternating && (rung & 1u))
            localPhase = 1.0f - phase;
        float headA = 0.10f + localPhase * 0.80f;
        float headB = 0.90f - localPhase * 0.80f;
        if (pattern == LedMotionPattern::LadderSweepCenterOut) {
            headA = 0.50f + phase * 0.40f;
            headB = 0.50f - phase * 0.40f;
        } else if (pattern == LedMotionPattern::LadderSweepCenterIn) {
            headA = 0.10f + phase * 0.40f;
            headB = 0.90f - phase * 0.40f;
        }
        const float axisScale = std::max<float>(7.0f, (vertical ? rows : columns) * 0.90f);
        const float beamA = clamp01(1.0f - std::fabs(along - headA) * axisScale);
        const float beamB = clamp01(1.0f - std::fabs(along - headB) * axisScale);
        float runner = beamA;
        if (pattern == LedMotionPattern::LadderSweepCenterOut ||
            pattern == LedMotionPattern::LadderSweepCenterIn ||
            pattern == LedMotionPattern::LadderSweepDoubleRunner)
            runner = std::max(beamA, beamB);
        const float railA = vertical
            ? clamp01(1.0f - std::fabs(y - 0.10f) * std::max<float>(8.0f, rows))
            : clamp01(1.0f - std::fabs(x - 0.10f) * std::max<float>(8.0f, columns));
        const float railB = vertical
            ? clamp01(1.0f - std::fabs(y - 0.90f) * std::max<float>(8.0f, rows))
            : clamp01(1.0f - std::fabs(x - 0.90f) * std::max<float>(8.0f, columns));
        return 0.02f + 0.98f * std::max(std::max(railA, railB) * 0.28f, rungLine * runner);
    }
    case LedMotionPattern::MultiAxisCenterBurst: {
        // A square center core emits simultaneous horizontal and vertical rays.
        const float travel = fract(phase);
        const float dxAbs = std::fabs(dx);
        const float dyAbs = std::fabs(dy);
        const float radial = std::max(dxAbs, dyAbs) * 2.0f;
        const float front = clamp01(1.0f - std::fabs(radial - travel) * 20.0f);
        const float axis = std::max(
            clamp01(1.0f - dyAbs * 20.0f),
            clamp01(1.0f - dxAbs * 20.0f));
        const float core = clamp01(1.0f - radial * 12.0f);
        const float pulse = 0.65f + 0.35f * std::sin(wavePhase * 2.0f);
        return 0.025f + 0.975f * std::max(core, front * axis * pulse);
    }
    case LedMotionPattern::TripleMirrorWave: {
        // Three mirrored wave bands use staggered phase offsets per row.
        const float rowBand = static_cast<float>(row % 3u) * 0.72f;
        const float mirrorX = 1.0f - std::fabs(x - 0.5f) * 2.0f;
        const float wave = 0.5f + 0.5f * std::sin(
            mirrorX * PI2 * 1.5f - wavePhase + rowBand);
        const float envelope = 0.58f + 0.42f * std::sin(y * PI2 * 1.5f + rowBand);
        return 0.025f + 0.975f * wave * envelope;
    }
    case LedMotionPattern::AccumulateLeftToRight:
    case LedMotionPattern::AccumulateRightToLeft:
    case LedMotionPattern::AccumulateCenterOut:
    case LedMotionPattern::AccumulateEdgesToCenter: {
        // One luminous element arrives per step and remains lit. The field
        // progressively fills, pauses at completion, then starts a new cycle.
        const uint16_t safeColumns = columns > 0u ? columns : 1u;
        const float scaled = phase * static_cast<float>(safeColumns + 1u);
        const uint16_t settled = static_cast<uint16_t>(
            std::min<float>(safeColumns, std::floor(scaled)));
        const float headProgress = scaled - std::floor(scaled);
        bool isSettled = false;
        bool isHead = false;
        if (pattern == LedMotionPattern::AccumulateLeftToRight) {
            isSettled = column < settled;
            isHead = column == settled && settled < safeColumns;
        } else if (pattern == LedMotionPattern::AccumulateRightToLeft) {
            isSettled = column >= safeColumns - settled;
            isHead = settled < safeColumns && column == safeColumns - settled - 1u;
        } else if (pattern == LedMotionPattern::AccumulateCenterOut) {
            // Measure from the center between the two middle cells on even grids.
            const uint16_t centerDistance2 = static_cast<uint16_t>(
                std::abs(static_cast<int>(2u * column + 1u) -
                         static_cast<int>(safeColumns)));
            const uint16_t maxDistance2 = safeColumns;
            const uint16_t reach2 = static_cast<uint16_t>(
                std::min<float>(maxDistance2, std::floor(scaled)));
            isSettled = centerDistance2 <= reach2;
            isHead = centerDistance2 == reach2 + 1u;
        } else {
            // Symmetric edge-in motion: both outermost cells start together.
            const uint16_t edgeDistance = std::min<uint16_t>(
                column, static_cast<uint16_t>(safeColumns - 1u - column));
            const uint16_t reach = static_cast<uint16_t>(
                std::min<float>((safeColumns + 1u) / 2u, std::floor(scaled * 0.5f)));
            isSettled = edgeDistance < reach;
            isHead = edgeDistance == reach;
        }
        if (isSettled)
            return 1.0f;
        if (isHead)
            return 0.35f + 0.65f * headProgress;
        return 0.018f;
    }
    case LedMotionPattern::SideAnchoredCenterSlider: {
        // Both outer anchors stay illuminated; a center element slides
        // between them and reverses at each end.
        const float travel = 0.5f - 0.5f * std::cos(wavePhase);
        const float leftDistance = x;
        const float rightDistance = 1.0f - x;
        const float centerPosition = 0.12f + 0.76f * travel;
        const float slider = clamp01(1.0f - std::fabs(x - centerPosition) * columns * 0.85f);
        const float anchors = (leftDistance < 0.075f || rightDistance < 0.075f) ? 1.0f : 0.0f;
        const float chevron = clamp01(1.0f - std::fabs(x - centerPosition) * columns * 0.42f);
        return std::max(anchors, std::max(slider, chevron * 0.72f));
    }
    case LedMotionPattern::CenterAnchoredSideSlider: {
        // A fixed center anchor remains lit while two side elements slide
        // outward/inward in mirrored motion.
        const float travel = 0.5f - 0.5f * std::cos(wavePhase);
        const float sidePosition = 0.10f + 0.40f * travel;
        const float leftSlider = clamp01(1.0f - std::fabs(x - sidePosition) * columns * 0.85f);
        const float rightSlider = clamp01(1.0f - std::fabs(x - (1.0f - sidePosition)) * columns * 0.85f);
        const float centerAnchor = clamp01(1.0f - std::fabs(x - 0.5f) * columns * 0.9f);
        const float leftChevron = clamp01(1.0f - std::fabs(x - sidePosition) * columns * 0.42f);
        const float rightChevron = clamp01(1.0f - std::fabs(x - (1.0f - sidePosition)) * columns * 0.42f);
        return std::max(centerAnchor, std::max(leftSlider, std::max(rightSlider,
            0.72f * std::max(leftChevron, rightChevron))));
    }
    case LedMotionPattern::SegmentedCenterExpand: {
        // Rectangular segments expand from the center toward both horizontal edges.
        const float distance = std::fabs(x - 0.5f) * 2.0f;
        const float frontPosition = fract(phase);
        const float front = clamp01(1.0f - std::fabs(distance - frontPosition) * 24.0f);
        const float rowGate = (row % 2u) == 0u ? 1.0f : 0.72f;
        const float segment = (static_cast<uint16_t>(std::floor(x * 8.0f)) % 2u) == 0u
            ? 1.0f : 0.58f;
        return 0.025f + 0.975f * front * rowGate * segment;
    }
    case LedMotionPattern::TetrisDrop: {
        // Discrete falling tetromino-like blocks: each lane has a stable
        // pseudo-random stack height and one moving piece above the stack.
        const uint16_t lanes = std::max<uint16_t>(1u, std::min<uint16_t>(columns, 12u));
        const uint16_t lane = std::min<uint16_t>(lanes - 1u,
            static_cast<uint16_t>(x * lanes));
        uint32_t seed = static_cast<uint32_t>(lane) * 0x45d9f3bu + 0x9e3779b9u;
        seed ^= seed >> 16; seed *= 0x7feb352du; seed ^= seed >> 15;
        const float stack = 0.12f + 0.55f * static_cast<float>(seed & 1023u) / 1023.0f;
        const float lanePhase = fract(phase * 1.6f + static_cast<float>(lane) * 0.173f);
        const float fallingY = 1.0f - lanePhase * (1.0f - stack);
        const float blockH = std::max<float>(0.08f, 2.2f / std::max<uint16_t>(rows, 1u));
        const float block = clamp01(1.0f - std::fabs(y - fallingY) / blockH);
        const float settled = y > 1.0f - stack ? 0.58f : 0.0f;
        const float laneGap = fract(x * lanes);
        const float width = clamp01(1.0f - std::fabs(laneGap - 0.5f) * 0.18f);
        return 0.018f + 0.982f * std::max(block, settled) * width;
    }
    case LedMotionPattern::DnaHelix: {
        // Two interwoven rails with discrete cross-links form a moving DNA ladder.
        if (rows <= 1u) {
            const float strandA = 0.5f + 0.5f * std::sin(x * PI2 * 2.0f - wavePhase);
            const float strandB = 0.5f + 0.5f * std::sin(x * PI2 * 2.0f + wavePhase + PI2 * 0.5f);
            const float links = 0.5f + 0.5f * std::sin(x * PI2 * 8.0f);
            return 0.018f + 0.982f * clamp01(std::max(strandA, strandB) * (0.72f + 0.28f * links));
        }
        const float turns = 2.0f;
        const float angle = x * turns * PI2 - wavePhase;
        const float railA = 0.5f + 0.31f * std::sin(angle);
        const float railB = 0.5f - 0.31f * std::sin(angle);
        const float railWidth = std::max<float>(0.018f, 1.35f / std::max<uint16_t>(rows, 7u));
        const float a = clamp01(1.0f - std::fabs(y - railA) / railWidth);
        const float b = clamp01(1.0f - std::fabs(y - railB) / railWidth);
        const float rungPhase = fract(x * 10.0f);
        const float rungX = std::min(rungPhase, 1.0f - rungPhase);
        const float rungGate = clamp01(1.0f - rungX * std::max<float>(8.0f, columns * 0.9f));
        const float between = y >= std::min(railA, railB) && y <= std::max(railA, railB) ? 1.0f : 0.0f;
        const float rung = rungGate * between * 0.72f;
        const float shimmer = 0.82f + 0.18f * std::sin(wavePhase + x * PI2 * 10.0f);
        return 0.018f + 0.982f * std::max(std::max(a, b), rung) * shimmer;
    }
    case LedMotionPattern::MorseSignal: {
        // Triple Helix: three intertwined moving rails with bright cross-links.
        const float angle = x * PI2 * 2.0f - wavePhase;
        const float railA = 0.5f + 0.34f * std::sin(angle);
        const float railB = 0.5f + 0.34f * std::sin(angle + PI2 / 3.0f);
        const float railC = 0.5f + 0.34f * std::sin(angle + 2.0f * PI2 / 3.0f);
        const float width = std::max<float>(0.035f, 1.45f /
            std::max<uint16_t>(rows, 7u));
        const float a = clamp01(1.0f - std::fabs(y - railA) / width);
        const float b = clamp01(1.0f - std::fabs(y - railB) / width);
        const float c = clamp01(1.0f - std::fabs(y - railC) / width);
        const float linkPhase = fract(x * 12.0f);
        const float linkGate = clamp01(1.0f -
            std::min(linkPhase, 1.0f - linkPhase) *
            std::max<float>(8.0f, columns * 0.85f));
        const float low = std::min(railA, std::min(railB, railC));
        const float high = std::max(railA, std::max(railB, railC));
        const float links = linkGate * (y >= low && y <= high ? 0.72f : 0.0f);
        const float shimmer = 0.78f + 0.22f *
            (0.5f + 0.5f * std::sin(wavePhase * 1.4f + x * PI2 * 12.0f));
        return 0.018f + 0.982f * std::max(std::max(a, b), std::max(c, links)) * shimmer;
    }
    case LedMotionPattern::GlyphMorph: {
        // A large symbol morphs between plus, diamond, square and ring.
        const float px = std::fabs(x - 0.5f) * 2.0f;
        const float py = std::fabs(y - 0.5f) * 2.0f;
        const float t = fract(phase * 0.5f) * 4.0f;
        const int stage = static_cast<int>(t);
        const float blend = t - static_cast<float>(stage);
        const float dPlus = std::min(std::fabs(px), std::fabs(py));
        const float dDiamond = std::fabs(px + py - 1.0f) * 0.7071f;
        const float dSquare = std::min(std::fabs(px - 0.82f), std::fabs(py - 0.82f));
        const float radius = std::sqrt(px * px + py * py);
        const float dRing = std::fabs(radius - 0.72f);
        const float distances[4] = {dPlus, dDiamond, dSquare, dRing};
        const float a = distances[stage & 3];
        const float b = distances[(stage + 1) & 3];
        const float d = a * (1.0f - blend) + b * blend;
        const float thickness = std::max<float>(0.055f, 1.25f /
            std::max<uint16_t>(std::min(columns, rows), 1u));
        const float edge = clamp01(1.0f - d / thickness);
        const float shimmer = 0.82f + 0.18f * std::sin(wavePhase + radius * 8.0f);
        return 0.018f + 0.982f * edge * shimmer;
    }
    case LedMotionPattern::PixelShuffle: {
        // Serpentine Ribbon: two luminous S-curves travel in opposite phase,
        // joined by short cross-links that sweep along the whole matrix.
        const float angle = x * PI2 * 1.65f + wavePhase * 1.15f;
        const float centerA = 0.5f + 0.30f * std::sin(angle);
        const float centerB = 0.5f - 0.30f * std::sin(angle + 0.65f);
        const float thickness = std::max<float>(0.04f, 1.35f /
            std::max<uint16_t>(rows, 7u));
        const float ribbonA = clamp01(1.0f - std::fabs(y - centerA) / thickness);
        const float ribbonB = clamp01(1.0f - std::fabs(y - centerB) / thickness);
        const float bridgePhase = fract(x * 9.0f - phase * 1.8f);
        const float bridgeGate = clamp01(1.0f -
            std::min(bridgePhase, 1.0f - bridgePhase) *
            std::max<float>(7.0f, columns * 0.72f));
        const float between = y >= std::min(centerA, centerB) &&
            y <= std::max(centerA, centerB) ? 0.58f : 0.0f;
        const float movingKnot = 0.72f + 0.28f *
            (0.5f + 0.5f * std::sin(wavePhase * 1.7f - x * PI2 * 5.0f));
        const float bridges = bridgeGate * between;
        return 0.018f + 0.982f *
            std::max(std::max(ribbonA, ribbonB), bridges) * movingKnot;
    }
    case LedMotionPattern::EqualizerBars: {
        // Independent vertical bar heights create a live equalizer, not falling streams.
        const uint16_t barCount = std::max<uint16_t>(1u,
            std::min<uint16_t>(columns, 16u));
        const uint16_t bar = static_cast<uint16_t>(std::min<float>(
            barCount - 1u, std::floor(x * barCount)));
        const float lane = static_cast<float>(bar) * 1.71f;
        const float a = 0.5f + 0.5f * std::sin(wavePhase * 1.15f + lane);
        const float b = 0.5f + 0.5f * std::sin(wavePhase * 0.73f - lane * 1.37f + 1.2f);
        const float height = 0.16f + 0.84f * (0.62f * a + 0.38f * b);
        const float barBottom = 1.0f - y;
        if (rows <= 1u) return 0.18f + 0.82f * height;
        const float lit = clamp01((height - barBottom) * std::max<float>(8.0f, rows * 1.5f));
        const float gap = fract(x * barCount);
        const float widthGate = clamp01(1.0f - std::fabs(gap - 0.5f) * 0.22f);
        return 0.018f + 0.982f * lit * widthGate;
    }
    case LedMotionPattern::CellularPulse: {
        // Orbital Helix: paired spiral arms rotate around a shifting core,
        // with orbiting beacons and a soft expanding ring.
        const float px = (x - 0.5f) * 1.65f;
        const float py = (y - 0.5f);
        const float radius = std::sqrt(px * px + py * py);
        const float angle = std::atan2(py, px);
        const float spiralA = std::fabs(radius -
            (0.08f + 0.42f * fract((angle / PI2) + phase * 1.35f)));
        const float spiralB = std::fabs(radius -
            (0.08f + 0.42f * fract((-angle / PI2) + phase * 1.35f)));
        const float armWidth = std::max<float>(0.045f, 1.4f /
            std::max<uint16_t>(std::min(columns, rows), 7u));
        const float armA = clamp01(1.0f - spiralA / armWidth);
        const float armB = clamp01(1.0f - spiralB / armWidth);
        const float ringRadius = 0.18f + 0.20f *
            (0.5f + 0.5f * std::sin(wavePhase * 0.8f));
        const float ring = clamp01(1.0f -
            std::fabs(radius - ringRadius) / (armWidth * 1.35f));
        const float beaconAngle = angle - wavePhase * 1.4f;
        const float beacon = clamp01(1.0f -
            std::fabs(radius - 0.38f) / (armWidth * 1.8f)) *
            clamp01(1.0f - std::fabs(std::sin(beaconAngle * 2.0f)) * 7.0f);
        const float core = clamp01(1.0f - radius / 0.12f) *
            (0.65f + 0.35f * std::sin(wavePhase * 2.0f));
        return 0.018f + 0.982f *
            std::max(std::max(armA, armB), std::max(ring * 0.62f,
                std::max(beacon, core)));
    }


    case LedMotionPattern::ArrowRight:
    case LedMotionPattern::ArrowLeft:
    case LedMotionPattern::ArrowUp:
    case LedMotionPattern::ArrowDown:
    case LedMotionPattern::OpposingArrows: {
        // Full-matrix arrow field: repeated arrow glyphs occupy the whole
        // matrix. The glyph field itself translates, rather than merely
        // animating color inside one stationary arrow.
        const auto lineDistance = [&](float px, float py, float ax, float ay, float bx, float by) {
            const float vx = bx - ax, vy = by - ay;
            const float wx = px - ax, wy = py - ay;
            const float length2 = vx * vx + vy * vy;
            const float t = length2 > 0.0001f
                ? clamp01((wx * vx + wy * vy) / length2) : 0.0f;
            const float dxLine = px - (ax + t * vx);
            const float dyLine = py - (ay + t * vy);
            return std::sqrt(dxLine * dxLine + dyLine * dyLine);
        };
        const auto arrowShape = [&](float u, float v) {
            const float upper = lineDistance(u, v, 0.16f, 0.12f, 0.84f, 0.50f);
            const float lower = lineDistance(u, v, 0.84f, 0.50f, 0.16f, 0.88f);
            const float first = std::min(upper, lower);
            const float innerUpper = lineDistance(u, v, 0.38f, 0.12f, 0.94f, 0.50f);
            const float innerLower = lineDistance(u, v, 0.94f, 0.50f, 0.38f, 0.88f);
            const float second = std::min(innerUpper, innerLower);
            return first < 0.095f || (columns >= 20u && second < 0.075f);
        };

        // Select a compact grid based on the actual matrix resolution.
        // Clamp counts to keep each arrow large enough to read.
        const float tileColumns = static_cast<float>(
            columns < 8u ? 2u : (columns < 16u ? 3u : 4u));
        const float tileRows = static_cast<float>(
            rows < 6u ? 1u : (rows < 12u ? 2u : 3u));
        const float zoom = 0.86f + 0.14f * (0.5f + 0.5f *
            std::sin(wavePhase));
        const float rowPhase = std::floor(y * tileRows);
        float u = 0.0f;
        float v = 0.0f;
        float axis = 0.0f;
        bool pointsRight = true;

        if (pattern == LedMotionPattern::OpposingArrows) {
            // Two full-height fields travel toward the center:
            // left half points/moves right, right half points/moves left.
            const bool rightHalf = x >= 0.5f;
            const float halfX = rightHalf ? (x - 0.5f) * 2.0f : x * 2.0f;
            const float halfColumns = tileColumns;
            const float directionPhase = rightHalf ? -phase : phase;
            u = fract(halfX * halfColumns - directionPhase * halfColumns
                + rowPhase * 0.5f);
            v = fract(y * tileRows);
            pointsRight = !rightHalf;
            axis = u;
            if (!pointsRight)
                axis = 1.0f - u;
        } else if (pattern == LedMotionPattern::ArrowRight ||
                   pattern == LedMotionPattern::ArrowLeft) {
            const float directionPhase =
                pattern == LedMotionPattern::ArrowRight ? phase : -phase;
            u = fract(x * tileColumns - directionPhase * tileColumns
                + rowPhase * 0.5f);
            v = fract(y * tileRows);
            pointsRight = pattern == LedMotionPattern::ArrowRight;
            axis = pointsRight ? u : 1.0f - u;
        } else {
            const float directionPhase =
                pattern == LedMotionPattern::ArrowDown ? phase : -phase;
            // Alternate columns slightly so the vertical stream has a
            // staggered, conveyor-like rhythm instead of a rigid block.
            const float columnPhase = std::floor(x * tileColumns) * 0.5f;
            v = fract(y * tileRows - directionPhase * tileRows
                + columnPhase);
            u = fract(x * tileColumns);
            pointsRight = pattern == LedMotionPattern::ArrowDown;
            axis = pointsRight ? v : 1.0f - v;
        }

        // A subtle breathing scale makes the whole arrow field feel alive.
        // Coordinates stay inside each tile, avoiding per-frame allocations.
        u = (u - 0.5f) / zoom + 0.5f;
        v = (v - 0.5f) / zoom + 0.5f;
        if (u < 0.0f || u > 1.0f || v < 0.0f || v > 1.0f)
            return 0.018f;

        // Rotate the same glyph for vertical directions. For left-facing
        // arrows mirror the longitudinal coordinate.
        float shapeU = u;
        float shapeV = v;
        if (pattern == LedMotionPattern::ArrowLeft ||
            (pattern == LedMotionPattern::OpposingArrows && !pointsRight))
            shapeU = 1.0f - shapeU;
        if (pattern == LedMotionPattern::ArrowUp ||
            pattern == LedMotionPattern::ArrowDown) {
            shapeU = pointsRight ? v : 1.0f - v;
            shapeV = u;
        }

        if (!arrowShape(shapeU, shapeV))
            return 0.018f;

        // Moving highlights travel along each arrow while brightness pulses
        // are staggered by row/column to add depth without hiding the glyph.
        const float cellIndex = pattern == LedMotionPattern::ArrowUp ||
            pattern == LedMotionPattern::ArrowDown
                ? std::floor(x * tileColumns)
                : rowPhase;
        const float highlight = fract(axis * 1.35f - phase * 2.4f
            + cellIndex * 0.23f);
        const float pulse = 0.72f + 0.28f *
            (0.5f + 0.5f * std::sin(wavePhase + cellIndex * 1.7f));
        return (highlight < 0.34f ? 1.0f : 0.68f) * pulse;
    }
    }
    (void)columns;
    (void)rows;
    return 1.0f;
}

} // namespace VLS
