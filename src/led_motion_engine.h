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
    const auto isRemovedPattern = [](LedMotionPattern pattern) {
        switch (pattern) {
        case LedMotionPattern::AccumulateLeftToRight:
        case LedMotionPattern::AccumulateRightToLeft:
        case LedMotionPattern::AccumulateCenterOut:
        case LedMotionPattern::AccumulateEdgesToCenter:
        case LedMotionPattern::TetrisDrop:
        case LedMotionPattern::CellularPulse:
        case LedMotionPattern::Heartbeat:
        case LedMotionPattern::PrismPulse:
        case LedMotionPattern::TriangleConverge:
        case LedMotionPattern::CometOrbit:
        case LedMotionPattern::TwinStreamSerpentine:
        case LedMotionPattern::QuadStreamSerpentine:
        case LedMotionPattern::TwinStreamCurvedPull:
        case LedMotionPattern::QuadStreamCurvedPull:
        case LedMotionPattern::ChevronSpiralVortex:
        case LedMotionPattern::ChevronTeleportBurst:
            return true;
        default:
            return pattern == LedMotionPattern::Rolling ||
                pattern == LedMotionPattern::AlternateRows ||
                pattern == LedMotionPattern::AlternateColumns ||
                pattern == LedMotionPattern::MultiAxisCenterBurst ||
                pattern == LedMotionPattern::MirrorDiagonalDiverge;
        }
    };
    if (playback == MotionPlaybackMode::Manual)
        return (effect.motionPattern == LedMotionPattern::RetiredAdvancedMotionSlot ||
                isRemovedPattern(effect.motionPattern))
            ? LedMotionPattern::LeftToRight : effect.motionPattern;
    const uint32_t interval = intervalMs < 500 ? 500 : intervalMs;
    const uint32_t step = timeMs / interval;
    static const LedMotionPattern sequentialOrder[] = {
        LedMotionPattern::LeftToRight, LedMotionPattern::RightToLeft,
        LedMotionPattern::CenterOut, LedMotionPattern::EdgeToCenter,
        LedMotionPattern::ZoomIn, LedMotionPattern::ZoomOut,
        LedMotionPattern::FadeIn, LedMotionPattern::FadeOut,
        LedMotionPattern::Flow, LedMotionPattern::Wave, LedMotionPattern::Diagonal,
        LedMotionPattern::Ripple, LedMotionPattern::Pulse, LedMotionPattern::Checkerboard,
        LedMotionPattern::Windmill, LedMotionPattern::Spiral, LedMotionPattern::Starburst,
        LedMotionPattern::LaserWrite, LedMotionPattern::LaserWeld,
        LedMotionPattern::ArrowLeft, LedMotionPattern::ArrowRight,
        LedMotionPattern::ArrowUp, LedMotionPattern::ArrowDown,
        LedMotionPattern::OpposingArrows, LedMotionPattern::CenterCollision,
        LedMotionPattern::CenterBurst, LedMotionPattern::DiagonalCollision,
        LedMotionPattern::DiagonalCenterBurst, LedMotionPattern::MultiCollision,
        LedMotionPattern::CrossBurst, LedMotionPattern::RadialBurst,
        LedMotionPattern::PingPong, LedMotionPattern::MirrorReflection,
        LedMotionPattern::ReflectiveWave, LedMotionPattern::CollisionRebound,
        LedMotionPattern::CenterSplit, LedMotionPattern::DualFlow,
        LedMotionPattern::MirroredDiagonal, LedMotionPattern::DoubleRebound,
        LedMotionPattern::VerticalSweep, LedMotionPattern::SideCollision,
        LedMotionPattern::CornerBurst, LedMotionPattern::TwinSpiral,
        LedMotionPattern::OrbitRing, LedMotionPattern::MeteorShower,
        LedMotionPattern::CometChase, LedMotionPattern::KnightScanner,
        LedMotionPattern::Heartbeat, LedMotionPattern::AuroraFlow,
        LedMotionPattern::PrismPulse, LedMotionPattern::FlameFlicker,
        LedMotionPattern::Waterfall, LedMotionPattern::Vortex,
        LedMotionPattern::SinglePanelFlutterWave, LedMotionPattern::OrbitingBeacons,
        LedMotionPattern::CurvedSweep, LedMotionPattern::SquareExpand,
        LedMotionPattern::SquareCollapse, LedMotionPattern::CircleExpand,
        LedMotionPattern::CircleCollapse, LedMotionPattern::TriangleConverge,
        LedMotionPattern::CometOrbit, LedMotionPattern::LadderSweepPulse,
        LedMotionPattern::ChevronCascade, LedMotionPattern::LadderSweep,
        LedMotionPattern::TripleMirrorWave, LedMotionPattern::SegmentedCenterExpand,
        LedMotionPattern::AccumulateLeftToRight, LedMotionPattern::AccumulateRightToLeft,
        LedMotionPattern::AccumulateCenterOut, LedMotionPattern::AccumulateEdgesToCenter,
        LedMotionPattern::SideAnchoredCenterSlider, LedMotionPattern::CenterAnchoredSideSlider,
        LedMotionPattern::TetrisDrop, LedMotionPattern::DnaHelix,
        LedMotionPattern::MorseSignal, LedMotionPattern::GlyphMorph,
        LedMotionPattern::PixelShuffle, LedMotionPattern::EqualizerBars,
        LedMotionPattern::CellularPulse, LedMotionPattern::LadderSweepReverse,
        LedMotionPattern::LadderSweepCenterOut, LedMotionPattern::LadderSweepCenterIn,
        LedMotionPattern::LadderSweepDoubleRunner, LedMotionPattern::GatlingGun,
        LedMotionPattern::LadderSweepDiagonal, LedMotionPattern::LadderSweepVertical,
        LedMotionPattern::LadderSweepAlternating, LedMotionPattern::MirrorDiagonalCross,
        LedMotionPattern::MirrorDiagonalConverge, LedMotionPattern::SegmentedFlutterWave,
        LedMotionPattern::MirrorDiagonalReverse, LedMotionPattern::MirrorDiagonalDouble,
        LedMotionPattern::MirrorDiagonalDiamond, LedMotionPattern::BulletBarrage,
        LedMotionPattern::DualCounterRotatingWindmills, LedMotionPattern::CenterClashDispersion,
        LedMotionPattern::DoubleSegmentedFlutterWave, LedMotionPattern::TripleSegmentedFlutterWave,
        LedMotionPattern::FiveDragonsSequential, LedMotionPattern::FiveDragonsTeleport,
        LedMotionPattern::PanelSegmentedFlutterWave, LedMotionPattern::PairedPanelSegmentedFlutterWave,
        LedMotionPattern::PairedPanelSegmentedFlutterWaveV2,
        LedMotionPattern::PairedPanelSegmentedFlutterWaveV3,
        LedMotionPattern::PairedPanelSegmentedFlutterWaveV4,
        LedMotionPattern::BoxCrossfire, LedMotionPattern::BoxSplitBurst,
        LedMotionPattern::ChevronDoubleRunner, LedMotionPattern::ChevronTripleRunner,
        LedMotionPattern::ChevronDoubleOpposingPair, LedMotionPattern::ChevronTripleOpposingPair,
        LedMotionPattern::ChevronFadeTrail, LedMotionPattern::ChevronDelayedCascade,
        LedMotionPattern::ChevronTeleportBurst, LedMotionPattern::ChevronSpiralVortex,
        LedMotionPattern::DotSpiral, LedMotionPattern::TwinDotVortex,
        LedMotionPattern::DoubleCoreDotVortex,
        LedMotionPattern::TwinStreamSerpentine, LedMotionPattern::QuadStreamSerpentine,
        LedMotionPattern::TwinStreamCurvedPull, LedMotionPattern::QuadStreamCurvedPull,
        LedMotionPattern::BlackHole, LedMotionPattern::PinballRicochet,
        LedMotionPattern::KineticFan, LedMotionPattern::MechanicalIris,
        LedMotionPattern::HolographicDimension, LedMotionPattern::HolographicKaleidoscope,
        LedMotionPattern::MeteorGalaxy,
        LedMotionPattern::PairPanelFlutterWave,
        LedMotionPattern::PrismKaleidoMatrix,
        LedMotionPattern::MirrorFacetCascade,
        LedMotionPattern::InfiniteMirrorRecursion,
        LedMotionPattern::KaleidoMirrorFolding,
        LedMotionPattern::HolographicTessellation,
        LedMotionPattern::GeometricFractalBloom
    };
    const uint32_t count = static_cast<uint32_t>(
        sizeof(sequentialOrder) / sizeof(sequentialOrder[0]));
    if (playback == MotionPlaybackMode::Sequential) {
        for (uint32_t offset = 0; offset < count; ++offset) {
            const LedMotionPattern candidate = sequentialOrder[(step + offset) % count];
            if (!isRemovedPattern(candidate)) return candidate;
        }
        return LedMotionPattern::LeftToRight;
    }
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
            LedMotionPattern::Vortex, LedMotionPattern::SinglePanelFlutterWave,
            LedMotionPattern::OrbitingBeacons, LedMotionPattern::CurvedSweep,
            LedMotionPattern::SquareExpand, LedMotionPattern::SquareCollapse,
            LedMotionPattern::CircleExpand, LedMotionPattern::CircleCollapse,
            LedMotionPattern::TriangleConverge, LedMotionPattern::CometOrbit,
            LedMotionPattern::RightToLeft, LedMotionPattern::EdgeToCenter,
            LedMotionPattern::ZoomOut, LedMotionPattern::Flow,
            LedMotionPattern::LadderSweepPulse, LedMotionPattern::ChevronCascade,
            LedMotionPattern::LadderSweep,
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
            LedMotionPattern::SegmentedFlutterWave,
            LedMotionPattern::MirrorDiagonalReverse, LedMotionPattern::MirrorDiagonalDouble,
            LedMotionPattern::MirrorDiagonalDiamond, LedMotionPattern::BulletBarrage,
            LedMotionPattern::DualCounterRotatingWindmills, LedMotionPattern::CenterClashDispersion,
            LedMotionPattern::DoubleSegmentedFlutterWave,
            LedMotionPattern::TripleSegmentedFlutterWave,
            LedMotionPattern::FiveDragonsSequential,
            LedMotionPattern::FiveDragonsTeleport,
            LedMotionPattern::PanelSegmentedFlutterWave,
            LedMotionPattern::PairedPanelSegmentedFlutterWave,
            LedMotionPattern::PairedPanelSegmentedFlutterWaveV2,
            LedMotionPattern::PairedPanelSegmentedFlutterWaveV3,
            LedMotionPattern::PairedPanelSegmentedFlutterWaveV4,
            LedMotionPattern::BoxCrossfire, LedMotionPattern::BoxSplitBurst,
            LedMotionPattern::ChevronDoubleRunner, LedMotionPattern::ChevronTripleRunner,
            LedMotionPattern::ChevronDoubleOpposingPair, LedMotionPattern::ChevronTripleOpposingPair,
            LedMotionPattern::ChevronFadeTrail, LedMotionPattern::ChevronDelayedCascade,
            LedMotionPattern::ChevronTeleportBurst, LedMotionPattern::ChevronSpiralVortex,
            LedMotionPattern::DotSpiral, LedMotionPattern::TwinDotVortex,
            LedMotionPattern::DoubleCoreDotVortex,
            LedMotionPattern::TwinStreamSerpentine, LedMotionPattern::QuadStreamSerpentine,
            LedMotionPattern::TwinStreamCurvedPull, LedMotionPattern::QuadStreamCurvedPull,
            LedMotionPattern::BlackHole, LedMotionPattern::PinballRicochet,
            LedMotionPattern::KineticFan, LedMotionPattern::MechanicalIris,
            LedMotionPattern::HolographicDimension, LedMotionPattern::HolographicKaleidoscope,
            LedMotionPattern::MeteorGalaxy,
            LedMotionPattern::PairPanelFlutterWave,
            LedMotionPattern::PrismKaleidoMatrix,
            LedMotionPattern::MirrorFacetCascade,
            LedMotionPattern::InfiniteMirrorRecursion,
            LedMotionPattern::KaleidoMirrorFolding,
            LedMotionPattern::HolographicTessellation,
            LedMotionPattern::GeometricFractalBloom
        };
        const uint32_t size = static_cast<uint32_t>(sizeof(automaticOrder) / sizeof(automaticOrder[0]));
        for (uint32_t offset = 0; offset < size; ++offset) {
            const LedMotionPattern candidate = automaticOrder[(step + offset) % size];
            if (!isRemovedPattern(candidate)) return candidate;
        }
        return LedMotionPattern::LeftToRight;
    }
    uint32_t value = step ^ (effect.motionPattern == LedMotionPattern::LeftToRight ? 0x9E3779B9u : 0x85EBCA6Bu);
    value ^= value >> 16;
    value *= 0x7FEB352Du;
    value ^= value >> 15;
    value *= 0x846CA68Bu;
    value ^= value >> 16;
    for (uint32_t offset = 0; offset < count; ++offset) {
        const LedMotionPattern candidate = sequentialOrder[(value + offset) % count];
        if (!isRemovedPattern(candidate)) return candidate;
    }
    return LedMotionPattern::LeftToRight;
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
    state.elapsedCycles = static_cast<float>(timeMs) * effect.speed / 1800.0f;
    state.pattern = ResolveMotionPattern(effect, timeMs, playback, state.intervalMs);
    state.previousPattern = state.pattern;
    state.transitionProgress = 1.0f;
    // Smoothly blend automatic/sequential/random pattern changes. This is
    // resolved once per placement frame and shared by all its pixels.
    // Manual playback deliberately remains immediate because the user has
    // explicitly selected one fixed pattern.
    if (playback != MotionPlaybackMode::Manual && state.cycleIndex > 0u) {
        const uint32_t transitionMs = std::min<uint32_t>(
            1400u, std::max<uint32_t>(500u, state.intervalMs / 3u));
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
    float elapsedCycles = 0.0f,
    uint8_t stroboPanelCount = 0u,
    uint16_t stroboPanelRows = 0u,
    uint8_t stroboPanelGapRows = 0u,
    uint8_t spermatozoaMode = 0u,
    uint8_t spermatozoaLaneCount = 5u
) {
    constexpr float PI2 = 6.28318530717958647692f;

    // Keep the longer, pattern-specific cycle without adding per-pixel
    // trigonometric modulation. The previous spatial drift evaluated several
    // sin() calls for every LED cell and visibly warped otherwise stable shapes.
    // A small integer hash gives each pattern a distinct, deterministic rate.
    const uint32_t patternHash =
        static_cast<uint32_t>(pattern) * 2654435761u + 2246822519u;
    const float patternNoise =
        static_cast<float>((patternHash >> 8u) & 0xFFFFu) / 65535.0f;
    float patternRate = 0.44f + 0.16f * patternNoise;
    // Keep a substantial cycle, but avoid the excessively slow 0.085-0.12
    // rates that made the replacement patterns appear almost stationary.
    switch (pattern) {
    case LedMotionPattern::PinballRicochet: patternRate = 0.17f; break;
    case LedMotionPattern::KineticFan: patternRate = 0.15f; break;
    case LedMotionPattern::MechanicalIris: patternRate = 0.12f; break;
    case LedMotionPattern::HolographicDimension: patternRate = 0.10f; break;
    case LedMotionPattern::HolographicKaleidoscope: patternRate = 0.085f; break;
    case LedMotionPattern::MeteorGalaxy: patternRate = 0.14f; break;
    case LedMotionPattern::PrismKaleidoMatrix: patternRate = 0.105f; break;
    case LedMotionPattern::MirrorFacetCascade: patternRate = 0.105f; break;
    case LedMotionPattern::InfiniteMirrorRecursion: patternRate = 0.105f; break;
    case LedMotionPattern::KaleidoMirrorFolding: patternRate = 0.105f; break;
    case LedMotionPattern::HolographicTessellation: patternRate = 0.105f; break;
    case LedMotionPattern::GeometricFractalBloom: patternRate = 0.105f; break;
    default: break;
    }
    const float longClock = elapsedCycles * patternRate;
    const auto motionFract = [](float value) {
        return value - std::floor(value);
    };
    // Preserve panel-specific phase offsets while keeping one coherent phase
    // across the complete matrix. Spatial variation belongs to each pattern,
    // not to a hidden phase warp applied to every pattern.
    float panelPhaseOffset = phase - motionFract(elapsedCycles);
    if (panelPhaseOffset > 0.5f)
        panelPhaseOffset -= 1.0f;
    else if (panelPhaseOffset < -0.5f)
        panelPhaseOffset += 1.0f;
    phase = motionFract(longClock + panelPhaseOffset);
    const float wavePhase = PI2 * phase;
    // Lightweight non-radial motion patterns. Each uses broad connected
    // geometry, smooth ping-pong travel and mirrored rectangular coordinates.
    // No polar coordinates, radial distance, per-cell trigonometry or sparkles.
    const auto localClamp = [](float value) {
        return value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
    };
    const auto smoothMotion = [&](float value) {
        value = localClamp(value);
        return value * value * (3.0f - 2.0f * value);
    };
    const auto motionBand = [&](float distance, float width) {
        return localClamp(1.0f - std::fabs(distance) / std::max(0.001f, width));
    };
    const float mirrorX = std::fabs(x - 0.5f) * 2.0f;
    const float mirrorY = std::fabs(y - 0.5f) * 2.0f;

    // Six replacement patterns use a full-cycle clock. There is no inactive
    // phase gate: every pattern returns to its exact starting geometry at
    // phase 1 -> 0, avoiding frozen tails and visible loop jumps.
    const auto localClamp = [](float value) {
        return value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
    };
    const auto smoothMotion = [&](float value) {
        value = localClamp(value);
        return value * value * (3.0f - 2.0f * value);
    };
    const auto motionBand = [&](float distance, float width) {
        return localClamp(1.0f - std::fabs(distance) /
            std::max(0.001f, width));
    };
    const auto wrap01 = [](float value) {
        return value - std::floor(value);
    };
    // Smooth triangular travel: position and velocity are continuous at
    // both endpoints; direction reverses only at zero velocity.
    const auto smoothBounce = [&](float p, bool& forward) {
        const float q = wrap01(p);
        const float half = q < 0.5f ? q * 2.0f : (q - 0.5f) * 2.0f;
        forward = q < 0.5f;
        const float eased = smoothMotion(half);
        return forward ? eased : 1.0f - eased;
    };
    // Tapered directional unit: a broad body and a pointed leading nose.
    const auto queueUnit = [&](float along, float across,
                               float center, float direction) {
        const float local = (along - center) * direction;
        const float body = motionBand(local + 0.025f, 0.175f) *
            motionBand(across, 0.082f);
        const float noseProgress = localClamp((local - 0.075f) / 0.19f);
        const float noseHalfWidth = 0.095f * (1.0f - noseProgress);
        const float nose = (local >= 0.075f && local <= 0.265f)
            ? localClamp(1.0f - std::fabs(across) /
                std::max(0.012f, noseHalfWidth)) : 0.0f;
        return localClamp(std::max(body, nose));
    };
    const auto chevronBand = [&](float px, float py,
                                 float centerY, float width) {
        const float arm = std::fabs(px - 0.5f) * 0.66f;
        return motionBand(std::fabs(py - centerY) - arm, width);
    };
    const auto horizontalChevronBand = [&](float px, float py,
                                           float centerX, float width) {
        const float arm = std::fabs(py - 0.5f) * 0.66f;
        return motionBand(std::fabs(px - centerX) - arm, width);
    };

    switch (pattern) {
    case LedMotionPattern::PrismKaleidoMatrix: { // Horizontal Queue Bounce
        float result = 0.0f;
        for (int i = 0; i < 3; ++i) {
            bool forward = true;
            const float p = smoothBounce(phase + static_cast<float>(i) * 0.215f,
                                         forward);
            const float center = 0.20f + 0.60f * p;
            result = std::max(result, queueUnit(
                x, y - 0.5f, center, forward ? 1.0f : -1.0f));
        }
        return result;
    }
    case LedMotionPattern::MirrorFacetCascade: { // Vertical Queue Bounce
        float result = 0.0f;
        for (int i = 0; i < 3; ++i) {
            bool forward = true;
            const float p = smoothBounce(phase + static_cast<float>(i) * 0.215f,
                                         forward);
            const float center = 0.20f + 0.60f * p;
            result = std::max(result, queueUnit(
                y, x - 0.5f, center, forward ? 1.0f : -1.0f));
        }
        return result;
    }
    case LedMotionPattern::InfiniteMirrorRecursion: { // Mirror Queue Bounce
        float result = 0.0f;
        for (int i = 0; i < 3; ++i) {
            bool forward = true;
            const float p = smoothBounce(phase + static_cast<float>(i) * 0.215f,
                                         forward);
            const float center = 0.10f + 0.40f * p;
            const float direction = forward ? 1.0f : -1.0f;
            result = std::max(result, queueUnit(x, y - 0.5f, center, direction));
            result = std::max(result, queueUnit(1.0f - x, y - 0.5f, center, direction));
        }
        return result;
    }
    case LedMotionPattern::KaleidoMirrorFolding: { // Diagonal Queue Bounce
        float result = 0.0f;
        const float along = (x + y) * 0.5f;
        const float across = (x - y) * 0.5f;
        for (int i = 0; i < 3; ++i) {
            bool forward = true;
            const float p = smoothBounce(phase + static_cast<float>(i) * 0.215f,
                                         forward);
            const float center = 0.20f + 0.60f * p;
            result = std::max(result, queueUnit(
                along, across, center, forward ? 1.0f : -1.0f));
        }
        return result;
    }
    case LedMotionPattern::HolographicTessellation: { // Diagonal Mirror Sequence
        const float chapterValue = phase * 5.0f;
        const int chapter = std::min(4, static_cast<int>(chapterValue));
        const float t = smoothMotion(chapterValue - static_cast<float>(chapter));
        float result = 0.0f;
        if (chapter == 0) {
            result = chevronBand(x, y, 1.14f - 1.28f * t, 0.060f);
        } else if (chapter == 1) {
            result = chevronBand(x, y, -0.14f + 1.28f * t, 0.060f);
        } else if (chapter == 2 || chapter == 3) {
            // Three separate launches with explicit temporal spacing.
            for (int i = 0; i < 3; ++i) {
                const float launch = t * 1.58f - static_cast<float>(i) * 0.29f;
                if (launch < 0.0f || launch > 1.0f) continue;
                const float travel = smoothMotion(launch);
                const float centerY = chapter == 2
                    ? 1.14f - 1.28f * travel
                    : -0.14f + 1.28f * travel;
                result = std::max(result, chevronBand(x, y, centerY, 0.058f));
            }
        } else {
            const float leftCenter = -0.14f + 1.28f * t;
            const float rightCenter = 1.14f - 1.28f * t;
            result = std::max(
                horizontalChevronBand(x, y, leftCenter, 0.060f),
                horizontalChevronBand(x, y, rightCenter, 0.060f));
        }
        return result;
    }
    case LedMotionPattern::GeometricFractalBloom: { // Spermatozoa Formation
        const int laneCount =
            (spermatozoaLaneCount == 3u || spermatozoaLaneCount == 5u ||
             spermatozoaLaneCount == 7u)
            ? static_cast<int>(spermatozoaLaneCount)
            : ((stroboPanelCount == 3u || stroboPanelCount == 5u ||
                stroboPanelCount == 7u)
                ? static_cast<int>(stroboPanelCount)
                : (rows <= 3u ? 3 : (rows <= 5u ? 5 : 7)));
        const int lane = std::max(0, std::min(laneCount - 1,
            static_cast<int>(std::floor(
                y * static_cast<float>(laneCount - 1) + 0.5f))));
        const float laneY = static_cast<float>(lane) /
            static_cast<float>(laneCount - 1);
        const float laneHalfWidth = 0.46f /
            static_cast<float>(laneCount - 1);
        if (std::fabs(y - laneY) > laneHalfWidth) return 0.0f;

        const bool bounceMode = spermatozoaMode ==
            static_cast<uint8_t>(SpermatozoaMotionMode::Bounce);
        const bool outerLane = lane == 0 || lane == laneCount - 1;
        const int motifLength = outerLane ? 17 : 9;
        const float motifWidth = static_cast<float>(motifLength) /
            static_cast<float>(std::max<uint16_t>(1u, columns));
        bool forward = lane == 0 || (!outerLane && (lane & 1) == 0);
        float travel = 0.0f;
        if (bounceMode) {
            const float lanePhase = phase + (outerLane ? 0.0f :
                static_cast<float>(lane - 1) * 0.17f);
            bool phaseForward = true;
            travel = smoothBounce(lanePhase, phaseForward);
            if (outerLane) {
                forward = lane == 0 ? phaseForward : !phaseForward;
            } else {
                forward = ((lane & 1) == 0) ? phaseForward : !phaseForward;
            }
        } else {
            travel = wrap01(phase + (outerLane ? 0.0f :
                static_cast<float>(lane - 1) * 0.13f));
        }

        const float origin = forward
            ? -motifWidth + travel * (1.0f + motifWidth)
            : 1.0f - travel * (1.0f + motifWidth);
        int cell = static_cast<int>(std::floor(
            (forward ? x - origin : origin - x) *
            static_cast<float>(std::max<uint16_t>(1u, columns))));
        if (cell < 0 || cell >= motifLength) return 0.0f;
        if (!forward) cell = motifLength - 1 - cell;

        // Outer motif: °°°°••••°°°°••••■ (17 cells).
        // Inner motif: ••°°■°°•• (9 cells), a complementary counter-flow.
        if (outerLane) {
            static const float glyph[17] = {
                0.58f,0.58f,0.58f,0.58f, 0.88f,0.88f,0.88f,0.88f,
                0.58f,0.58f,0.58f,0.58f, 0.88f,0.88f,0.88f,0.88f,1.0f
            };
            return glyph[cell] * motionBand(y - laneY, laneHalfWidth);
        }
        static const float innerGlyph[9] = {
            0.88f,0.88f,0.58f,0.58f,1.0f,0.58f,0.58f,0.88f,0.88f
        };
        return innerGlyph[cell] * motionBand(y - laneY, laneHalfWidth);
    }
    default:
        break;
    }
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
    const auto smooth01 = [&](float value) {
        value = clamp01(value);
        return value * value * (3.0f - 2.0f * value);
    };
    // Soft-edged moving fronts retain their shape but avoid the hard,
    // pixel-stepped cutoff that made sweeps and bursts look staccato.
    const auto softLine = [&](float distance, float halfWidth, float feather) {
        const float coverage = clamp01(
            (halfWidth + feather - std::fabs(distance)) /
            std::max(0.001f, feather * 2.0f));
        return smooth01(coverage);
    };

    switch (pattern) {
    case LedMotionPattern::LeftToRight: {
        const float d = fract(phase - x);
        const float head = softLine(d - 0.105f, 0.0f, 0.105f);
        const float tail = softLine(d - 0.29f, 0.0f, 0.24f) * 0.42f;
        return std::max(0.025f, std::max(head, tail));
    }
    case LedMotionPattern::RightToLeft: {
        const float d = fract(phase - (1.0f - x));
        const float head = softLine(d - 0.105f, 0.0f, 0.105f);
        const float tail = softLine(d - 0.29f, 0.0f, 0.24f) * 0.42f;
        return std::max(0.025f, std::max(head, tail));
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
    case LedMotionPattern::Flow: {
        // Broad diagonal flow with a gentle cross-current; lower spatial
        // frequency keeps adjacent LEDs and stacked panels visually connected.
        const float travel = x * 0.78f + y * 0.52f;
        const float crossCurrent = std::sin(wavePhase * 0.48f + y * PI2 * 0.62f);
        const float flow = 0.5f + 0.5f * std::sin(
            wavePhase - travel * PI2 * 1.35f + crossCurrent * 0.24f);
        return 0.10f + 0.90f * smooth01(flow);
    }
    case LedMotionPattern::Wave: {
        // A wide traveling crest with a mild vertical bend, not a sharp
        // repeating stripe; the phase remains continuous across the canvas.
        const float travel = x + 0.16f * std::sin(y * PI2);
        return 0.08f + 0.92f * (0.5f + 0.5f *
            std::sin(wavePhase - travel * PI2 * 0.92f));
    }
    case LedMotionPattern::Diagonal: {
        const float d = fract(phase - (x + y) * 0.5f);
        return std::max(0.025f, softLine(d - 0.105f, 0.0f, 0.15f));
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
        const float wave = softLine(radialDistance - front, 0.018f, 0.070f);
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
        const float horizontal = softLine(std::fabs(y - 0.5f) - front, 0.012f, 0.050f);
        const float vertical = softLine(std::fabs(x - 0.5f) - front, 0.012f, 0.050f);
        return 0.025f + 0.975f * std::max(horizontal, vertical);
    }
    case LedMotionPattern::RadialBurst: {
        const float first = softLine(radius - phase, 0.012f, 0.052f);
        const float second = softLine(radius - (phase * 0.72f + 0.22f), 0.012f, 0.052f);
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
    case LedMotionPattern::SegmentedFlutterWave:
    case LedMotionPattern::DoubleSegmentedFlutterWave:
    case LedMotionPattern::TripleSegmentedFlutterWave: {
        // Keep v1's approved shape unchanged. Double / Triple add more
        // serpentine crests across the width without changing the vertical sweep.
        const float flutterCount =
            pattern == LedMotionPattern::DoubleSegmentedFlutterWave ? 2.0f :
            (pattern == LedMotionPattern::TripleSegmentedFlutterWave ? 3.0f : 1.0f);
        // Segmented bus-style flutter. Five-column blocks are retained when
        // resolution permits; smaller matrices use fewer, wider groups so the
        // motion remains a readable moving shape instead of isolated twinkles.
        const float safeColumns = static_cast<float>(std::max<uint16_t>(1u, columns));
        const float safeRows = static_cast<float>(std::max<uint16_t>(1u, rows));
        const uint16_t groupWidth = columns >= 15u
            ? 5u
            : static_cast<uint16_t>(std::max<float>(1.0f,
                std::ceil(safeColumns / 4.0f)));
        const uint16_t groupIndex = static_cast<uint16_t>(column / groupWidth);
        const uint16_t groupCount = static_cast<uint16_t>(
            (columns + groupWidth - 1u) / groupWidth);
        const float groupPosition = static_cast<float>(groupIndex) /
            static_cast<float>(std::max<uint16_t>(1u, groupCount - 1u));
        const float groupPhase = wavePhase - groupPosition * PI2 * flutterCount;

        if (rows <= 1u) {
            // A single row cannot move vertically; preserve a broad segmented
            // traveling pulse rather than pretending it can show a 2-D wave.
            const float pulse = 0.5f + 0.5f * std::sin(
                wavePhase - groupPosition * PI2);
            const float within = static_cast<float>(column % groupWidth) /
                static_cast<float>(groupWidth);
            const float blockEdge = 0.90f + 0.10f *
                std::sin(within * 3.14159265f);
            return (0.28f + 0.72f * pulse) * blockEdge;
        }

        const float amplitude = std::max(0.5f,
            static_cast<float>(rows - 1u) * 0.42f);
        const float centerRow = static_cast<float>(rows - 1u) * 0.5f;
        const float targetRow = centerRow + amplitude * std::sin(groupPhase);
        const float rowDistance = std::fabs(static_cast<float>(row) - targetRow);
        const float rowThickness = rows <= 3u ? 0.72f :
            (rows <= 6u ? 0.88f : 1.05f);
        if (rowDistance > rowThickness)
            return 0.0f;

        const float within = (static_cast<float>(column % groupWidth) + 0.5f) /
            static_cast<float>(groupWidth);
        const float blockEdge = 0.88f + 0.12f *
            std::sin(within * 3.14159265f);
        return clamp01(blockEdge * (1.0f - rowDistance /
            (rowThickness + 0.35f)) * 0.35f + blockEdge * 0.65f);
    }
    case LedMotionPattern::PanelSegmentedFlutterWave:
    case LedMotionPattern::PairedPanelSegmentedFlutterWave:
    case LedMotionPattern::PairedPanelSegmentedFlutterWaveV2:
    case LedMotionPattern::PairedPanelSegmentedFlutterWaveV3:
    case LedMotionPattern::PairedPanelSegmentedFlutterWaveV4: {
        // Panel Flutter uses one serpentine wave per panel. Paired variants
        // mirror their left/right halves; V2/V3 add a deliberate center gap,
        // V3 animates a circular beacon through that gap, and V4 adds two
        // vertically separated wave lanes on each half (four per panel).
        const uint16_t panelCount = std::max<uint16_t>(
            1u, std::min<uint16_t>(7u, stroboPanelCount == 0u ? 1u : stroboPanelCount));
        const uint16_t panelHeight = std::max<uint16_t>(
            1u, stroboPanelRows == 0u ? rows : stroboPanelRows);
        const uint16_t panelGap = stroboPanelGapRows;
        const uint32_t pitch = static_cast<uint32_t>(panelHeight) + panelGap;
        const uint32_t totalHeight = static_cast<uint32_t>(panelCount) * panelHeight +
            static_cast<uint32_t>(panelCount - 1u) * panelGap;
        const float logicalRow = clamp01(y) * static_cast<float>(std::max<uint32_t>(1u, totalHeight));
        const uint16_t panelIndex = std::min<uint16_t>(
            static_cast<uint16_t>(logicalRow / static_cast<float>(std::max<uint32_t>(1u, pitch))),
            static_cast<uint16_t>(panelCount - 1u));
        const float panelLocalRow = logicalRow -
            static_cast<float>(static_cast<uint32_t>(panelIndex) * pitch);
        if (panelLocalRow >= static_cast<float>(panelHeight))
            return 0.0f;

        const float localY = clamp01(panelLocalRow / static_cast<float>(panelHeight));
        const bool paired = pattern != LedMotionPattern::PanelSegmentedFlutterWave;
        const bool centerGap = pattern == LedMotionPattern::PairedPanelSegmentedFlutterWaveV2 ||
            pattern == LedMotionPattern::PairedPanelSegmentedFlutterWaveV3 ||
            pattern == LedMotionPattern::PairedPanelSegmentedFlutterWaveV4;
        const bool quadPair = pattern == LedMotionPattern::PairedPanelSegmentedFlutterWaveV4;
        const float gapHalf = centerGap ? 0.075f : 0.0f;
        if (centerGap && std::fabs(x - 0.5f) < gapHalf) {
            if (pattern != LedMotionPattern::PairedPanelSegmentedFlutterWaveV3)
                return 0.0f;

            // A compact circular LED beacon travels vertically through the
            // empty center channel, crossing panel seams and physical gaps.
            const float beaconY = fract(longClock * 0.20f);
            const float dx = x - 0.5f;
            const float dy = y - beaconY;
            const float radialDistance = std::sqrt(dx * dx + dy * dy);
            const float ringRadius = 0.043f;
            const float ringWidth = std::max(
                0.010f, 1.15f / static_cast<float>(std::max<uint16_t>(1u, columns)));
            const float ring = clamp01(1.0f -
                std::fabs(radialDistance - ringRadius) / ringWidth);
            const float core = clamp01(1.0f - radialDistance /
                std::max(0.012f, ringRadius * 0.48f)) * 0.72f;
            return std::max(ring, core);
        }

        float halfX = x;
        if (paired) {
            if (centerGap) {
                const float halfWidth = 0.5f - gapHalf;
                halfX = x < 0.5f
                    ? clamp01(x / halfWidth)
                    : clamp01((1.0f - x) / halfWidth);
            } else {
                halfX = x < 0.5f ? x * 2.0f : (1.0f - x) * 2.0f;
            }
        }

        const float panelPhase = wavePhase - static_cast<float>(panelIndex) *
            (paired ? 0.24f : 0.16f);
        const float thickness = panelHeight <= 4u ? 0.24f :
            (panelHeight <= 7u ? 0.19f : 0.15f);
        float distance = 1.0f;
        if (quadPair) {
            // Two independent flutter lanes per side: upper and lower.
            // Mirrored halfX keeps all four tracks synchronized and balanced.
            for (uint16_t lane = 0; lane < 2u; ++lane) {
                const float laneCenter = lane == 0u ? 0.28f : 0.72f;
                const float laneAmplitude = 0.18f;
                const float wavePosition = laneCenter + laneAmplitude *
                    std::sin(panelPhase + halfX * PI2);
                distance = std::min(distance, std::fabs(localY - wavePosition));
            }
        } else {
            const float wavePosition = 0.5f + 0.43f *
                std::sin(panelPhase + halfX * PI2);
            distance = std::fabs(localY - wavePosition);
        }
        if (distance > thickness)
            return 0.0f;

        const uint16_t halfColumns = paired
            ? std::max<uint16_t>(1u, columns / 2u) : std::max<uint16_t>(1u, columns);
        const uint16_t groupWidth = halfColumns >= 15u ? 3u :
            static_cast<uint16_t>(std::max<float>(1.0f,
                std::ceil(static_cast<float>(halfColumns) / 5.0f)));
        const uint16_t localColumn = paired
            ? static_cast<uint16_t>(x < 0.5f
                ? std::min<float>(halfColumns - 1u,
                    (centerGap ? x / (0.5f - gapHalf) : x * 2.0f) * halfColumns)
                : std::min<float>(halfColumns - 1u,
                    (centerGap ? (1.0f - x) / (0.5f - gapHalf) : (1.0f - x) * 2.0f) * halfColumns))
            : column;
        const float within = (static_cast<float>(localColumn % groupWidth) + 0.5f) /
            static_cast<float>(groupWidth);
        const float blockEdge = 0.88f + 0.12f * std::sin(within * 3.14159265f);
        return clamp01(blockEdge * (0.45f + 0.55f *
            (1.0f - distance / std::max(0.001f, thickness))));
    }
    case LedMotionPattern::FiveDragonsSequential:
    case LedMotionPattern::FiveDragonsTeleport: {
        // Five paired segmented serpents travel symmetrically on horizontal lanes.
        // Lane count adapts to row resolution to avoid collapsing into twinkles.
        const uint16_t laneCount = std::max<uint16_t>(
            1u, std::min<uint16_t>(5u, std::max<uint16_t>(1u, rows)));
        const uint16_t safeRows = std::max<uint16_t>(1u, rows);
        const uint16_t lane = std::min<uint16_t>(
            static_cast<uint16_t>(y * static_cast<float>(laneCount)),
            static_cast<uint16_t>(laneCount - 1u));
        const float laneCenter =
            (static_cast<float>(lane) + 0.5f) / static_cast<float>(laneCount);
        const float cycle = fract(longClock / 6.0f);
        const bool teleport = pattern == LedMotionPattern::FiveDragonsTeleport;
        const float laneDelay = static_cast<float>(lane) * 0.055f;
        constexpr float INWARD_DURATION = 0.28f;
        const float localIn = cycle - laneDelay;
        float headDistance = 0.0f;
        bool visible = false;
        bool returning = false;

        if (localIn >= 0.0f && localIn <= INWARD_DURATION) {
            headDistance = 0.5f * clamp01(localIn / INWARD_DURATION);
            visible = true;
        } else if (teleport) {
            // After all five pairs have entered, they reappear from center
            // and leave in reverse lane order.
            const float returnStart = 0.57f +
                static_cast<float>(laneCount - 1u - lane) * 0.025f;
            const float localOut = cycle - returnStart;
            constexpr float OUTWARD_DURATION = 0.23f;
            if (localOut >= 0.0f && localOut <= OUTWARD_DURATION) {
                headDistance = 0.5f * clamp01(localOut / OUTWARD_DURATION);
                visible = true;
                returning = true;
            }
        }
        if (!visible)
            return 0.0f;

        // Keep enough body visible behind each head for its serpentine
        // silhouette to read clearly, including the fifth staggered dragon.
        const float tailLength = 0.28f +
            static_cast<float>(laneCount - 1u - lane) * 0.025f;
        const float sideDistance = std::fabs(x - 0.5f);
        const float along = returning ? sideDistance : (0.5f - sideDistance);
        const float segmentStart = std::max(0.0f, headDistance - tailLength);
        const float segmentEnd = headDistance + 1.25f /
            static_cast<float>(std::max<uint16_t>(1u, columns));
        if (along < segmentStart || along > segmentEnd)
            return 0.0f;

        // The five bodies share a bounded lane but visibly undulate along
        // their travel direction. Using "along" mirrors the left and right
        // dragons so their curves remain balanced as they converge/return.
        const float wiggleAmplitude = std::min(
            0.068f, 0.30f / static_cast<float>(laneCount));
        const float snakeCenter = laneCenter + wiggleAmplitude *
            std::sin(along * PI2 * 2.5f + static_cast<float>(lane) * 0.7f +
                (returning ? PI2 * 0.25f : 0.0f));
        const float verticalTolerance = std::max(
            0.72f / static_cast<float>(safeRows), 0.018f);
        const float verticalDistance = std::fabs(y - snakeCenter);
        if (verticalDistance > verticalTolerance)
            return 0.0f;

        const float headError = std::fabs(along - headDistance);
        const float headGlow = headError <
            1.5f / static_cast<float>(std::max<uint16_t>(1u, columns))
                ? 1.0f : 0.0f;
        const float bodyFade = 0.78f + 0.22f *
            clamp01((along - segmentStart) /
                std::max(0.001f, tailLength));
        return std::max(headGlow, bodyFade) *
            (1.0f - 0.18f * verticalDistance / verticalTolerance);
    }
    case LedMotionPattern::MirroredDiagonal:
    case LedMotionPattern::MirrorDiagonalCross:
    case LedMotionPattern::MirrorDiagonalConverge:
    case LedMotionPattern::MirrorDiagonalDiverge:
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
            const float rotation = fract(longClock * 0.28f);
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
                (0.5f + 0.5f * std::sin(longClock * TWO_PI * 0.12f));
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
    case LedMotionPattern::DualCounterRotatingWindmills: {
        // Two matching four-blade rotors occupy the left and right halves.
        // Each full revolution alternates direction; the two rotors remain
        // counter-rotating at every moment. Run this pattern faster than v1.
        constexpr float TWO_PI = 6.28318530717958647692f;
        constexpr float DUAL_SPEED = 1.8f;
        constexpr float REVOLUTIONS_PER_DIRECTION = 12.0f;
        const float rotationClock = longClock * DUAL_SPEED;
        const float directionBlock = std::floor(
            rotationClock / REVOLUTIONS_PER_DIRECTION);
        const float revolutionsInBlock =
            rotationClock - directionBlock * REVOLUTIONS_PER_DIRECTION;
        const float reversal = (static_cast<int>(directionBlock) & 1) == 0
            ? 1.0f : -1.0f;
        // Complete twelve full revolutions in each direction before reversing.
        // The endpoint is an integer multiple of 360 degrees, so the blade
        // orientation remains continuous at every direction change.
        const float rotationPhase =
            revolutionsInBlock * TWO_PI * reversal;

        // Each rotor owns one half of the canvas. Stretch local X by two
        // so both four-blade windmills retain the proportions of Windmill v1.
        const bool leftHalf = x < 0.5f;
        const float centerX = leftHalf ? 0.25f : 0.75f;
        const float localDx = (x - centerX) * 2.0f * aspectScaleX;
        const float localDy = dy;
        const float angle = std::atan2(localDy, localDx);
        const float counterRotation = leftHalf ? 1.0f : -1.0f;
        const float blade = std::cos(
            angle * 4.0f - rotationPhase * counterRotation);
        return blade > 0.15f ? 1.0f : 0.08f;
    }
    case LedMotionPattern::CenterClashDispersion: {
        // Two equal horizontal LED bars travel inward on every matrix row.
        // They meet as a thin vertical center line, disappear completely for
        // a pause, then reappear at the center and travel outward symmetrically.
        // Segment length is resolution-aware so the moving light remains a
        // visible bar (== / short dot train) on both small and large matrices.
        const float cycle = fract(longClock / 6.0f);
        constexpr float INWARD_END = 0.38f;
        constexpr float IMPACT_END = 0.44f;
        constexpr float PAUSE_END = 0.70f;

        if (cycle >= INWARD_END && cycle < IMPACT_END) {
            // The impact is a simple vertical light line (||), not an explosion.
            const float centerTolerance = 0.58f /
                static_cast<float>(std::max<uint16_t>(1u, columns));
            return std::fabs(x - 0.5f) <= centerTolerance ? 1.0f : 0.0f;
        }
        if (cycle >= IMPACT_END && cycle < PAUSE_END)
            return 0.0f;

        const bool movingInward = cycle < INWARD_END;
        const float progress = movingInward
            ? cycle / INWARD_END
            : (cycle - PAUSE_END) / (1.0f - PAUSE_END);

        const uint16_t safeColumns = std::max<uint16_t>(1u, columns);
        const uint16_t segmentPixels = std::max<uint16_t>(1u,
            std::min<uint16_t>(8u, static_cast<uint16_t>(
                std::max<uint16_t>(1u, safeColumns / 7u))));
        const float segmentLength = static_cast<float>(segmentPixels) /
            static_cast<float>(safeColumns);
        const float halfLength = segmentLength * 0.5f;

        // Keep both bars edge-aligned at the start/end and center-aligned at
        // impact/reappearance. Their pixel count and brightness are identical.
        const float edgeCenter = halfLength;
        const float centerCenter = 0.5f - halfLength;
        const float leftCenter = movingInward
            ? edgeCenter + (centerCenter - edgeCenter) * progress
            : centerCenter - (centerCenter - edgeCenter) * progress;
        const float rightCenter = 1.0f - leftCenter;
        const float pixelTolerance = 0.52f /
            static_cast<float>(safeColumns);
        const float leftDistance = std::fabs(x - leftCenter);
        const float rightDistance = std::fabs(x - rightCenter);
        const bool leftBar = leftDistance <= halfLength + pixelTolerance;
        const bool rightBar = rightDistance <= halfLength + pixelTolerance;
        return (leftBar || rightBar) ? 1.0f : 0.0f;
    }
    case LedMotionPattern::RetiredAdvancedMotionSlot:
        return 0.0f;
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
        // One continuous horizontal checkerboard field fills each panel.
        // No split halves, center gap, or deliberately blank side margins.
        const uint16_t safeColumns = std::max<uint16_t>(1u, columns);
        const uint16_t safeRows = std::max<uint16_t>(1u, rows);
        const uint16_t blockColumns = std::max<uint16_t>(
            2u, std::min<uint16_t>(8u, safeColumns / 2u));
        const uint16_t blockRows = std::max<uint16_t>(
            2u, std::min<uint16_t>(6u, safeRows / 2u));
        const uint16_t blockColumn = std::min<uint16_t>(
            blockColumns - 1u, static_cast<uint16_t>(clamp01(x) * blockColumns));
        const uint16_t blockRow = std::min<uint16_t>(
            blockRows - 1u, static_cast<uint16_t>(clamp01(y) * blockRows));
        const uint16_t phaseStep = static_cast<uint16_t>(phase * 4.0f);
        return ((blockColumn + blockRow + phaseStep) % 2u) ? 1.0f : 0.0f;
    }
    case LedMotionPattern::Windmill: {
        // Twelve full clockwise revolutions, then twelve counter-clockwise
        // revolution; repeat continuously without a visible phase jump.
        constexpr float TWO_PI = 6.28318530717958647692f;
        constexpr float REVOLUTIONS_PER_DIRECTION = 12.0f;
        const float directionBlock = std::floor(
            longClock / REVOLUTIONS_PER_DIRECTION);
        const float revolutionsInBlock =
            longClock - directionBlock * REVOLUTIONS_PER_DIRECTION;
        const float direction = (static_cast<int>(directionBlock) & 1) == 0
            ? 1.0f : -1.0f;
        // Twelve complete clockwise revolutions, then twelve counter-clockwise.
        // Each reversal occurs at the same blade orientation (0/4320 degrees).
        const float rotationPhase =
            revolutionsInBlock * TWO_PI * direction;
        const float angle = std::atan2(dy, dx);
        const float blade = std::cos(angle * 4.0f - rotationPhase);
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
    case LedMotionPattern::DotSpiral: {
        // FIREWORKS: each launch gets a fresh event seed, launch lane,
        // altitude, shell geometry and stagger. The event clock is deliberately
        // slower than the base phase so the display does not fall into a short loop.
        const auto hash01 = [](float n) {
            const float v = std::sin(n * 127.1f + 311.7f) * 43758.5453f;
            return v - std::floor(v);
        };
        const float clock = longClock * 0.22f;
        float result = 0.0f;
        for (int burst = 0; burst < 3; ++burst) {
            const float shifted = clock + burst * 0.337f;
            const float eventId = std::floor(shifted);
            const float local = shifted - eventId;
            const float seed = hash01(eventId * 17.13f + burst * 31.7f);
            const float seed2 = hash01(eventId * 9.71f + burst * 13.9f);
            const float cx = 0.10f + seed * 0.80f;
            const float burstY = 0.24f + seed2 * 0.30f;
            if (local < 0.43f) {
                const float launchT = local / 0.43f;
                const float eased = launchT * launchT * (3.0f - 2.0f * launchT);
                const float rocketY = 0.96f - (0.96f - burstY) * eased;
                const float px = (x - cx) * static_cast<float>(std::max<uint16_t>(1u, columns));
                const float py = (y - rocketY) * static_cast<float>(std::max<uint16_t>(1u, rows));
                const float head = clamp01(1.0f - std::sqrt(px * px + py * py) / 1.2f);
                const float envelope = std::sin(3.14159265f * launchT);
                const float tailY = rocketY + 0.045f;
                const float ty = (y - tailY) * static_cast<float>(std::max<uint16_t>(1u, rows));
                const float tail = clamp01(1.0f - std::sqrt(px * px + ty * ty) / 2.8f);
                result = std::max(result, std::max(head, tail * 0.52f) * envelope);
            } else {
                const float burstT = (local - 0.43f) / 0.57f;
                const float bx = (x - cx) * aspectScaleX;
                const float by = (y - burstY) * aspectScaleY;
                const float r = std::sqrt(bx * bx + by * by) * radialNormalization;
                const float angle = std::atan2(by, bx);
                const float rotation = seed * 6.2831853f + longClock * (0.025f + seed2 * 0.018f);
                const float rays = std::pow(clamp01(0.5f + 0.5f *
                    std::cos(angle * (8.0f + std::floor(seed2 * 5.0f)) - rotation)), 4.0f);
                const float front = 0.025f + burstT * (0.48f + seed2 * 0.16f);
                const float envelope = std::pow(std::max(0.0f,
                    std::sin(3.14159265f * burstT)), 0.82f);
                const float shell = clamp01(1.0f - std::fabs(r - front) * 23.0f);
                const float spokes = clamp01(1.0f -
                    std::fabs(r - front * (0.34f + 0.66f * rays)) * 29.0f);
                const float embers = clamp01(1.0f - std::fabs(r - front * 0.76f) * 36.0f) * rays;
                result = std::max(result, envelope *
                    std::max(shell * (0.28f + 0.72f * rays), spokes * 0.78f + embers * 0.26f));
            }
        }
        return result;
    }
    case LedMotionPattern::TwinDotVortex: {
        // LIGHTNING STORM V2: top-down growing discharges. Each strike has
        // a deterministic per-event seed, a jagged trunk, recursively branching
        // lower filaments, and several uneven return flashes. longClock is
        // deliberately unwrapped so consecutive strikes do not repeat a
        // visibly identical short loop.
        const auto hash01 = [](float n) {
            const float v = std::sin(n * 127.1f + 311.7f) * 43758.5453f;
            return v - std::floor(v);
        };
        const auto smooth01 = [](float t) {
            t = std::max(0.0f, std::min(1.0f, t));
            return t * t * (3.0f - 2.0f * t);
        };
        const auto triangle = [](float v) {
            const float f = v - std::floor(v);
            return 1.0f - std::fabs(2.0f * f - 1.0f);
        };
        const float eventClock = longClock / 1.37f;
        const float eventBase = std::floor(eventClock);
        const float eventPhase = eventClock - eventBase;
        const float cols = static_cast<float>(std::max<uint16_t>(1u, columns));
        const float rowsF = static_cast<float>(std::max<uint16_t>(1u, rows));
        const float lineWidth = 1.45f / cols;
        float total = 0.0f;

        // Two overlapping strikes provide activity while the previous
        // discharge is fading; each gets its own spatially unrelated seed.
        for (int strike = 0; strike < 2; ++strike) {
            const float shiftedClock = eventClock + strike * 0.47f;
            const float eventId = std::floor(shiftedClock);
            const float age = shiftedClock - eventId;
            const float seed = hash01(eventId * 3.17f + strike * 19.31f);
            const float seed2 = hash01(eventId * 7.73f + strike * 5.91f);
            const float startX = 0.12f + seed * 0.76f;
            const float travel = smooth01(age / 0.78f);
            const float frontY = 0.025f + 0.975f * travel;
            const float fadeIn = smooth01(age / 0.055f);
            const float fadeOut = 1.0f - smooth01((age - 0.78f) / 0.22f);

            // Irregular, fast return strokes. Not a sinusoidal global blink:
            // each event has its own flash timings and unequal brightness.
            const float flash1 = std::pow(triangle((age - 0.12f) * 5.8f), 7.0f);
            const float flash2 = std::pow(triangle((age - (0.39f + seed * 0.07f)) * 8.5f), 9.0f);
            const float flash3 = std::pow(triangle((age - (0.61f + seed2 * 0.045f)) * 12.0f), 11.0f);
            const float flash = std::max(0.16f,
                std::max(flash1, std::max(flash2 * 0.82f, flash3 * 0.68f)));

            const auto trunkAt = [&](float yy) {
                const float coarse = triangle(yy * (8.0f + seed * 5.0f) + seed * 4.0f) - 0.5f;
                const float fine = triangle(yy * (23.0f + seed2 * 13.0f) + seed2 * 7.0f) - 0.5f;
                const float drift = 0.055f * std::sin(yy * 5.2f + seed * 6.2831853f);
                return std::max(0.025f, std::min(0.975f,
                    startX + coarse * 0.17f + fine * 0.055f + drift));
            };

            // Main discharge grows from the top edge down to its moving tip.
            if (y <= frontY) {
                const float trunkX = trunkAt(y);
                const float distance = std::fabs(x - trunkX);
                const float trunk = std::max(0.0f, 1.0f - distance / lineWidth);
                const float halo = std::max(0.0f, 1.0f - distance / (lineWidth * 3.2f));
                total = std::max(total, (trunk + halo * 0.20f) *
                    fadeIn * fadeOut * flash * 0.98f);
            }

            // Eight major branches sprout at different points on the trunk.
            // Each branch itself grows down and outward, then emits two
            // smaller filaments: a visible lightning mesh rather than a
            // permanently painted set of parallel zig-zag lines.
            for (int branch = 0; branch < 8; ++branch) {
                const float branchSeed = hash01(eventId * 13.1f + branch * 9.7f + strike * 31.0f);
                const float branchSeed2 = hash01(eventId * 4.9f + branch * 17.3f + strike * 7.0f);
                const float y0 = 0.075f + branch * 0.105f + branchSeed * 0.035f;
                const float length = 0.13f + branchSeed2 * 0.26f;
                const float y1 = std::min(0.995f, y0 + length);
                if (y <= y0 || y > y1 || y > frontY)
                    continue;
                const float branchProgress = (y - y0) / std::max(0.001f, y1 - y0);
                const float direction = ((branch + strike) & 1) ? -1.0f : 1.0f;
                const float originX = trunkAt(y0);
                const float branchX = originX + direction *
                    (0.035f + 0.16f * branchProgress) +
                    (triangle(branchProgress * (3.0f + branchSeed * 3.0f) + branchSeed) - 0.5f) * 0.045f;
                const float branchDistance = std::fabs(x - branchX);
                const float branchLine = std::max(0.0f, 1.0f - branchDistance / (lineWidth * 0.82f));
                const float branchHalo = std::max(0.0f, 1.0f - branchDistance / (lineWidth * 2.4f));
                const float branchFade = smooth01(branchProgress * 8.0f) *
                    (1.0f - smooth01((branchProgress - 0.88f) / 0.12f));
                float branchValue = (branchLine + branchHalo * 0.12f) *
                    branchFade * fadeIn * fadeOut * flash * 0.88f;
                total = std::max(total, branchValue);

                // Fine twigs peel away from each large branch. Their birth
                // is delayed along the branch so the mesh visibly propagates.
                for (int twig = 0; twig < 2; ++twig) {
                    const float twigStart = 0.28f + 0.34f * twig + branchSeed2 * 0.12f;
                    if (branchProgress <= twigStart)
                        continue;
                    const float twigProgress = (branchProgress - twigStart) /
                        std::max(0.05f, 1.0f - twigStart);
                    const float twigDirection = (twig == 0 ? -1.0f : 1.0f) * direction;
                    const float twigX = branchX + twigDirection *
                        (0.018f + 0.085f * twigProgress) +
                        0.012f * std::sin(twigProgress * 9.0f + branchSeed * 6.2831853f);
                    const float twigDistance = std::fabs(x - twigX);
                    const float twigLine = std::max(0.0f, 1.0f - twigDistance / (lineWidth * 0.66f));
                    const float twigFade = smooth01(twigProgress * 5.0f) *
                        (1.0f - smooth01((twigProgress - 0.92f) / 0.08f));
                    total = std::max(total, twigLine * twigFade *
                        fadeIn * fadeOut * flash * 0.72f);
                }
            }

            // A brief tip corona travels with the growing front, making the
            // active end of the discharge easy to distinguish.
            if (std::fabs(y - frontY) < 0.035f && age < 0.80f) {
                const float tipX = trunkAt(frontY);
                const float tipD = std::sqrt(
                    (x - tipX) * (x - tipX) * cols * cols +
                    (y - frontY) * (y - frontY) * rowsF * rowsF);
                const float corona = std::max(0.0f, 1.0f - tipD / 2.2f);
                total = std::max(total, corona * fadeIn * flash);
            }
        }
        return std::max(0.0f, std::min(1.0f, total));
    }
    case LedMotionPattern::DoubleCoreDotVortex: {
        // SPARK FOUNTAIN: ballistic particles are re-seeded at every launch.
        // Their lifetimes and trajectories vary, so the fountain never resets
        // as one synchronized group.
        const auto hash01 = [](float n) {
            const float v = std::sin(n * 91.7f + 157.3f) * 24634.6345f;
            return v - std::floor(v);
        };
        float result = 0.0f;
        for (int spark = 0; spark < 24; ++spark) {
            const float id = static_cast<float>(spark);
            const float rate = 0.72f + hash01(id * 3.7f) * 0.62f;
            const float clock = longClock * 0.17f * rate + id * 0.071f;
            const float eventId = std::floor(clock);
            const float t = clock - eventId;
            const float seed = hash01(eventId * 13.7f + id * 7.1f);
            const float seed2 = hash01(eventId * 5.3f + id * 17.9f);
            const float velocity = -0.58f + seed * 1.16f;
            const float px = 0.5f + velocity * t * (0.62f + seed2 * 0.28f);
            const float py = 0.94f - (0.88f + seed2 * 0.36f) * t +
                (0.70f + seed * 0.42f) * t * t;
            const float ddx = (x - px) * static_cast<float>(std::max<uint16_t>(1u, columns));
            const float ddy = (y - py) * static_cast<float>(std::max<uint16_t>(1u, rows));
            const float distance = std::sqrt(ddx * ddx + ddy * ddy);
            const float envelope = std::pow(std::max(0.0f,
                std::sin(3.14159265f * t)), 0.78f);
            const float head = clamp01(1.0f - distance / (0.85f + seed2 * 0.65f));
            const float tailY = py + 0.025f + seed * 0.025f;
            const float ty = (y - tailY) * static_cast<float>(std::max<uint16_t>(1u, rows));
            const float tail = clamp01(1.0f - std::sqrt(ddx * ddx + ty * ty) /
                (1.7f + seed * 1.0f));
            result = std::max(result, std::max(head, tail * 0.50f) * envelope);
        }
        const float stemPulse = 0.5f + 0.5f *
            std::sin(longClock * 0.31f + std::sin(longClock * 0.071f) * 2.0f);
        const float stem = clamp01(1.0f - std::fabs(x - 0.5f) *
            static_cast<float>(std::max<uint16_t>(1u, columns)) * 1.6f) *
            clamp01((y - 0.68f) * 8.0f);
        return std::max(result, stem * (0.22f + 0.78f * stemPulse) * 0.52f);
    }
    case LedMotionPattern::TwinStreamSerpentine: {
        // PRISM SHATTER: irregularly timed expanding shards with event-specific
        // facet counts and rotation. The geometry dissolves before the next
        // event rather than restarting as a rigid repeating ring.
        const auto hash01 = [](float n) {
            const float v = std::sin(n * 73.9f + 219.1f) * 19341.173f;
            return v - std::floor(v);
        };
        const float clock = longClock * 0.16f;
        float result = 0.0f;
        for (int shard = 0; shard < 3; ++shard) {
            const float shifted = clock + shard * 0.29f;
            const float eventId = std::floor(shifted);
            const float t = shifted - eventId;
            const float seed = hash01(eventId * 11.3f + shard * 17.1f);
            const float seed2 = hash01(eventId * 5.7f + shard * 23.9f);
            const float rotation = longClock * (0.045f + seed2 * 0.035f) +
                seed * 6.2831853f;
            const float sectors = 7.0f + std::floor(seed2 * 5.0f);
            const float sector = 6.2831853f / sectors;
            float localAngle = std::fmod(std::atan2(dy, dx) - rotation, sector);
            if (localAngle < 0.0f)
                localAngle += sector;
            localAngle = std::min(localAngle, sector - localAngle);
            const float facet = std::pow(clamp01(1.0f - localAngle * (5.5f + seed * 3.0f)), 1.25f);
            const float expansion = t * t * (3.0f - 2.0f * t);
            const float front = 0.035f + expansion * (0.58f + seed * 0.16f);
            const float envelope = std::pow(std::max(0.0f,
                std::sin(3.14159265f * t)), 0.72f);
            const float edge = clamp01(1.0f - std::fabs(radius - front) * (16.0f + seed2 * 8.0f));
            const float innerRadius = front * (0.42f + seed2 * 0.22f);
            const float inner = clamp01(1.0f - std::fabs(radius - innerRadius) * 24.0f) *
                (1.0f - facet * 0.38f);
            const float glint = clamp01(1.0f -
                std::fabs(radius - front * (0.55f + 0.30f * facet)) * 32.0f);
            result = std::max(result, envelope *
                std::max(edge * (0.22f + 0.78f * facet),
                    std::max(inner * 0.58f, glint * facet * 0.78f)));
        }
        return result;
    }
    case LedMotionPattern::QuadStreamSerpentine: {
        // PULSE RINGS: staggered wavefronts with event-specific centers,
        // thickness and travel speed. Their overlap masks the cycle boundary.
        const auto hash01 = [](float n) {
            const float v = std::sin(n * 61.7f + 127.1f) * 28411.937f;
            return v - std::floor(v);
        };
        const float clock = longClock * 0.17f;
        float result = 0.0f;
        for (int ring = 0; ring < 3; ++ring) {
            const float shifted = clock + ring * 0.3333333f;
            const float eventId = std::floor(shifted);
            const float progress = shifted - eventId;
            const float seed = hash01(eventId * 19.1f + ring * 7.3f);
            const float seed2 = hash01(eventId * 3.9f + ring * 13.7f);
            const float cx = 0.5f + (seed - 0.5f) * 0.12f;
            const float cy = 0.5f + (seed2 - 0.5f) * 0.12f;
            const float localDx = (x - cx) * aspectScaleX;
            const float localDy = (y - cy) * aspectScaleY;
            const float localRadius = std::sqrt(localDx * localDx + localDy * localDy) * radialNormalization;
            const float eased = progress * progress * (3.0f - 2.0f * progress);
            const float front = 0.025f + eased * (0.66f + seed * 0.17f);
            const float thickness = 1.7f + seed2 * 1.5f;
            const float pixelScale = static_cast<float>(
                std::max<uint16_t>(8u, std::min(columns, rows)));
            const float pulse = clamp01(1.0f - std::fabs(localRadius - front) *
                pixelScale / thickness);
            const float envelope = std::pow(std::max(0.0f,
                std::sin(3.14159265f * progress)), 0.62f);
            const float breathe = 0.82f + 0.18f *
                std::sin(longClock * (0.21f + seed * 0.06f) + seed2 * 6.2831853f);
            result = std::max(result, pulse * envelope * breathe);
        }
        return result;
    }
    case LedMotionPattern::TwinStreamCurvedPull: {
        // AURORA CURTAIN: layered veils use several incommensurate time
        // scales, slow lateral drift and travelling brightness packets. This
        // avoids the obvious short sine loop of the previous version.
        const float slow = longClock * 0.083f;
        const float medium = longClock * 0.137f;
        const float fast = longClock * 0.219f;
        float result = 0.0f;
        for (int veil = 0; veil < 7; ++veil) {
            const float id = static_cast<float>(veil);
            const float base = 0.055f + id * 0.148f;
            const float sway = 0.070f * std::sin(y * 5.7f + slow * (0.82f + id * 0.035f) + id * 1.13f) +
                0.034f * std::sin(y * 12.8f - medium * (0.71f + id * 0.021f) + id * 0.73f) +
                0.016f * std::sin(y * 21.0f + fast * 0.39f + id * 2.1f);
            const float center = base + sway;
            const float width = 0.014f + 0.030f *
                (0.5f + 0.5f * std::sin(y * 7.4f + medium * 0.66f + id * 1.7f));
            const float curtain = std::exp(-std::fabs(x - center) / width);
            const float packetA = 0.5f + 0.5f * std::sin(x * 17.0f - slow * 1.9f + y * 3.2f + id);
            const float packetB = 0.5f + 0.5f * std::sin(x * 8.0f + medium * 1.3f - y * 4.7f + id * 0.61f);
            const float verticalFade = 0.24f + 0.76f *
                std::sin(3.14159265f * clamp01(y));
            const float shimmer = 0.30f + 0.48f * packetA + 0.22f * packetB;
            result = std::max(result, curtain * shimmer * verticalFade);
        }
        return result;
    }
    case LedMotionPattern::QuadStreamCurvedPull: {
        // PLASMA ARC: multiple filaments bend and exchange energy. The
        // travelling packets have different non-synchronized speeds, so the
        // arc changes shape continuously instead of sliding as one rigid wave.
        const float slow = longClock * 0.091f;
        const float medium = longClock * 0.163f;
        const float fast = longClock * 0.271f;
        const float travelA = x * 7.2f - slow * 1.8f;
        const float travelB = x * 10.7f + medium * 1.23f;
        const float spine = 0.50f +
            0.17f * std::sin(travelA + 0.24f * std::sin(x * 3.1f + medium)) +
            0.064f * std::sin(x * 16.0f + fast * 0.72f);
        const float branchA = spine + 0.13f * std::sin(x * 10.5f + medium * 1.17f + 0.7f);
        const float branchB = spine - 0.12f * std::sin(x * 13.2f - slow * 1.31f + 1.4f);
        const float branchC = spine + 0.060f * std::sin(x * 22.0f - fast * 1.12f);
        const float rowScale = static_cast<float>(std::max<uint16_t>(1u, rows));
        const float mainArc = clamp01(1.0f - std::fabs(y - spine) * rowScale * 1.45f);
        const float branches = std::max(
            clamp01(1.0f - std::fabs(y - branchA) * rowScale * 2.0f),
            std::max(clamp01(1.0f - std::fabs(y - branchB) * rowScale * 2.0f),
                     clamp01(1.0f - std::fabs(y - branchC) * rowScale * 2.8f) * 0.72f));
        const float packetA = 0.5f + 0.5f * std::sin(x * 18.0f - slow * 3.2f);
        const float packetB = 0.5f + 0.5f * std::sin(x * 12.0f + medium * 2.4f + 0.8f);
        const float travelingFlash = 0.28f + 0.47f * std::pow(packetA, 2.0f) +
            0.25f * std::pow(packetB, 3.0f);
        const float sideGlow = 0.16f * std::exp(-std::fabs(y - spine) * rowScale * 0.45f);
        const float arc = std::max(mainArc, branches * 0.84f);
        return clamp01(arc * travelingFlash + sideGlow);
    }

    case LedMotionPattern::PinballRicochet: {
        // A busy pinball field: ten independent balls ricochet on smooth,
        // deterministic paths. Short sampled tails make their movement legible
        // without allocating particles or storing per-frame state.
        const auto hash01 = [](float v) {
            const float q = std::sin(v * 127.1f + 311.7f) * 43758.5453f;
            return q - std::floor(q);
        };
        const auto triangle = [](float v) {
            const float f = v - std::floor(v);
            return f < 0.5f ? f * 2.0f : 2.0f - f * 2.0f;
        };
        const float sx = static_cast<float>(std::max<uint16_t>(1u, columns));
        const float sy = static_cast<float>(std::max<uint16_t>(1u, rows));
        float result = 0.0f;
        for (int ball = 0; ball < 10; ++ball) {
            const float id = static_cast<float>(ball);
            const float seed = hash01(id + 1.0f);
            const float speed = 0.52f + hash01(id + 13.0f) * 0.46f;
            const float vx = (0.23f + hash01(id + 27.0f) * 0.24f) *
                ((ball & 1) ? -1.0f : 1.0f);
            const float vy = (0.19f + hash01(id + 41.0f) * 0.27f) *
                ((ball & 2) ? -1.0f : 1.0f);
            const float t = longClock * speed + seed * 3.7f;
            const auto ballX = [&](float at) {
                return 0.07f + 0.86f * triangle(
                    at * vx + seed * 0.71f +
                    0.045f * std::sin(at * 0.31f + id));
            };
            const auto ballY = [&](float at) {
                return 0.08f + 0.84f * triangle(
                    at * vy + seed * 1.37f +
                    0.052f * std::sin(at * 0.27f + id * 1.9f));
            };
            const float px = ballX(t);
            const float py = ballY(t);
            const float dx = (x - px) * sx;
            const float dy = (y - py) * sy;
            // Larger luminous core: the ball should read as a bright,
            // rounded LED cluster rather than a single tiny pixel.
            const float headRadius = 1.35f + seed * 0.42f;
            const float headDistance = std::sqrt(dx * dx + dy * dy);
            const float head = smooth01(clamp01(
                (headRadius - headDistance + 0.42f) / 0.84f));
            float trail = 0.0f;
            for (int sample = 1; sample <= 4; ++sample) {
                const float age = static_cast<float>(sample) * 0.042f;
                const float tx = ballX(t - age);
                const float ty = ballY(t - age);
                const float ddx = (x - tx) * sx;
                const float ddy = (y - ty) * sy;
                const float fade = 1.0f - static_cast<float>(sample) * 0.19f;
                trail = std::max(trail, smooth01(clamp01(
                    (2.05f - std::sqrt(ddx * ddx + ddy * ddy)) / 1.45f)) * fade);
            }
            result = std::max(result, std::max(head, trail * 0.72f));
        }
        return result;
    }

    case LedMotionPattern::KineticFan: {
        // A full 360-degree rotor plus a 12-segment shutter. Each segment is
        // spaced exactly 30 degrees apart and opens/closes in a smooth domino
        // sequence. The rotor angle is continuous across the phase wrap;
        // shutter geometry is driven by periodic sine/cosine, never a reset.
        const float px = (x - 0.5f) * aspectScaleX;
        const float py = (y - 0.5f) * aspectScaleY;
        const float angle = std::atan2(py, px);
        const float radiusLocal = std::sqrt(px * px + py * py);
        const float rotorAngle = wavePhase;
        const float reverseRotor = -wavePhase + 0.41f;
        float primary = 0.0f;
        float secondary = 0.0f;

        // Twelve moving shutter blades: one blade follows the previous blade
        // by 30 degrees. Their length and angular opening change in sequence,
        // so the geometry itself unfolds like a mechanical window shutter.
        for (int blade = 0; blade < 12; ++blade) {
            const float bladeOffset = static_cast<float>(blade) * (PI2 / 12.0f);
            const float bladePhase = wavePhase + bladeOffset;
            const float shutter = 0.5f - 0.5f * std::cos(bladePhase);
            const float bladeAngle = rotorAngle + bladeOffset;
            const float delta = std::fabs(std::atan2(
                std::sin(angle - bladeAngle), std::cos(angle - bladeAngle)));

            const float halfWidth = 0.075f + 0.105f * shutter;
            const float angularCoverage = smooth01(clamp01(
                (halfWidth + 0.025f - delta) / 0.05f));
            const float innerEdge = 0.075f + 0.065f * (1.0f - shutter);
            const float outerEdge = 0.27f + 0.43f * shutter;
            const float innerCoverage = smooth01(clamp01(
                (radiusLocal - innerEdge + 0.035f) / 0.07f));
            const float outerCoverage = smooth01(clamp01(
                (outerEdge - radiusLocal + 0.035f) / 0.07f));
            const float bladeBody = angularCoverage *
                innerCoverage * outerCoverage;

            // A moving tip highlight makes the changing blade length legible
            // on low-resolution LED matrices without relying on color motion.
            const float tip = smooth01(clamp01(
                (0.055f - std::fabs(radiusLocal - outerEdge)) / 0.055f));
            primary = std::max(primary,
                bladeBody * (0.62f + 0.24f * shutter) + tip * angularCoverage * 0.18f);
        }

        // A second counter-rotating rotor supplies a distinct, faster inner
        // mechanism. Its six blades also change reach, rather than remaining
        // a fixed texture beneath the main fan.
        for (int blade = 0; blade < 6; ++blade) {
            const float offset = static_cast<float>(blade) * (PI2 / 6.0f);
            const float bladeAngle = reverseRotor + offset;
            const float delta = std::fabs(std::atan2(
                std::sin(angle - bladeAngle), std::cos(angle - bladeAngle)));
            const float shutter = 0.5f - 0.5f *
                std::cos(-wavePhase + offset);
            const float reach = 0.18f + 0.28f * shutter;
            const float halfWidth = 0.045f + 0.035f * shutter;
            const float angularCoverage = smooth01(clamp01(
                (halfWidth + 0.025f - delta) / 0.05f));
            const float radialCoverage = smooth01(clamp01(
                (reach - radiusLocal + 0.035f) / 0.07f)) *
                smooth01(clamp01((radiusLocal - 0.075f + 0.035f) / 0.07f));
            secondary = std::max(secondary, angularCoverage * radialCoverage);
        }

        // Rotating guide rings and the central hub anchor the moving blades.
        const float ringRotation = 0.5f + 0.5f * std::sin(wavePhase);
        const float ringA = clamp01(1.0f -
            std::fabs(radiusLocal - (0.48f + 0.055f * ringRotation)) * 23.0f);
        const float ringB = clamp01(1.0f -
            std::fabs(radiusLocal - (0.68f + 0.035f *
                std::sin(wavePhase * 0.5f + 1.2f))) * 27.0f);
        const float hub = clamp01(1.0f - radiusLocal * 13.0f);
        return clamp01(std::max(hub, std::max(primary,
            std::max(secondary * 0.78f,
                std::max(ringA * 0.46f, ringB * 0.30f)))));
    }

    case LedMotionPattern::MechanicalIris: {
        // Layered camera-iris blades open and close with eased motion.
        // A second, counter-rotating iris and two guide rings prevent the
        // effect from reading as a single static polygon.
        const float px = (x - 0.5f) * aspectScaleX;
        const float py = (y - 0.5f) * aspectScaleY;
        const float angle = std::atan2(py, px);
        const float r = std::sqrt(px * px + py * py);
        const float open = 0.5f - 0.5f * std::cos(wavePhase);
        const float aperture = 0.075f + 0.56f * open;
        const float rotation = wavePhase;
        float blades = 0.0f;
        float innerBlades = 0.0f;
        for (int blade = 0; blade < 8; ++blade) {
            const float a = rotation + blade * (PI2 / 8.0f);
            const float delta = std::fabs(std::atan2(
                std::sin(angle - a), std::cos(angle - a)));
            const float edge = clamp01(1.0f -
                delta * std::max(r, 0.045f) * 31.0f);
            const float bladeReach = aperture *
                (0.88f + 0.12f * std::sin(wavePhase + blade * 0.73f));
            const float body = clamp01(1.0f -
                std::fabs(r - bladeReach * 0.58f) * 9.0f);
            blades = std::max(blades, edge *
                std::max(body * 0.78f, clamp01(1.0f - r / bladeReach) * 0.42f));
            const float innerA = -rotation * 0.8f + blade * (PI2 / 8.0f) + 0.19f;
            const float innerDelta = std::fabs(std::atan2(
                std::sin(angle - innerA), std::cos(angle - innerA)));
            innerBlades = std::max(innerBlades, clamp01(1.0f -
                innerDelta * std::max(r, 0.04f) * 25.0f) *
                clamp01(1.0f - std::fabs(r - aperture * 0.43f) * 12.0f));
        }
        const float apertureEdge = smooth01(clamp01(
            1.0f - std::fabs(r - aperture) * 23.0f));
        const float outerRing = smooth01(clamp01(
            1.0f - std::fabs(r - 0.70f) * 21.0f));
        const float hub = clamp01(1.0f - r * 15.0f);
        return clamp01(std::max(hub * (0.52f + 0.48f * (1.0f - open)),
            std::max(apertureEdge, std::max(blades,
                std::max(innerBlades * 0.72f, outerRing * 0.28f)))));
    }

    case LedMotionPattern::HolographicDimension: {
        // Four holographic spaces morph into one another: a concentric tunnel,
        // a rotating cube, a hexagonal portal and a perspective grid. The
        // cross-fade is continuous, with no hard scene cut at phase boundaries.
        const float px = (x - 0.5f) * aspectScaleX;
        const float py = (y - 0.5f) * aspectScaleY;
        const float r = std::sqrt(px * px + py * py);
        const float angle = std::atan2(py, px);
        const float stagePosition = phase * 4.0f;
        const int stage = static_cast<int>(std::floor(stagePosition)) & 3;
        const float local = stagePosition - std::floor(stagePosition);
        const float blend = local * local * (3.0f - 2.0f * local);
        const float rotatedX = px * std::cos(wavePhase) -
            py * std::sin(wavePhase);
        const float rotatedY = px * std::sin(wavePhase) +
            py * std::cos(wavePhase);
        const float cubeRadius = std::max(std::fabs(rotatedX), std::fabs(rotatedY));
        const float hexRadius = r * (1.0f + 0.16f *
            std::cos(6.0f * angle + wavePhase));
        const float tunnel = std::max(
            clamp01(1.0f - std::fabs(fract(r * 7.0f - phase) - 0.5f) * 12.0f),
            clamp01(1.0f - std::fabs(r - (0.14f + 0.48f *
                (0.5f + 0.5f * std::sin(wavePhase * 0.5f)))) * 22.0f));
        const float cubeTarget = 0.16f + 0.43f *
            (0.5f + 0.5f * std::sin(wavePhase * 0.5f));
        const float cube = std::max(
            clamp01(1.0f - std::fabs(cubeRadius - cubeTarget) * 28.0f),
            clamp01(1.0f - std::fabs(std::fabs(rotatedX) - 0.34f) * 24.0f) * 0.48f);
        const float hexTarget = 0.18f + 0.42f *
            (0.5f + 0.5f * std::sin(wavePhase * 0.5f + 1.0f));
        const float portal = std::max(
            clamp01(1.0f - std::fabs(hexRadius - hexTarget) * 30.0f),
            clamp01(1.0f - std::fabs(std::sin(angle * 3.0f + wavePhase)) * 22.0f) *
                clamp01(1.0f - r / 0.72f) * 0.38f);
        const float perspective = std::max(
            clamp01(1.0f - std::fabs(rotatedX) * 2.2f) *
                clamp01(1.0f - std::fabs(rotatedY) * 2.0f) * 0.28f,
            clamp01(1.0f - std::fabs(fract((angle / PI2 + 0.5f) * 12.0f) - 0.5f) * 12.0f) *
                clamp01(r * 1.7f) * 0.62f);
        const float forms[4] = {tunnel, cube, portal, perspective};
        const float a = forms[stage];
        const float b = forms[(stage + 1) & 3];
        const float centerPulse = clamp01(1.0f - r * 8.0f) *
            (0.28f + 0.12f * std::sin(wavePhase));
        return clamp01(std::max(centerPulse, a * (1.0f - blend) + b * blend));
    }

    case LedMotionPattern::HolographicKaleidoscope: {
        // A continuously rotating kaleidoscopic hologram. Four distinct
        // mirrored constructions crossfade in sequence; the actual radial
        // facets, petals and polygon edges move, rather than merely recoloring.
        const float px = (x - 0.5f) * aspectScaleX;
        const float py = (y - 0.5f) * aspectScaleY;
        const float radius = std::sqrt(px * px + py * py);
        const float angle = std::atan2(py, px);
        const float rotation = wavePhase;
        const float stagePosition = phase * 4.0f;
        const int stage = static_cast<int>(std::floor(stagePosition)) & 3;
        const float local = stagePosition - std::floor(stagePosition);
        const float blend = local * local * (3.0f - 2.0f * local);

        const auto hologramForm = [&](int form) {
            const float sectors[4] = {8.0f, 6.0f, 10.0f, 12.0f};
            const float count = sectors[form & 3];
            const float wedge = PI2 / count;
            float folded = std::fmod(angle - rotation + PI2, wedge);
            if (folded < 0.0f) folded += wedge;
            folded = std::min(folded, wedge - folded);
            const float mirrorAngle = folded * count;
            const float petal = std::cos(mirrorAngle);
            const float facet = std::cos(mirrorAngle * 2.0f);
            const float radialPulse = 0.035f * std::sin(wavePhase * 2.0f - radius * 17.0f);
            const float petalRadius = 0.30f + 0.105f * petal +
                0.035f * std::cos(wavePhase - radius * 11.0f);
            const float crystalRadius = 0.49f + 0.075f * facet + radialPulse;
            const float innerRadius = 0.17f + 0.045f * std::sin(wavePhase + mirrorAngle);
            const float petalEdge = smooth01(clamp01(
                1.0f - std::fabs(radius - petalRadius) * 24.0f));
            const float crystalEdge = smooth01(clamp01(
                1.0f - std::fabs(radius - crystalRadius) * 21.0f));
            const float innerEdge = smooth01(clamp01(
                1.0f - std::fabs(radius - innerRadius) * 27.0f));
            const float facetLines = clamp01(
                1.0f - std::fabs(std::sin(mirrorAngle * 0.5f)) * 30.0f) *
                clamp01(1.0f - radius / 0.72f);
            const float movingShards = clamp01(
                1.0f - std::fabs(radius -
                    (0.22f + 0.20f * (0.5f + 0.5f * std::sin(
                        wavePhase * 2.0f + mirrorAngle * 1.5f)))) * 19.0f);
            return clamp01(std::max(
                petalEdge,
                std::max(crystalEdge * 0.78f,
                    std::max(innerEdge * 0.62f,
                        std::max(facetLines * 0.42f, movingShards * 0.55f)))));
        };

        const float current = hologramForm(stage);
        const float next = hologramForm((stage + 1) & 3);
        const float center = clamp01(1.0f - radius * 18.0f) *
            (0.48f + 0.20f * std::sin(wavePhase * 2.0f));
        const float hologram = current * (1.0f - blend) + next * blend;
        return clamp01(std::max(center, hologram));
    }

    case LedMotionPattern::MeteorGalaxy: {
        // A slow rotating galaxy with multiple curved meteor passes. Each
        // meteor fades at both ends of its flight, so event rollover never
        // produces a visible teleport or a short repetitive loop.
        const auto hash01 = [](float v) {
            const float q = std::sin(v * 83.3f + 191.7f) * 31821.271f;
            return q - std::floor(q);
        };
        const float px = (x - 0.5f) * aspectScaleX;
        const float py = (y - 0.5f) * aspectScaleY;
        const float r = std::sqrt(px * px + py * py);
        const float angle = std::atan2(py, px);
        const float galaxyAngle = angle - wavePhase;
        const float armA = smooth01(clamp01(1.0f -
            std::fabs(std::sin(galaxyAngle * 2.0f + r * 15.0f)) * 12.0f)) *
            clamp01(r * 2.4f) * clamp01(1.0f - r * 1.25f);
        const float armB = smooth01(clamp01(1.0f -
            std::fabs(std::sin(galaxyAngle * 2.0f + r * 15.0f + 1.4f)) * 12.0f)) *
            clamp01(r * 2.4f) * clamp01(1.0f - r * 1.25f);
        const float orbitRing = clamp01(1.0f -
            std::fabs(r - (0.28f + 0.07f * std::sin(wavePhase))) * 25.0f);
        float meteors = 0.0f;
        const float cols = static_cast<float>(std::max<uint16_t>(1u, columns));
        const float rowsF = static_cast<float>(std::max<uint16_t>(1u, rows));
        for (int meteor = 0; meteor < 7; ++meteor) {
            const float id = static_cast<float>(meteor);
            const float seed = hash01(id + 1.0f);
            const float seed2 = hash01(id + 17.0f);
            const float eventClock = longClock * (0.42f + seed * 0.12f) +
                id * 0.173f;
            const float cycleAge = eventClock - std::floor(eventClock);
            // Reflect the flight phase at both ends: the meteor reverses
            // along its path instead of teleporting to its launch point.
            const float age = cycleAge < 0.5f
                ? cycleAge * 2.0f : (1.0f - cycleAge) * 2.0f;
            const float edgeFade = std::min(age, 1.0f - age);
            const float envelope = smooth01(clamp01(edgeFade / 0.13f));
            const float startX = 0.06f + seed * 0.88f;
            const float endX = 0.06f + seed2 * 0.88f;
            const float easedAge = age * age * (3.0f - 2.0f * age);
            const float headX = startX + (endX - startX) * easedAge +
                0.10f * std::sin(easedAge * 3.14159265f + seed * PI2);
            const float headY = -0.06f + easedAge * 1.12f;
            const float dx = (x - headX) * cols;
            const float dy = (y - headY) * rowsF;
            const float head = clamp01(1.0f -
                std::sqrt(dx * dx + dy * dy) / (0.72f + seed2 * 0.34f));
            float tail = 0.0f;
            for (int sample = 1; sample <= 3; ++sample) {
                const float pastAge = std::max(0.0f,
                    age - static_cast<float>(sample) * 0.026f);
                const float pastEasedAge = pastAge * pastAge *
                    (3.0f - 2.0f * pastAge);
                const float tx = startX + (endX - startX) * pastEasedAge +
                    0.10f * std::sin(pastEasedAge * 3.14159265f + seed * PI2);
                const float ty = -0.06f + pastEasedAge * 1.12f;
                const float ddx = (x - tx) * cols;
                const float ddy = (y - ty) * rowsF;
                tail = std::max(tail, clamp01(1.0f -
                    std::sqrt(ddx * ddx + ddy * ddy) / 2.4f) *
                    (1.0f - static_cast<float>(sample) * 0.20f));
            }
            meteors = std::max(meteors,
                std::max(head, tail * 0.72f) * envelope);
        }
        const float starTwinkle = 0.10f *
            (0.5f + 0.5f * std::sin(wavePhase * 1.7f + x * 31.0f + y * 19.0f));
        return clamp01(std::max(meteors, std::max(armA * 0.48f,
            std::max(armB * 0.40f, orbitRing * 0.30f))) + starTwinkle);
    }

    case LedMotionPattern::DragonOrbitFlutter: {
        // Side dragons make one uninterrupted vertical pass. The head and
        // complete tail leave the canvas before the next-cycle re-entry.
        // No triangular bounce and no wrapped tail across the cycle boundary.
        constexpr float TAU = 6.28318530717958647692f;
        constexpr int TAIL_SAMPLES = 32;
        constexpr float SIDE_TAIL_TIME = 0.18f;
        constexpr float CENTER_TAIL_TIME = 0.42f;
        constexpr float SIDE_OVERSCAN = 1.20f;
        const float localColumns = static_cast<float>(
            std::max<uint16_t>(1u, columns / 3u));
        const float rowScale = static_cast<float>(
            std::max<uint16_t>(1u, rows));
        const float bodyWidth = 1.48f;
        const float headWidth = 2.18f;
        const float tailFadePower = 0.88f;
        const auto fract01 = [](float value) {
            return value - std::floor(value);
        };

        if (x < (1.0f / 3.0f) || x >= (2.0f / 3.0f)) {
            const bool leftSide = x < (1.0f / 3.0f);
            const float localX = leftSide
                ? x * 3.0f : (x - (2.0f / 3.0f)) * 3.0f;
            constexpr float SIDE_SPEED = 0.72f;
            float result = 0.0f;

            // Two independent dragons occupy each side column. The second
            // dragon travels in the opposite vertical direction and is
            // phase-staggered so both heads remain visually separated.
            // Use elapsedCycles (not wrapped phase) to keep the slower travel
            // continuous across animation-frame boundaries.
            for (int dragon = 0; dragon < 2; ++dragon) {
                const bool reverseDirection = dragon == 1;
                const float direction = leftSide ? 1.0f : -1.0f;
                const float sideSign = reverseDirection ? -direction : direction;
                const float sidePhase = (leftSide ? 0.0f : 0.85f) +
                    (reverseDirection ? 1.15f : 0.0f);
                const float dragonClock =
                    elapsedCycles * patternRate * SIDE_SPEED +
                    panelPhaseOffset + (reverseDirection ? 0.12f : 0.0f);
                const float dragonCycle = std::floor(dragonClock);
                const float progress = fract01(dragonClock);

                const auto sideHeadY = [&](float travelProgress) {
                    const float travel = std::max(
                        0.0f, std::min(1.0f, travelProgress));
                    const float yDown = -SIDE_OVERSCAN +
                        travel * (1.0f + 2.0f * SIDE_OVERSCAN);
                    const float primaryY = leftSide ? yDown : 1.0f - yDown;
                    return reverseDirection ? 1.0f - primaryY : primaryY;
                };
                const auto sideHeadX = [&](float travelProgress) {
                    const float travelY = sideHeadY(travelProgress);
                    return 0.5f + sideSign * 0.19f *
                        std::sin(travelY * TAU * 2.15f +
                                 longClock * 0.10f + sidePhase);
                };

                const float headX = sideHeadX(progress);
                const float headY = sideHeadY(progress);
                const float headDx = (localX - headX) * localColumns;
                const float headDy = (y - headY) * rowScale;
                const float headDistance = std::sqrt(
                    headDx * headDx + headDy * headDy);
                result = std::max(result,
                    clamp01(1.0f - headDistance / headWidth));

                for (int sample = 1; sample <= TAIL_SAMPLES; ++sample) {
                    const float age = SIDE_TAIL_TIME *
                        static_cast<float>(sample) /
                        static_cast<float>(TAIL_SAMPLES);
                    const float pastClock = dragonClock - age;
                    // Do not wrap the previous trail onto a new entry edge.
                    if (std::floor(pastClock) != dragonCycle)
                        continue;
                    const float pastProgress = fract01(pastClock);
                    const float bodyX = sideHeadX(pastProgress);
                    const float bodyY = sideHeadY(pastProgress);
                    const float dx = (localX - bodyX) * localColumns;
                    const float dy = (y - bodyY) * rowScale;
                    const float distance = std::sqrt(dx * dx + dy * dy);
                    const float fade = std::pow(
                        clamp01(1.0f - age / SIDE_TAIL_TIME), tailFadePower);
                    result = std::max(result,
                        clamp01(1.0f - distance / bodyWidth) * fade);
                }
            }
            return result;
        }

        // Center dragons retain their distinct counter-rotating orbits.
        const float localX = (x - (1.0f / 3.0f)) * 3.0f;
        const float dxPixelScale = localColumns;
        const float dyPixelScale = rowScale;
        const float portalX = 0.5f;
        const float portalY = 0.5f;
        float result = 0.0f;
        for (int dragon = 0; dragon < 2; ++dragon) {
            const float sign = dragon == 0 ? 1.0f : -1.0f;
            const float startAngle = dragon == 0
                ? -1.57079632679f : 1.57079632679f;
            const float dragonPhase = dragon == 0 ? 0.0f : 0.72f;
            const float orbitRadius = dragon == 0 ? 0.295f : 0.425f;
            const auto orbitPoint = [&](float progress,
                                        float& outX, float& outY) {
                const float q = fract01(progress);
                const float angle = startAngle + sign * TAU * q;
                const float radialFlutter = 0.018f *
                    std::sin(q * TAU * 2.25f +
                             longClock * 0.10f + dragonPhase);
                const float radius = orbitRadius + radialFlutter;
                outX = portalX + std::cos(angle) * radius;
                outY = portalY + std::sin(angle) * radius;
            };
            float headX = 0.0f, headY = 0.0f;
            orbitPoint(phase, headX, headY);
            const float hdx = (localX - headX) * dxPixelScale;
            const float hdy = (y - headY) * dyPixelScale;
            const float headDistance = std::sqrt(hdx * hdx + hdy * hdy);
            result = std::max(result,
                clamp01(1.0f - headDistance / headWidth));
            for (int sample = 1; sample <= TAIL_SAMPLES; ++sample) {
                const float age = CENTER_TAIL_TIME *
                    static_cast<float>(sample) /
                    static_cast<float>(TAIL_SAMPLES);
                const float pastProgress = fract01(phase - age);
                float bodyX = 0.0f, bodyY = 0.0f;
                orbitPoint(pastProgress, bodyX, bodyY);
                const float dx = (localX - bodyX) * dxPixelScale;
                const float dy = (y - bodyY) * dyPixelScale;
                const float distance = std::sqrt(dx * dx + dy * dy);
                const float fade = std::pow(
                    clamp01(1.0f - age / CENTER_TAIL_TIME), tailFadePower);
                result = std::max(result,
                    clamp01(1.0f - distance / bodyWidth) * fade);
            }
        }
        return result;
    }
    case LedMotionPattern::BlackHole: {
        // PIXEL CONFETTI: falling particles have independent event lifetimes,
        // speeds and lanes. Every respawn receives a new deterministic seed.
        const auto hash01 = [](float n) {
            const float v = std::sin(n * 83.3f + 191.7f) * 31821.271f;
            return v - std::floor(v);
        };
        float result = 0.0f;
        for (int piece = 0; piece < 24; ++piece) {
            const float id = static_cast<float>(piece);
            const float rate = 0.72f + hash01(id * 4.17f) * 0.72f;
            const float clock = longClock * 0.15f * rate + id * 0.113f;
            const float eventId = std::floor(clock);
            const float fall = clock - eventId;
            const float seed = hash01(eventId * 11.7f + id * 3.1f);
            const float seed2 = hash01(eventId * 7.9f + id * 19.3f);
            const float laneX = 0.035f + seed * 0.93f;
            const float sway = 0.018f * std::sin(fall * 6.2831853f * (1.0f + seed2) + seed * 9.0f) +
                0.012f * std::sin(longClock * 0.17f + id * 2.3f);
            const float px = laneX + sway;
            const float py = fall;
            const float ddx = (x - px) * static_cast<float>(std::max<uint16_t>(1u, columns));
            const float ddy = (y - py) * static_cast<float>(std::max<uint16_t>(1u, rows));
            const float distance = std::sqrt(ddx * ddx + ddy * ddy);
            const float envelope = std::pow(std::max(0.0f,
                std::sin(3.14159265f * fall)), 0.72f);
            const float head = clamp01(1.0f - distance / (0.72f + seed2 * 0.48f));
            const float tailY = py - (0.035f + seed * 0.035f);
            const float ty = (y - tailY) * static_cast<float>(std::max<uint16_t>(1u, rows));
            const float tail = clamp01(1.0f - std::sqrt(ddx * ddx + ty * ty) /
                (1.6f + seed2 * 1.2f)) * (0.34f + seed * 0.18f);
            result = std::max(result, std::max(head, tail) * envelope);
        }
        return result;
    }
    case LedMotionPattern::SinglePanelFlutterWave:
    case LedMotionPattern::PairPanelFlutterWave: {
        // Per-panel replacement patterns. The legacy Shared Canvas flutter
        // family below is intentionally left unchanged.
        const bool paired = pattern == LedMotionPattern::PairPanelFlutterWave;
        const float halfX = paired
            ? (x < 0.5f ? x * 2.0f : (1.0f - x) * 2.0f)
            : x;
        const float wavePosition = 0.5f + 0.43f *
            std::sin(wavePhase + halfX * PI2);
        const float thickness = rows <= 4u ? 0.24f : (rows <= 7u ? 0.19f : 0.15f);
        const float distance = std::fabs(y - wavePosition);
        if (distance > thickness)
            return 0.0f;
        const uint16_t halfColumns = paired
            ? std::max<uint16_t>(1u, columns / 2u)
            : std::max<uint16_t>(1u, columns);
        const uint16_t groupWidth = halfColumns >= 15u ? 3u :
            static_cast<uint16_t>(std::max<float>(1.0f,
                std::ceil(static_cast<float>(halfColumns) / 5.0f)));
        const uint16_t localColumn = paired
            ? static_cast<uint16_t>(x < 0.5f
                ? std::min<float>(halfColumns - 1u, x * 2.0f * halfColumns)
                : std::min<float>(halfColumns - 1u, (1.0f - x) * 2.0f * halfColumns))
            : column;
        const float within = (static_cast<float>(localColumn % groupWidth) + 0.5f) /
            static_cast<float>(groupWidth);
        const float blockEdge = 0.88f + 0.12f *
            std::sin(within * 3.14159265f);
        return clamp01(blockEdge * (0.45f + 0.55f *
            (1.0f - distance / std::max(0.001f, thickness))));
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


    case LedMotionPattern::HolographicTessellation: {
        // A deforming triangular/hexagonal cell network. Cell size, vertex
        // offsets and shared boundaries evolve continuously, so the mesh
        // visibly splits, merges and reconnects rather than scrolling as a
        // static mosaic.
        const float tau = PI2;
        const float t = phase;
        const float angle = std::atan2(dy, dx);
        const float r = std::min(1.0f, radius);

        // Slow topology morph: alternate between broad hex cells and
        // subdivided triangular facets without a hard phase reset.
        const float topology = 0.5f + 0.5f *
            std::sin(tau * (t * 0.73f));
        const float cellScale = 3.2f + 1.35f * topology;
        const float warpA = 0.115f * std::sin(
            tau * (t * 0.73f + dy * 0.62f));
        const float warpB = 0.105f * std::cos(
            tau * (t * 0.73f + dx * 0.58f));
        const float gx = (dx + warpA) * cellScale;
        const float gy = (dy + warpB) * cellScale;
        const float row = std::floor(gy * 1.7320508f);
        const float stagger = fract(row * 0.5f) * 0.5f;
        const float cx = gx + stagger;
        const float cy = gy * 1.7320508f;
        const float fx = fract(cx);
        const float fy = fract(cy);
        const float localX = std::min(fx, 1.0f - fx);
        const float localY = std::min(fy, 1.0f - fy);

        // Moving vertices shear the cells; the diagonal term changes
        // connectivity from hexagonal faces into paired triangular faces.
        const float vertexWave = std::sin(
            tau * (t * 0.73f + row * 0.19f + cx * 0.11f));
        const float shear = (0.12f + 0.18f * topology) * vertexWave;
        const float edgeVertical = 1.0f - smooth01(
            std::fabs(localX - shear * (fy - 0.5f)) / 0.042f);
        const float edgeHorizontal = 1.0f - smooth01(
            std::fabs(localY + shear * (fx - 0.5f)) / 0.042f);
        const float diagonalCoord = fract(fx + fy * (0.72f + 0.22f * topology) +
            0.18f * vertexWave);
        const float diagonalEdge = 1.0f - smooth01(
            std::min(std::fabs(diagonalCoord),
                std::fabs(diagonalCoord - 0.5f)) / 0.038f);
        const float cellEdges = std::max(edgeVertical,
            std::max(edgeHorizontal, diagonalEdge * (0.48f + 0.42f * topology)));

        // Directional: a continuous diagonal wave traverses the cell field.
        const float directionalPhase = fract(
            (dx * 0.43f + dy * 0.57f) * 0.42f - t * 0.73f);
        const float directional = 1.0f - smooth01(
            std::fabs(directionalPhase - 0.5f) / 0.17f);

        // Flow: vertex displacement and boundary energy travel through
        // neighboring cells with no frame-sized discontinuity.
        const float flow = 0.5f + 0.5f * std::sin(
            tau * (gx * 0.31f + gy * 0.27f - t * 0.73f));
        const float vertexPulse = 1.0f - smooth01(
            std::fabs(fract(t * 0.73f + row * 0.13f) - 0.5f) / 0.22f);

        // Burst: individual cells subdivide into three moving triangular
        // facets, then reconnect as the pulse travels across the mesh.
        const float burstPhase = fract(t * 0.73f +
            std::floor(gx + gy) * 0.137f);
        const float burstPulse = 0.5f + 0.5f *
            std::cos(tau * burstPhase);
        const float splitLine = 1.0f - smooth01(
            std::fabs(fract(fx * 1.5f + fy * 1.5f +
                burstPulse * 0.22f) - 0.5f) / 0.055f);
        const float burst = splitLine * burstPulse;

        // Spread: each cell's facets fan outward from a moving center and
        // redistribute into six angular neighborhoods.
        const float spreadPhase = fract(t * 0.73f + angle / tau);
        const float spreadRadius = 0.14f + 0.78f * spreadPhase;
        const float radialFront = 1.0f - smooth01(
            std::fabs(r - spreadRadius) / 0.13f);
        const float sector = angle * 6.0f / tau;
        const float sectorLocal = std::fabs(fract(sector) - 0.5f);
        const float sectorSpread = 1.0f - smooth01(
            std::fabs(sectorLocal - (0.12f + 0.22f * spreadPhase)) / 0.08f);
        const float spread = std::max(radialFront * (0.42f + 0.58f * topology),
                                      sectorSpread * 0.62f);

        // Cell junctions brighten as vertices split/merge; the cell interior
        // remains present so the pattern never drops to a blank interval.
        const float junction = 1.0f - smooth01(
            std::sqrt(localX * localX + localY * localY) / 0.13f);
        const float geometry = std::max(
            cellEdges * (0.48f + 0.30f * flow),
            std::max(directional * 0.40f,
            std::max(burst * 0.76f, spread * 0.60f)));
        return clamp01(0.035f + geometry * 0.70f +
            vertexPulse * junction * 0.12f + flow * 0.08f);
    }

    case LedMotionPattern::GeometricFractalBloom: {
        // A bounded three-generation branching lattice. Branch directions,
        // lengths and junctions deform continuously; no recursive allocation
        // or unbounded particle growth is used.
        const float tau = PI2;
        const float t = phase;
        const float angle = std::atan2(dy, dx);
        const float r = std::min(1.0f, radius);

        // Continuous bloom envelope: the branch network expands and contracts
        // over a long cycle while its root remains visibly connected.
        const float bloom = 0.5f + 0.5f *
            std::sin(tau * (t * 0.62f - 0.12f));
        const float branchReach = 0.48f + 0.46f * bloom;
        const float rootPulse = 0.5f + 0.5f *
            std::cos(tau * (t * 0.62f + 0.18f));

        // Three generations are evaluated analytically. Each generation
        // doubles branch density and changes its branching angle slightly.
        float branchGeometry = 0.0f;
        float junctionGeometry = 0.0f;
        float directionalGeometry = 0.0f;
        for (int generation = 0; generation < 3; ++generation) {
            const float gen = static_cast<float>(generation);
            const float count = 3.0f * (1.0f + gen);
            const float generationPhase = t * 0.62f - gen * 0.117f;
            const float bend = 0.16f * std::sin(
                tau * (generationPhase + r * (0.42f + gen * 0.13f)));
            const float branchAngle = angle + bend +
                0.10f * std::sin(tau * (t * 0.62f + gen * 0.21f));
            const float branchCoord = fract(
                branchAngle / tau * count + 0.5f);
            const float branchDistance = std::min(
                branchCoord, 1.0f - branchCoord);
            const float branchWidth = 0.026f / (1.0f + gen * 0.48f);
            const float branchLine = 1.0f - smooth01(
                branchDistance / branchWidth);

            // Each generation occupies a different radial interval. The
            // moving endpoint makes branches grow from parent junctions.
            const float startRadius = 0.08f + gen * 0.205f;
            const float endRadius = std::min(
                branchReach, startRadius + 0.30f + 0.08f * bloom);
            const float radialWindow = smooth01(
                (r - startRadius + 0.035f) / 0.075f) *
                (1.0f - smooth01(
                    (r - endRadius + 0.025f) / 0.075f));
            const float growthFront = 1.0f - smooth01(
                (r - (startRadius + (endRadius - startRadius) *
                    (0.52f + 0.48f * bloom))) / 0.12f);
            const float generationWeight = 1.0f - gen * 0.19f;
            branchGeometry = std::max(branchGeometry,
                branchLine * radialWindow * generationWeight);
            directionalGeometry = std::max(directionalGeometry,
                branchLine * growthFront * generationWeight);

            // Junctions are placed where daughter branches emerge, not as
            // detached dots; their radii shrink with each generation.
            const float junctionRadius = startRadius + 0.035f;
            const float junction = 1.0f - smooth01(
                std::fabs(r - junctionRadius) /
                    (0.055f / (1.0f + gen * 0.25f)));
            junctionGeometry = std::max(junctionGeometry,
                junction * (0.58f + 0.42f * rootPulse));
        }

        // Directional: a growth front advances from root to outer branches.
        const float growthPhase = fract(t * 0.62f);
        const float growthFront = 0.08f + 0.84f * growthPhase;
        const float directional = 1.0f - smooth01(
            std::fabs(r - growthFront) / 0.105f);

        // Flow: branch curvature travels along the network; the geometry
        // bends smoothly rather than rotating as one rigid object.
        const float flow = 0.5f + 0.5f * std::sin(
            tau * (r * 1.7f - t * 0.62f +
                std::sin(angle * 3.0f) * 0.12f));
        const float flowingBranches = branchGeometry *
            (0.58f + 0.42f * flow);

        // Burst: parent branches split into paired daughter directions.
        // The opening angle changes continuously and the parent remains
        // connected at the branching junction.
        const float splitPulse = 0.5f + 0.5f *
            std::sin(tau * (t * 0.62f + 0.23f));
        const float splitAngle = 0.12f + 0.30f * splitPulse;
        const float daughterA = 1.0f - smooth01(
            std::fabs(fract(angle / tau * 6.0f +
                splitAngle / tau) - 0.5f) / 0.10f);
        const float daughterB = 1.0f - smooth01(
            std::fabs(fract(angle / tau * 6.0f -
                splitAngle / tau) - 0.5f) / 0.10f);
        const float burst = std::max(daughterA, daughterB) *
            (0.22f + 0.78f * splitPulse) *
            (1.0f - smooth01(std::fabs(r - (0.34f + 0.38f *
                splitPulse)) / 0.16f));

        // Spread: branch families fan into alternating angular sectors,
        // while their tips travel outward on a continuous radial front.
        const float sectorPhase = fract(t * 0.62f + angle / tau);
        const float fanCoord = fract(angle / tau * 6.0f +
            0.16f * std::sin(tau * (t * 0.62f + r)));
        const float fanEdge = 1.0f - smooth01(
            std::min(fanCoord, 1.0f - fanCoord) / 0.075f);
        const float spreadFront = 0.12f + 0.80f * sectorPhase;
        const float spreadRadial = 1.0f - smooth01(
            std::fabs(r - spreadFront) / 0.12f);
        const float spread = std::max(
            fanEdge * (0.38f + 0.62f * bloom),
            spreadRadial * (0.34f + 0.66f * fanEdge));

        const float root = 1.0f - smooth01(r / 0.14f);
        const float geometry = std::max(
            flowingBranches,
            std::max(directional * 0.52f,
            std::max(burst * 0.72f, spread * 0.58f)));
        return clamp01(0.035f + geometry * 0.70f +
            junctionGeometry * 0.12f + root * 0.22f +
            directionalGeometry * 0.10f);
    }

    case LedMotionPattern::KaleidoMirrorFolding: {
        // Six mirrored origami panels. Each panel has a moving hinge and
        // independently changing fold angle; vertices and crease boundaries
        // are evaluated as geometry, not as a rotating color texture.
        const float tau = PI2;
        const float t = phase;
        const float angle = std::atan2(dy, dx);
        const float r = std::min(1.0f, radius);
        const float sectorAngle = tau / 6.0f;
        const float sectorCoord = (angle + tau) / sectorAngle;
        const float sectorIndex = std::floor(sectorCoord);
        const float local = fract(sectorCoord);
        const float mirrored = local < 0.5f
            ? local * 2.0f : (1.0f - local) * 2.0f;
        const float sectorDelay = fract(sectorIndex * 0.173f);
        const float foldPhase = fract(t * 1.1f - sectorDelay * 0.36f);

        // The hinge travels through each panel. The changing fold angle
        // displaces the panel's radial profile and bends its polygon edges.
        const float hingePosition = 0.18f + 0.64f *
            (0.5f + 0.5f * std::sin(tau * foldPhase));
        const float foldAngle = 0.5f + 0.5f *
            std::cos(tau * (foldPhase + mirrored * 0.24f));
        const float foldDepth = 0.20f + 0.80f * foldAngle;
        const float hingeDistance = std::fabs(mirrored - hingePosition);
        const float hingeLine = 1.0f - smooth01(hingeDistance / 0.055f);
        const float foldedX = mirrored +
            (mirrored - hingePosition) * (0.22f + 0.28f * foldAngle);
        const float foldedRadius = r * (1.0f +
            (foldedX - mirrored) * 0.72f +
            0.075f * std::sin(tau * (foldPhase + mirrored * 0.5f)));

        // Triangular facet planes meet at the moving crease. Their edges
        // shift continuously as the panel folds and unfolds.
        const float facetCoord = fract(
            foldedRadius * 2.65f + foldedX * 2.2f -
            foldPhase * 1.45f);
        const float facetEdge = std::min(
            std::fabs(facetCoord),
            std::min(std::fabs(facetCoord - 0.5f),
                     std::fabs(facetCoord - 1.0f)));
        const float facets = 1.0f - smooth01(facetEdge / 0.072f);
        const float diagonalCrease = 1.0f - smooth01(
            std::fabs(fract(foldedX * 2.0f + foldedRadius * 1.3f) - 0.5f) /
            0.055f);
        const float panelBoundary = 1.0f - smooth01(
            std::min(mirrored, 1.0f - mirrored) / 0.045f);

        // Directional: the fold front moves panel-to-panel with a phase lag.
        const float directionalPhase = fract(
            sectorIndex / 6.0f - t * 1.1f + sectorDelay * 0.2f);
        const float directional = 1.0f - smooth01(
            std::fabs(directionalPhase - 0.5f) / 0.16f);

        // Flow: crease highlights glide along the moving folded plane.
        const float flow = 0.5f + 0.5f * std::sin(
            tau * (foldedRadius * 1.8f - t * 1.1f +
                foldedX * 0.65f + foldAngle * 0.18f));

        // Burst: the fold opens into paired triangular wings, then closes
        // smoothly before the next panel takes over.
        const float opening = smooth01(
            (std::sin(tau * foldPhase) - 0.05f) / 0.72f);
        const float wingPosition = 0.10f + 0.72f * opening;
        const float wingA = 1.0f - smooth01(
            std::fabs(mirrored - wingPosition) / 0.075f);
        const float wingB = 1.0f - smooth01(
            std::fabs(mirrored - (1.0f - wingPosition)) / 0.075f);
        const float burst = std::max(wingA, wingB) *
            opening * (0.42f + 0.58f * foldDepth);

        // Spread unfolds the facets from the hinge toward the panel edges,
        // distributing the pattern across all six mirrored sectors.
        const float spreadFront = fract(t * 1.1f + sectorDelay * 0.29f);
        const float spreadPosition = spreadFront;
        const float spreadBand = 1.0f - smooth01(
            std::fabs(mirrored - spreadPosition) / 0.11f);
        const float radialSpread = 1.0f - smooth01(
            std::fabs(r - (0.16f + 0.78f * spreadFront)) / 0.12f);
        const float spread = std::max(
            spreadBand * (0.38f + 0.62f * foldDepth),
            radialSpread * (0.32f + 0.68f * std::fabs(
                std::cos(sectorCoord * 0.5f * tau))));

        const float geometry = std::max(
            facets * (0.48f + 0.28f * flow),
            std::max(directional * 0.46f,
            std::max(burst * 0.84f, spread * 0.58f)));
        return clamp01(0.025f + geometry * 0.77f +
            hingeLine * 0.16f + diagonalCrease * 0.10f +
            panelBoundary * 0.06f);
    }
    case LedMotionPattern::InfiniteMirrorRecursion: {
        // Three nested geometric mirror chambers. Each depth layer changes
        // its own polygon boundaries and radial spacing; no global zoom or
        // static texture rotation is used.
        const float tau = PI2;
        const float t = phase;
        const float angle = std::atan2(dy, dx);
        const float r = std::min(1.0f, radius);
        float nestedGeometry = 0.0f;
        float directionalGeometry = 0.0f;
        float burstGeometry = 0.0f;
        float spreadGeometry = 0.0f;
        float mirrorSeams = 0.0f;

        for (int layer = 0; layer < 3; ++layer) {
            const float depth = static_cast<float>(layer);
            const float layerScale = 1.0f + depth * 0.72f;
            const float layerPhase = fract(t * 1.20f - depth * 0.115f);
            const float layerAngle = angle * (1.0f + depth * 0.18f) +
                0.075f * std::sin(tau * (layerPhase + depth * 0.09f));
            const float polygonCount = 5.0f + depth * 2.0f;
            const float polygonSector = tau / polygonCount;
            float foldedAngle = layerAngle -
                std::floor((layerAngle + polygonSector * 0.5f) /
                    polygonSector) * polygonSector;
            const float mirrorCoord = std::fabs(foldedAngle) /
                (polygonSector * 0.5f);

            // Recursive boundaries deform independently at each apparent depth.
            const float boundaryWarp = 0.10f * std::sin(
                tau * (layerPhase * 1.4f + mirrorCoord * 0.5f + depth * 0.13f));
            const float localRadius = r * layerScale +
                boundaryWarp * (0.35f + r);
            const float radialCell = fract(
                localRadius * (2.1f + depth * 0.72f) -
                layerPhase * (1.35f + depth * 0.12f));
            const float radialEdge = std::min(
                std::fabs(radialCell),
                std::fabs(radialCell - 0.5f));
            const float radialFacet = 1.0f - smooth01(radialEdge / 0.075f);

            const float angularCell = fract(
                mirrorCoord * (1.0f + depth * 0.35f) +
                boundaryWarp * 1.8f - layerPhase * 0.72f);
            const float angularEdge = std::min(
                std::fabs(angularCell),
                std::fabs(angularCell - 0.5f));
            const float angularFacet = 1.0f - smooth01(angularEdge / 0.065f);
            const float layerShape = std::max(
                radialFacet * (0.48f + 0.24f * angularFacet),
                angularFacet * (0.42f + 0.28f * radialFacet));
            nestedGeometry = std::max(nestedGeometry,
                layerShape * (1.0f - depth * 0.13f));

            // Directional traversal moves from the outer chamber inward,
            // with a controlled phase offset between recursive layers.
            const float sweepCoord = r * (1.55f + depth * 0.38f) +
                mirrorCoord * 0.24f;
            const float sweepPhase = fract(
                sweepCoord - t * 1.20f + depth * 0.115f);
            const float sweep = 1.0f - smooth01(
                std::fabs(sweepPhase - 0.48f) / 0.16f);
            directionalGeometry = std::max(directionalGeometry,
                sweep * (1.0f - depth * 0.17f));

            // Structural burst separates a nested chamber into mirrored
            // polygon wedges, then reconnects before the next recursion pass.
            const float burstPulse = smooth01(
                (std::sin(tau * layerPhase) - 0.20f) / 0.62f);
            const float wedgeSplit = 1.0f - smooth01(
                std::fabs(mirrorCoord -
                    (0.20f + 0.62f * burstPulse)) / 0.085f);
            const float radialSplit = 1.0f - smooth01(
                std::fabs(radialCell -
                    (0.18f + 0.30f * burstPulse)) / 0.095f);
            burstGeometry = std::max(burstGeometry,
                wedgeSplit * radialSplit * burstPulse *
                (1.0f - depth * 0.12f));

            // Spread redistributes each recursive layer to a different
            // radial band and angular sector, rather than merely scaling it.
            const float spreadPhase = fract(
                t * 1.20f + depth * 0.21f + mirrorCoord * 0.16f);
            const float spreadRadius = 0.12f + 0.80f * spreadPhase;
            const float spreadBand = 1.0f - smooth01(
                std::fabs(r - spreadRadius) / 0.105f);
            const float sectorDistribution = 0.35f + 0.65f *
                std::fabs(std::cos(
                    (mirrorCoord + depth * 0.17f) * polygonCount * 0.5f));
            spreadGeometry = std::max(spreadGeometry,
                spreadBand * sectorDistribution * (1.0f - depth * 0.14f));

            const float seam = 1.0f - smooth01(
                std::fabs(foldedAngle) / 0.035f);
            mirrorSeams = std::max(mirrorSeams,
                seam * (1.0f - depth * 0.18f));
        }

        const float flow = 0.5f + 0.5f * std::sin(
            tau * (r * 2.6f - t * 1.2f +
                std::sin(angle * 5.0f + tau * t) * 0.08f));
        const float combined = std::max(
            nestedGeometry * (0.52f + 0.26f * flow),
            std::max(directionalGeometry * 0.46f,
            std::max(burstGeometry * 0.86f, spreadGeometry * 0.56f)));
        return clamp01(0.025f + combined * 0.78f + mirrorSeams * 0.12f);
    }
    case LedMotionPattern::MirrorFacetCascade: {
        // Eight mirrored sectors carry a geometric transformation cascade.
        // Each sector has its own delayed facet state, while all boundaries
        // remain phase-continuous across the loop.
        const float tau = PI2;
        const float t = phase;
        const float angle = std::atan2(dy, dx);
        const float r = std::min(1.0f, radius);
        const float sectorAngle = tau / 8.0f;
        const float sectorPosition = (angle + tau) / sectorAngle;
        const float sectorIndex = std::floor(sectorPosition);
        const float sectorLocal = fract(sectorPosition);
        const float mirrorLocal = sectorLocal < 0.5f
            ? sectorLocal * 2.0f : (1.0f - sectorLocal) * 2.0f;
        const float sectorDelay = fract(sectorIndex * 0.1375f);
        const float cascade = fract(t * 1.35f - sectorDelay * 0.42f);
        const float hinge = 0.5f + 0.5f * std::cos(
            tau * (cascade + mirrorLocal * 0.42f));
        const float foldAngle = 0.16f * std::sin(tau * cascade);
        const float foldedRadius = r * (1.0f +
            foldAngle * (0.35f + mirrorLocal));
        const float facetCoord = foldedRadius * 3.15f +
            mirrorLocal * 1.65f + 0.18f * std::sin(tau * (t + sectorDelay));
        const float facet = fract(facetCoord - cascade * 1.75f);
        const float facetEdge = std::min(
            std::fabs(facet - 0.0f),
            std::min(std::fabs(facet - 0.5f), std::fabs(facet - 1.0f)));
        const float mirroredFacets = 1.0f - smooth01(facetEdge / 0.065f);

        // Directional component: the cascade crosses the mirror sectors
        // in sequence, rather than rotating the complete image.
        const float sweep = fract(
            sectorPosition / 8.0f + t * 1.35f);
        const float directional = 1.0f - smooth01(
            std::fabs(sweep - 0.52f) / 0.17f);

        // Flow bends the facet edges continuously around each moving hinge.
        const float flow = 0.5f + 0.5f * std::sin(
            tau * (facetCoord * 0.72f - t * 1.75f + hinge * 0.24f));

        // Burst opens paired mirrored facets in a staggered sector sequence.
        const float burstEnvelope = smooth01(
            (std::sin(tau * cascade) - 0.28f) / 0.55f);
        const float splitCoordinate = std::fabs(mirrorLocal - 0.5f);
        const float splitFront = 1.0f - smooth01(
            std::fabs(splitCoordinate -
                (0.08f + 0.34f * burstEnvelope)) / 0.075f);
        const float burst = splitFront * burstEnvelope *
            (0.45f + 0.55f * hinge);

        // Spread transfers the reflected geometry from the central facets
        // into alternating outer sectors and back into the next cascade.
        const float spreadPhase = fract(
            t * 1.35f + sectorDelay * 0.31f);
        const float spreadRadius = 0.14f + 0.82f * spreadPhase;
        const float spreadBand = 1.0f - smooth01(
            std::fabs(r - spreadRadius) / 0.13f);
        const float spread = spreadBand *
            (0.35f + 0.65f * std::fabs(std::cos(
                sectorPosition * 0.5f * tau)));

        const float hingeLine = 1.0f - smooth01(
            std::fabs(mirrorLocal - (0.5f + foldAngle * 0.45f)) / 0.045f);
        const float geometry = std::max(
            mirroredFacets * (0.48f + 0.30f * flow),
            std::max(directional * 0.48f,
            std::max(burst * 0.82f, spread * 0.58f)));
        return clamp01(0.025f + geometry * 0.79f + hingeLine * 0.14f);
    }
    case LedMotionPattern::PrismKaleidoMatrix: {
        // Six-fold holographic facet field. Geometry is evaluated analytically
        // per LED cell: moving sector boundaries, nested polygon facets,
        // directional sweep, structural splitting and multi-sector spread.
        const float tau = PI2;
        const float t = phase;
        const float angle = std::atan2(dy, dx);
        const float r = std::min(1.0f, radius);
        const float sectorAngle = tau / 6.0f;
        const float drift = 0.105f * std::sin(tau * t);
        float localAngle = angle + drift;
        localAngle -= std::floor((localAngle + sectorAngle * 0.5f) / sectorAngle) * sectorAngle;
        const float sectorU = localAngle / sectorAngle;
        const float radialFold = r * (2.0f + 0.34f * std::sin(tau * (t * 2.0f + sectorU)));
        const float facetPhase = fract(radialFold + sectorU * 1.35f - t * 2.0f);
        const float facetEdge = std::min(
            std::fabs(facetPhase - 0.0f),
            std::min(std::fabs(facetPhase - 0.5f), std::fabs(facetPhase - 1.0f)));
        const float facetLines = 1.0f - smooth01(facetEdge / 0.075f);

        // Directional sweep travels diagonally across the six mirrored sectors.
        const float sweepCoord = x * 0.72f + y * 0.58f +
            0.11f * std::sin(angle * 3.0f + tau * t);
        const float sweepPhase = fract(sweepCoord * 2.15f - t * 2.0f);
        const float directional = 1.0f - smooth01(
            std::fabs(sweepPhase - 0.5f) / 0.19f);

        // Flow continuously shifts facet boundaries without rotating a static texture.
        const float flow = 0.5f + 0.5f * std::sin(
            tau * (radialFold * 0.72f - t * 2.0f + sectorU * 0.7f));

        // Burst is a geometric split front, staggered across alternate sectors.
        const float burstPhase = fract(t * 2.0f + std::floor(
            (angle + PI2) / sectorAngle) * 0.165f);
        const float burstFront = 0.5f + 0.5f * std::sin(tau * burstPhase);
        const float split = smooth01((burstFront - 0.70f) / 0.18f) *
            (1.0f - smooth01(std::fabs(r - (0.30f + 0.48f * burstPhase)) / 0.10f));

        // Spread redistributes the bright facet network across inner and outer rings.
        const float spreadRadius = fract(r * 1.65f - t * 1.5f);
        const float spread = 1.0f - smooth01(
            std::fabs(spreadRadius - 0.5f) / 0.18f);

        const float centerFacet = 1.0f - smooth01(std::fabs(r - 0.18f) / 0.10f);
        const float geometry = std::max(facetLines * (0.48f + 0.28f * flow),
            std::max(directional * 0.52f,
            std::max(split * 0.82f, spread * 0.48f)));
        return clamp01(0.035f + geometry * 0.78f + centerFacet * 0.16f);
    }
    case LedMotionPattern::BoxCrossfire:
    case LedMotionPattern::BoxSplitBurst: {
        // One continuous horizontal field fills the panel. Crossfire sends
        // two outlined boxes toward and through the center; Split Burst grows
        // one outlined box outward from the center. No side lanes or gaps.
        const float strokeWidth = std::max(
            0.115f, 0.82f / static_cast<float>(std::max<uint16_t>(1u, rows)));
        const auto lineDistance = [&](float qx, float qy, float ax, float ay, float bx, float by) {
            const float vx = bx - ax, vy = by - ay, wx = qx - ax, wy = qy - ay;
            const float len2 = vx * vx + vy * vy;
            const float t = len2 > 0.00001f ? clamp01((wx * vx + wy * vy) / len2) : 0.0f;
            const float ex = qx - (ax + t * vx), ey = qy - (ay + t * vy);
            return std::sqrt(ex * ex + ey * ey);
        };
        const float travel = fract(phase);
        const float top = 0.16f, bottom = 0.84f;
        float intensity = 0.0f;
        if (pattern == LedMotionPattern::BoxCrossfire) {
            // Two frames travel across the same full-width panel from opposite edges.
            for (int side = 0; side < 2; ++side) {
                const float cx = side == 0
                    ? -0.12f + 1.24f * travel
                    : 1.12f - 1.24f * travel;
                const float halfWidth = 0.105f;
                const float left = cx - halfWidth, right = cx + halfWidth;
                const float d = std::min(std::min(
                    lineDistance(x,y,left,top,right,top),
                    lineDistance(x,y,right,top,right,bottom)),
                    std::min(lineDistance(x,y,right,bottom,left,bottom),
                             lineDistance(x,y,left,bottom,left,top)));
                const float frame = clamp01(1.0f - d / strokeWidth);
                const float behind = side == 0 ? cx - x : x - cx;
                const float tailLength = 0.22f;
                const float tail = behind > 0.0f && behind < tailLength
                    ? 0.38f * (1.0f - behind / tailLength) *
                      clamp01(1.0f - std::fabs(y - 0.5f) * 2.8f)
                    : 0.0f;
                intensity = std::max(intensity, std::max(frame, tail));
            }
        } else {
            // A single outlined box expands horizontally from the center.
            const float halfWidth = 0.035f + 0.465f * travel;
            const float left = 0.5f - halfWidth, right = 0.5f + halfWidth;
            const float d = std::min(std::min(
                lineDistance(x,y,left,top,right,top),
                lineDistance(x,y,right,top,right,bottom)),
                std::min(lineDistance(x,y,right,bottom,left,bottom),
                         lineDistance(x,y,left,bottom,left,top)));
            const float frame = clamp01(1.0f - d / strokeWidth);
            const float leftTip = clamp01(1.0f - std::min(
                lineDistance(x,y,left,0.5f,left-0.10f,0.37f),
                lineDistance(x,y,left,0.5f,left-0.10f,0.63f)) / strokeWidth);
            const float rightTip = clamp01(1.0f - std::min(
                lineDistance(x,y,right,0.5f,right+0.10f,0.37f),
                lineDistance(x,y,right,0.5f,right+0.10f,0.63f)) / strokeWidth);
            intensity = std::max(frame, std::max(leftTip, rightTip));
        }
        return intensity;
    }
    case LedMotionPattern::ArrowLeft:
    case LedMotionPattern::ArrowRight:
    case LedMotionPattern::ArrowUp:
    case LedMotionPattern::ArrowDown:
    case LedMotionPattern::OpposingArrows:
    case LedMotionPattern::ChevronDoubleRunner:
    case LedMotionPattern::ChevronTripleRunner:
    case LedMotionPattern::ChevronDoubleOpposingPair:
    case LedMotionPattern::ChevronTripleOpposingPair:
    case LedMotionPattern::ChevronFadeTrail:
    case LedMotionPattern::ChevronDelayedCascade:
    case LedMotionPattern::ChevronTeleportBurst:
    case LedMotionPattern::ChevronSpiralVortex: {
        // Bare > / < glyphs move through the field; no shaft or stationary body.
        const auto lineDistance = [&](float px,float py,float ax,float ay,float bx,float by) {
            const float vx=bx-ax,vy=by-ay,wx=px-ax,wy=py-ay,len2=vx*vx+vy*vy;
            const float t=len2>0.00001f?clamp01((wx*vx+wy*vy)/len2):0.0f;
            const float ex=px-(ax+t*vx),ey=py-(ay+t*vy);
            return std::sqrt(ex*ex+ey*ey);
        };
        const float stroke=std::max(0.075f,1.05f/static_cast<float>(std::max<uint16_t>(rows,1u)));
        const auto drawChevron=[&](float cx,float cy,float angle,float scale,float opacity) {
            const float dx=x-cx,dy=y-cy,cs=std::cos(angle),sn=std::sin(angle);
            const float along=dx*cs+dy*sn,across=-dx*sn+dy*cs;
            // Double-angle glyph: parallel strokes form 》 / 《.
            const float hl=0.108f*scale,hh=0.112f*scale,gap=0.058f*scale;
            float distance=1.0f;
            for(int glyph=0;glyph<2;++glyph) {
                const float offset=(glyph==0?-gap:gap);
                const float d1=lineDistance(along,across,offset-hl,-hh,offset+hl,0.0f);
                const float d2=lineDistance(along,across,offset+hl,0.0f,offset-hl,hh);
                distance=std::min(distance,std::min(d1,d2));
            }
            return clamp01(1.0f-distance/stroke)*opacity;
        };
        const float travel=fract(phase);
        float intensity=0.0f;
        const auto add=[&](float cx,float cy,float angle,float scale,float opacity) {
            intensity=std::max(intensity,drawChevron(cx,cy,angle,scale,opacity));
        };
        if(pattern==LedMotionPattern::ChevronTeleportBurst) {
            // Emit exactly one chevron at a time from the portal. It completes
            // its outward travel before the next direction is launched.
            const float sequence=phase*8.0f;
            const int directionIndex=static_cast<int>(std::floor(sequence))%8;
            const float progress=fract(sequence);
            const float angle=static_cast<float>(directionIndex)*(PI2/8.0f);
            const float radius=0.015f+0.47f*progress;
            const float fadeIn=clamp01(progress*7.0f);
            const float fadeOut=clamp01((1.0f-progress)*5.0f);
            const float opacity=std::min(fadeIn,fadeOut);
            const float scale=0.72f+0.24f*progress;
            add(0.5f+std::cos(angle)*radius,
                0.5f+std::sin(angle)*radius,angle,scale,opacity);
        } else if(pattern==LedMotionPattern::ChevronSpiralVortex) {
            for(int i=0;i<4;++i) {
                const float angle=wavePhase+static_cast<float>(i)*(PI2/4.0f),r=0.07f+0.34f*travel;
                add(0.5f+std::cos(angle)*r,0.5f+std::sin(angle)*r,
                    angle+1.57079632679f,0.88f,1.0f);
            }
        } else if(pattern==LedMotionPattern::ArrowLeft||pattern==LedMotionPattern::ArrowRight||
                  pattern==LedMotionPattern::ArrowUp||pattern==LedMotionPattern::ArrowDown) {
            float cx=0.5f,cy=0.5f,angle=0.0f;
            if(pattern==LedMotionPattern::ArrowRight)cx=-0.16f+1.32f*travel;
            else if(pattern==LedMotionPattern::ArrowLeft){cx=1.16f-1.32f*travel;angle=3.14159265359f;}
            else if(pattern==LedMotionPattern::ArrowDown){cy=-0.16f+1.32f*travel;angle=1.57079632679f;}
            else {cy=1.16f-1.32f*travel;angle=-1.57079632679f;}
            add(cx,cy,angle,1.0f,1.0f);
        } else if(pattern==LedMotionPattern::OpposingArrows||
                  pattern==LedMotionPattern::ChevronDoubleOpposingPair||
                  pattern==LedMotionPattern::ChevronTripleOpposingPair) {
            const int pairs=pattern==LedMotionPattern::OpposingArrows?1:
                (pattern==LedMotionPattern::ChevronDoubleOpposingPair?2:3);
            for(int i=0;i<pairs;++i) {
                const float t=fract(travel-static_cast<float>(i)/static_cast<float>(pairs));
                add(-0.16f+0.66f*t,0.5f,0.0f,0.92f,1.0f);
                add(1.16f-0.66f*t,0.5f,3.14159265359f,0.92f,1.0f);
            }
        } else if(pattern==LedMotionPattern::ChevronFadeTrail) {
            const float cx=-0.16f+1.32f*travel;
            for(int i=3;i>=0;--i)add(cx-static_cast<float>(i)*0.105f,0.5f,0.0f,1.0f,1.0f-static_cast<float>(i)*0.22f);
        } else if(pattern==LedMotionPattern::ChevronDelayedCascade) {
            for(int i=0;i<3;++i) {
                const float t=fract(travel-static_cast<float>(i)*0.22f);
                add(-0.16f+1.32f*t,0.5f,0.0f,1.0f-static_cast<float>(i)*0.13f,
                    1.0f-static_cast<float>(i)*0.12f);
            }
        } else {
            const int count=pattern==LedMotionPattern::ChevronTripleRunner?3:
                (pattern==LedMotionPattern::ChevronDoubleRunner?2:1);
            for(int i=0;i<count;++i) {
                const float t=fract(travel-static_cast<float>(i)/static_cast<float>(count));
                add(-0.16f+1.32f*t,0.5f,0.0f,1.0f,1.0f);
            }
        }
        return 0.018f+0.982f*intensity;
    }
    }
    (void)columns;
    (void)rows;
    return 1.0f;
}

} // namespace VLS
