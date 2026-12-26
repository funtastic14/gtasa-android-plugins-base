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
    case LedColorDirection::FrontToBack: position = y; break;
    case LedColorDirection::BackToFront: position = 1.0f - y; break;
    default: break;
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
    const auto isUnavailablePattern = [](LedMotionPattern pattern) {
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
        case LedMotionPattern::Rolling:
        case LedMotionPattern::AlternateRows:
        case LedMotionPattern::AlternateColumns:
        case LedMotionPattern::MultiAxisCenterBurst:
        case LedMotionPattern::MirrorDiagonalDiverge:
        case LedMotionPattern::HolographicDimension:
        case LedMotionPattern::HolographicKaleidoscope:
        case LedMotionPattern::HolographicTessellation:
        case LedMotionPattern::WSlide:
        case LedMotionPattern::WScroll:
        case LedMotionPattern::WMirror:
        case LedMotionPattern::BracketSlide:
        case LedMotionPattern::BracketScroll:
        case LedMotionPattern::BracketMirror:
        case LedMotionPattern::FrameSlide:
        case LedMotionPattern::FrameScroll:
        case LedMotionPattern::FrameMirror:
        case LedMotionPattern::DiamondSlide:
        case LedMotionPattern::DiamondScroll:
        case LedMotionPattern::DiamondMirror:
        case LedMotionPattern::RetiredAdvancedMotionSlot:
            return true;
        default:
            return false;
        }
    };
    if (playback == MotionPlaybackMode::Manual)
        return isUnavailablePattern(effect.motionPattern)
            ? LedMotionPattern::LeftToRight : effect.motionPattern;

    // Canonical active inventory: same enum order and exclusions as the ImGui selector.
    // Automatic, Random and Sequential all consume this one list.
    static const LedMotionPattern activeOrder[] = {
        LedMotionPattern::LeftToRight,
        LedMotionPattern::RightToLeft,
        LedMotionPattern::CenterOut,
        LedMotionPattern::EdgeToCenter,
        LedMotionPattern::ZoomIn,
        LedMotionPattern::ZoomOut,
        
        
        LedMotionPattern::Flow,
        LedMotionPattern::Wave,
        LedMotionPattern::Diagonal,
        LedMotionPattern::Ripple,
        LedMotionPattern::Pulse,
        LedMotionPattern::Checkerboard,
        LedMotionPattern::Windmill,
        LedMotionPattern::Spiral,
        LedMotionPattern::Starburst,
        LedMotionPattern::LaserWrite,
        
        LedMotionPattern::ArrowLeft,
        LedMotionPattern::ArrowRight,
        LedMotionPattern::ArrowUp,
        LedMotionPattern::ArrowDown,
        LedMotionPattern::OpposingArrows,
        LedMotionPattern::CenterCollision,
        LedMotionPattern::CenterBurst,
        LedMotionPattern::DiagonalCollision,
        LedMotionPattern::DiagonalCenterBurst,
        LedMotionPattern::MultiCollision,
        LedMotionPattern::CrossBurst,
        LedMotionPattern::RadialBurst,
        LedMotionPattern::PingPong,
        LedMotionPattern::MirrorReflection,
        LedMotionPattern::ReflectiveWave,
        LedMotionPattern::CollisionRebound,
        LedMotionPattern::CenterSplit,
        LedMotionPattern::DualFlow,
        LedMotionPattern::MirroredDiagonal,
        LedMotionPattern::DoubleRebound,
        LedMotionPattern::VerticalSweep,
        LedMotionPattern::SideCollision,
        LedMotionPattern::CornerBurst,
        LedMotionPattern::TwinSpiral,
        LedMotionPattern::OrbitRing,
        LedMotionPattern::MeteorShower,
        LedMotionPattern::CometChase,
        LedMotionPattern::KnightScanner,
        LedMotionPattern::AuroraFlow,
        
        LedMotionPattern::Waterfall,
        LedMotionPattern::Vortex,
        LedMotionPattern::SinglePanelFlutterWave,
        LedMotionPattern::OrbitingBeacons,
        LedMotionPattern::CurvedSweep,
        LedMotionPattern::SquareExpand,
        LedMotionPattern::SquareCollapse,
        LedMotionPattern::CircleExpand,
        LedMotionPattern::CircleCollapse,
        LedMotionPattern::TripleMirrorWave,
        LedMotionPattern::SegmentedCenterExpand,
        LedMotionPattern::SideAnchoredCenterSlider,
        LedMotionPattern::CenterAnchoredSideSlider,
        LedMotionPattern::DnaHelix,
        LedMotionPattern::MorseSignal,
        LedMotionPattern::GlyphMorph,
        LedMotionPattern::PixelShuffle,
        LedMotionPattern::EqualizerBars,
        LedMotionPattern::GatlingGun,
        LedMotionPattern::MirrorDiagonalCross,
        LedMotionPattern::MirrorDiagonalConverge,
        LedMotionPattern::SegmentedFlutterWave,
        LedMotionPattern::MirrorDiagonalReverse,
        LedMotionPattern::MirrorDiagonalDouble,
        LedMotionPattern::MirrorDiagonalDiamond,
        LedMotionPattern::BulletBarrage,
        LedMotionPattern::DualCounterRotatingWindmills,
        LedMotionPattern::CenterClashDispersion,
        LedMotionPattern::DoubleSegmentedFlutterWave,
        LedMotionPattern::TripleSegmentedFlutterWave,
        LedMotionPattern::FiveDragonsSequential,
        LedMotionPattern::FiveDragonsTeleport,
        LedMotionPattern::PanelSegmentedFlutterWave,
        LedMotionPattern::PairedPanelSegmentedFlutterWave,
        LedMotionPattern::PairedPanelSegmentedFlutterWaveV2,
        LedMotionPattern::PairedPanelSegmentedFlutterWaveV3,
        LedMotionPattern::PairedPanelSegmentedFlutterWaveV4,
        LedMotionPattern::BoxCrossfire,
        LedMotionPattern::BoxSplitBurst,
        LedMotionPattern::DotSpiral,
        LedMotionPattern::TwinDotVortex,
        LedMotionPattern::DoubleCoreDotVortex,
        LedMotionPattern::BlackHole,
        LedMotionPattern::DragonOrbitFlutter,
        LedMotionPattern::PinballRicochet,
        LedMotionPattern::KineticFan,
        LedMotionPattern::MechanicalIris,
        LedMotionPattern::MeteorGalaxy,
        LedMotionPattern::PairPanelFlutterWave,
        LedMotionPattern::PrismKaleidoMatrix,
        LedMotionPattern::MirrorFacetCascade,
        LedMotionPattern::InfiniteMirrorRecursion,
        LedMotionPattern::KaleidoMirrorFolding,
        LedMotionPattern::GeometricFractalBloom,
        LedMotionPattern::TwinCrescentSweep,
        LedMotionPattern::SpiralFreeMirrorFlip,
        LedMotionPattern::DiamondChainRelay,
        LedMotionPattern::ShutterBloom,
        LedMotionPattern::WaveformBridge,
        LedMotionPattern::LadderSweepPulse,
        LedMotionPattern::LadderSweep,
        LedMotionPattern::LadderSweepReverse,
        LedMotionPattern::LadderSweepCenterOut,
        LedMotionPattern::LadderSweepCenterIn,
        LedMotionPattern::LadderSweepDoubleRunner,
        LedMotionPattern::LadderSweepDiagonal,
        LedMotionPattern::LadderSweepVertical,
        LedMotionPattern::LadderSweepAlternating,
        LedMotionPattern::WWipe,
        LedMotionPattern::BracketWipe,
        LedMotionPattern::FrameWipe,
        LedMotionPattern::DiamondWipe,
        LedMotionPattern::DiamondRipple,
        LedMotionPattern::WRipple,
        LedMotionPattern::RippleTopHalfCircle,
        LedMotionPattern::RippleBottomHalfCircle,
        LedMotionPattern::RippleLeftHalfCircle,
        LedMotionPattern::RippleRightHalfCircle,
        LedMotionPattern::RocketWipe,
        LedMotionPattern::RocketBounce,
        LedMotionPattern::RocketChase,
        LedMotionPattern::RocketConvoy,
        LedMotionPattern::MultiSourceRipple,
        LedMotionPattern::RectangularRipple,
        LedMotionPattern::DiagonalInterference,
        LedMotionPattern::ParallelRippleTrain,
        LedMotionPattern::CrossRipple,
        LedMotionPattern::BoundaryReboundRipple,
        LedMotionPattern::CascadingRippleField,
        LedMotionPattern::AccordionFold,
        LedMotionPattern::BookFold,
        LedMotionPattern::DiagonalHingeFold,
        LedMotionPattern::AlternatingTileFold,
        LedMotionPattern::ZipperFold,
        LedMotionPattern::PleatedFold,
        LedMotionPattern::RibbonSweepTransit,
        LedMotionPattern::SineCrossingCurrents,
        LedMotionPattern::PixelStaircaseMarch,
        LedMotionPattern::OrbitBeaconRelay,
        LedMotionPattern::TwinGatePassage,
        LedMotionPattern::DiagonalFlipCurrent
    };
    constexpr uint32_t count = static_cast<uint32_t>(
        sizeof(activeOrder) / sizeof(activeOrder[0]));
    const uint32_t interval = intervalMs < 500u ? 500u : intervalMs;
    const uint32_t step = timeMs / interval;

    if (playback == MotionPlaybackMode::Sequential ||
        playback == MotionPlaybackMode::Automatic) {
        return activeOrder[step % count];
    }

    // Random selects from exactly the same active inventory.
    uint32_t value = step ^
        (static_cast<uint32_t>(effect.motionPattern) * 0x9E3779B9u);
    value ^= value >> 16;
    value *= 0x7FEB352Du;
    value ^= value >> 15;
    value *= 0x846CA68Bu;
    value ^= value >> 16;
    return activeOrder[value % count];
}

inline LedColorMode ResolveLedColorMode(const LedEffectConfig& effect, uint32_t timeMs) {
    if (effect.colorPlayback == ColorPlaybackMode::Manual)
        return effect.colorMode;

    static const LedColorMode eligibleModes[] = {
        LedColorMode::Rainbow, LedColorMode::ColorCycle
    };
    constexpr uint32_t count = static_cast<uint32_t>(
        sizeof(eligibleModes) / sizeof(eligibleModes[0]));
    const uint32_t interval = effect.colorIntervalMs < 500u
        ? 500u : (effect.colorIntervalMs > 30000u ? 30000u : effect.colorIntervalMs);
    const uint32_t step = timeMs / interval;

    if (effect.colorPlayback == ColorPlaybackMode::Random) {
        uint32_t value = step ^ (static_cast<uint32_t>(effect.red) << 24) ^
            (static_cast<uint32_t>(effect.green) << 16) ^
            (static_cast<uint32_t>(effect.blue) << 8) ^
            static_cast<uint32_t>(effect.motionPattern);
        value ^= value >> 16;
        value *= 0x7FEB352Du;
        value ^= value >> 15;
        value *= 0x846CA68Bu;
        value ^= value >> 16;
        return eligibleModes[value % count];
    }

    uint32_t start = 0u;
    if (effect.colorPlayback == ColorPlaybackMode::Sequential) {
        for (uint32_t i = 0; i < count; ++i) {
            if (eligibleModes[i] == effect.colorMode) {
                start = i;
                break;
            }
        }
    }
    return eligibleModes[(start + step) % count];
}

inline LedColorDirection ResolveLedColorDirection(const LedEffectConfig& effect, uint32_t timeMs) {
    if (effect.colorDirectionPlayback == ColorDirectionPlayback::Manual)
        return effect.colorDirection;
    static const LedColorDirection directions[] = {
        LedColorDirection::LeftToRight, LedColorDirection::RightToLeft,
        LedColorDirection::TopToBottom, LedColorDirection::BottomToTop,
        LedColorDirection::DiagonalDown, LedColorDirection::DiagonalUp,
        LedColorDirection::CenterOut, LedColorDirection::EdgeToCenter,
        LedColorDirection::FrontToBack, LedColorDirection::BackToFront
    };
    constexpr uint32_t count = sizeof(directions) / sizeof(directions[0]);
    const uint32_t interval = effect.colorIntervalMs < 500u ? 500u :
        (effect.colorIntervalMs > 30000u ? 30000u : effect.colorIntervalMs);
    const uint32_t step = timeMs / interval;
    if (effect.colorDirectionPlayback == ColorDirectionPlayback::Random) {
        uint32_t value = step ^ (static_cast<uint32_t>(effect.red) << 24) ^
            (static_cast<uint32_t>(effect.blue) << 8) ^ static_cast<uint32_t>(effect.motionPattern);
        value ^= value >> 16; value *= 0x7FEB352Du; value ^= value >> 15;
        value *= 0x846CA68Bu; value ^= value >> 16;
        return directions[value % count];
    }
    uint32_t start = 0;
    for (uint32_t i = 0; i < count; ++i)
        if (directions[i] == effect.colorDirection) { start = i; break; }
    return directions[(start + step) % count];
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
    (void)spermatozoaMode;
    (void)spermatozoaLaneCount;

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
    case LedMotionPattern::KineticFan: patternRate = 0.16f; break;
    case LedMotionPattern::MechanicalIris: patternRate = 0.12f; break;
    case LedMotionPattern::HolographicDimension: patternRate = 0.10f; break;
    case LedMotionPattern::HolographicKaleidoscope: patternRate = 0.085f; break;
    case LedMotionPattern::MeteorGalaxy: patternRate = 0.17f; break;
    case LedMotionPattern::PrismKaleidoMatrix: patternRate = 0.234f; break; // Ribbon Exchange (retained rate)
    case LedMotionPattern::MirrorFacetCascade: patternRate = 0.222f; break; // Crossing Currents (current speed)
    case LedMotionPattern::InfiniteMirrorRecursion: patternRate = 0.210f; break; // Tilted Ribbon (current speed)
    case LedMotionPattern::KaleidoMirrorFolding: patternRate = 0.216f; break; // Rolling Panel (current speed)
    case LedMotionPattern::HolographicTessellation: patternRate = 0.315f; break; // Parallax Windows (current speed)
    case LedMotionPattern::GeometricFractalBloom: patternRate = 0.228f; break; // Folded Sweep (retained rate)
    case LedMotionPattern::TwinCrescentSweep: patternRate = 0.172f; break;
    case LedMotionPattern::SpiralFreeMirrorFlip: patternRate = 0.166f; break;
    case LedMotionPattern::DiamondChainRelay: patternRate = 0.170f; break;
    case LedMotionPattern::ShutterBloom: patternRate = 0.174f; break;
    case LedMotionPattern::WaveformBridge: patternRate = 0.168f; break;
    case LedMotionPattern::DragonOrbitFlutter: patternRate = 0.18f; break;
    case LedMotionPattern::WSlide:
    case LedMotionPattern::WScroll:
    case LedMotionPattern::WWipe:
    case LedMotionPattern::WMirror:
    case LedMotionPattern::BracketSlide:
    case LedMotionPattern::BracketScroll:
    case LedMotionPattern::BracketWipe:
    case LedMotionPattern::BracketMirror:
    case LedMotionPattern::FrameSlide:
    case LedMotionPattern::FrameScroll:
    case LedMotionPattern::FrameWipe:
    case LedMotionPattern::FrameMirror:
    case LedMotionPattern::DiamondSlide:
    case LedMotionPattern::DiamondScroll:
    case LedMotionPattern::DiamondWipe:
    case LedMotionPattern::DiamondMirror:
    case LedMotionPattern::RocketWipe:
    case LedMotionPattern::RocketBounce:
    case LedMotionPattern::RocketChase:
    case LedMotionPattern::RocketConvoy:
        patternRate = 0.5f; break;
    case LedMotionPattern::RippleTopHalfCircle:
    case LedMotionPattern::RippleBottomHalfCircle:
    case LedMotionPattern::RippleLeftHalfCircle:
    case LedMotionPattern::RippleRightHalfCircle:
        patternRate = 0.5f; break;
    case LedMotionPattern::DiamondRipple:
    case LedMotionPattern::WRipple:
        patternRate = 0.25f; break;
    case LedMotionPattern::MultiSourceRipple:
    case LedMotionPattern::RectangularRipple:
    case LedMotionPattern::DiagonalInterference:
    case LedMotionPattern::ParallelRippleTrain:
    case LedMotionPattern::CrossRipple:
    case LedMotionPattern::BoundaryReboundRipple:
    case LedMotionPattern::CascadingRippleField:
        patternRate = 0.19f; break;
    case LedMotionPattern::AccordionFold:
    case LedMotionPattern::BookFold:
    case LedMotionPattern::DiagonalHingeFold:
    case LedMotionPattern::AlternatingTileFold:
    case LedMotionPattern::ZipperFold:
    case LedMotionPattern::PleatedFold:
        patternRate = 0.16f; break;
    case LedMotionPattern::RibbonSweepTransit: patternRate = 0.15f; break; // Waterwheel: ~12 s
    case LedMotionPattern::SineCrossingCurrents: patternRate = 0.105f; break; // Fractal growth: ~17 s
    case LedMotionPattern::PixelStaircaseMarch: patternRate = 0.14f; break; // Tidal current: ~13 s
    case LedMotionPattern::OrbitBeaconRelay: patternRate = 0.18f; break; // Molecular exchange: ~10 s
    case LedMotionPattern::TwinGatePassage: patternRate = 0.12f; break; // Knight tour: ~15 s
    case LedMotionPattern::DiagonalFlipCurrent: patternRate = 0.13f; break; // Falling leaves: ~14 s
    default: break;
    }
    const float longClock = elapsedCycles * patternRate;
    const auto motionFract = [](float value) {
        return value - std::floor(value);
    };
    // New canvas-geometric patterns must share one global clock across all
    // panel regions. Do not apply placement-local phase offsets: they split
    // ribbons, folds and bridges at panel boundaries and make the full design
    // look like several unrelated copies.
    const bool sharedCanvasPattern =
        pattern == LedMotionPattern::TwinCrescentSweep ||
        pattern == LedMotionPattern::SpiralFreeMirrorFlip ||
        pattern == LedMotionPattern::DiamondChainRelay ||
        pattern == LedMotionPattern::ShutterBloom ||
        pattern == LedMotionPattern::WaveformBridge ||
        pattern == LedMotionPattern::DragonOrbitFlutter ||
        pattern == LedMotionPattern::DoubleCoreDotVortex ||
        pattern == LedMotionPattern::KineticFan ||
        pattern == LedMotionPattern::DiamondRipple ||
        pattern == LedMotionPattern::RippleTopHalfCircle ||
        pattern == LedMotionPattern::RippleBottomHalfCircle ||
        pattern == LedMotionPattern::RippleLeftHalfCircle ||
        pattern == LedMotionPattern::RippleRightHalfCircle ||
        pattern == LedMotionPattern::BlackHole ||
        pattern == LedMotionPattern::MeteorGalaxy ||
        pattern == LedMotionPattern::MultiSourceRipple ||
        pattern == LedMotionPattern::RectangularRipple ||
        pattern == LedMotionPattern::DiagonalInterference ||
        pattern == LedMotionPattern::ParallelRippleTrain ||
        pattern == LedMotionPattern::CrossRipple ||
        pattern == LedMotionPattern::BoundaryReboundRipple ||
        pattern == LedMotionPattern::CascadingRippleField ||
        pattern == LedMotionPattern::AccordionFold ||
        pattern == LedMotionPattern::BookFold ||
        pattern == LedMotionPattern::DiagonalHingeFold ||
        pattern == LedMotionPattern::AlternatingTileFold ||
        pattern == LedMotionPattern::ZipperFold ||
        pattern == LedMotionPattern::PleatedFold ||
        pattern == LedMotionPattern::RibbonSweepTransit ||
        pattern == LedMotionPattern::SineCrossingCurrents ||
        pattern == LedMotionPattern::PixelStaircaseMarch ||
        pattern == LedMotionPattern::OrbitBeaconRelay ||
        pattern == LedMotionPattern::TwinGatePassage ||
        pattern == LedMotionPattern::DiagonalFlipCurrent ||
        pattern == LedMotionPattern::HolographicTessellation ||
        pattern == LedMotionPattern::LadderSweepPulse ||
        pattern == LedMotionPattern::LadderSweep ||
        pattern == LedMotionPattern::LadderSweepReverse ||
        pattern == LedMotionPattern::LadderSweepCenterOut ||
        pattern == LedMotionPattern::LadderSweepCenterIn ||
        pattern == LedMotionPattern::LadderSweepDoubleRunner ||
        pattern == LedMotionPattern::LadderSweepDiagonal ||
        pattern == LedMotionPattern::LadderSweepVertical ||
        pattern == LedMotionPattern::LadderSweepAlternating;
    float panelPhaseOffset = phase - motionFract(elapsedCycles);
    if (panelPhaseOffset > 0.5f)
        panelPhaseOffset -= 1.0f;
    else if (panelPhaseOffset < -0.5f)
        panelPhaseOffset += 1.0f;
    if (sharedCanvasPattern) {
        phase = motionFract(longClock);
    } else {
        // Preserve established panel phase behavior for all existing patterns.
        phase = motionFract(longClock + panelPhaseOffset);
    }

    // Multi-axis is deliberately restricted to genuinely directional patterns.
    // Radial, rotational, geometric and panel-local families keep their original
    // coordinate field and phase so their established shape/detail is untouched.
    const bool supportsMultiAxis =
        pattern == LedMotionPattern::Flow ||
        pattern == LedMotionPattern::Wave ||
        pattern == LedMotionPattern::Diagonal ||
        pattern == LedMotionPattern::LaserWrite ||
        pattern == LedMotionPattern::LaserWeld ||
        pattern == LedMotionPattern::MeteorShower ||
        pattern == LedMotionPattern::CometChase ||
        pattern == LedMotionPattern::KnightScanner ||
        pattern == LedMotionPattern::Waterfall;

    float multiAxisPosition = x;
    float multiAxisCrossPosition = y;
    float multiAxisMotionPhase = phase;
    bool multiAxisReverseLeg = false;

    if (supportsMultiAxis) {
        // Complete each direction leg before changing direction. A leg lasts
        // three full motion cycles. Global patterns use horizontal, vertical
        // and diagonal axis pairs; panel-configured motion stays horizontal
        // only (left-to-right, then right-to-left).
        const float axisClock = longClock +
            (sharedCanvasPattern ? 0.0f : panelPhaseOffset);
        const uint32_t directionLeg = static_cast<uint32_t>(
            std::floor(std::max(0.0f, axisClock) / 3.0f));
        const bool reverseLeg = (directionLeg & 1u) != 0u;
        multiAxisReverseLeg = reverseLeg;
        multiAxisMotionPhase = reverseLeg ? (1.0f - phase) : phase;

        if (stroboPanelCount > 0u) {
            // Per-panel direction is intentionally limited to the horizontal
            // axis. Reversing the temporal phase gives a continuous return trip
            // without rotating through unwanted vertical/diagonal orientations.
            multiAxisPosition = x;
            multiAxisCrossPosition = y;
        } else {
            // Change axis only after a complete forward-and-return pair:
            // horizontal, vertical, diagonal-down, diagonal-up, then repeat.
            // Blend the old and new axes briefly at the boundary instead of
            // continuously rotating the field or abruptly snapping its shape.
            const uint32_t axisPair = directionLeg / 2u;
            const uint32_t axisIndex = axisPair % 4u;
            const uint32_t previousAxisIndex = (axisIndex + 3u) % 4u;
            const float axisPairPhase = motionFract(axisClock / 6.0f);
            const float transitionWindow = 0.10f;
            float axisBlend = 1.0f;
            if (axisPair > 0u && axisPairPhase < transitionWindow) {
                const float t = axisPairPhase / transitionWindow;
                axisBlend = t * t * (3.0f - 2.0f * t);
            }

            const float diagonal = 0.70710678118f;
            const float axisX[4] = {1.0f, 0.0f, diagonal, diagonal};
            const float axisY[4] = {0.0f, 1.0f, diagonal, -diagonal};
            float dx = axisX[previousAxisIndex] * (1.0f - axisBlend) +
                axisX[axisIndex] * axisBlend;
            float dy = axisY[previousAxisIndex] * (1.0f - axisBlend) +
                axisY[axisIndex] * axisBlend;
            const float vectorLength = std::max(
                0.001f, std::sqrt(dx * dx + dy * dy));
            dx /= vectorLength;
            dy /= vectorLength;

            // Normalize against the true minimum/maximum projection of all
            // four canvas corners. This keeps every axis fully on-canvas and
            // prevents clipped/washed-out diagonal bands.
            const float minProjection =
                std::min(0.0f, dx) + std::min(0.0f, dy);
            const float maxProjection =
                std::max(0.0f, dx) + std::max(0.0f, dy);
            const float projectionRange = std::max(
                0.001f, maxProjection - minProjection);
            const float projection = x * dx + y * dy;
            multiAxisPosition = std::max(0.0f, std::min(1.0f,
                (projection - minProjection) / projectionRange));

            // Use the perpendicular coordinate for independent lanes. This
            // keeps meteor and waterfall columns crisp and evenly separated
            // while their travel direction changes.
            const float crossX = -dy;
            const float crossY = dx;
            const float minCross =
                std::min(0.0f, crossX) + std::min(0.0f, crossY);
            const float maxCross =
                std::max(0.0f, crossX) + std::max(0.0f, crossY);
            const float crossRange = std::max(0.001f, maxCross - minCross);
            const float crossProjection = x * crossX + y * crossY;
            multiAxisCrossPosition = std::max(0.0f, std::min(1.0f,
                (crossProjection - minCross) / crossRange));
        }
    }

    const float multiAxisWavePhase = PI2 * multiAxisMotionPhase;
    const float wavePhase = PI2 * phase;
    // Six selected procedural patterns plus the appended new patterns use deterministic,
    // low-cost matrix geometry. One window is visible at a time, followed by a
    // deliberate clear interval before the next direction/size variation.
    const auto localClamp = [](float value) {
        return value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
    };
    const auto motionBand = [&](float distance, float width) {
        return localClamp(1.0f - std::fabs(distance) /
            std::max(0.001f, width));
    };
    const auto centeredBand = [&](float distance, float center, float width) {
        return motionBand(distance - center, width);
    };
    const auto wrap01 = [](float value) {
        return value - std::floor(value);
    };
    // Shared easing and mirrored coordinates remain available to the
    // established pattern evaluators below this six-pattern dispatch.
    const auto smoothMotion = [&](float value) {
        value = localClamp(value);
        return value * value * (3.0f - 2.0f * value);
    };
    const auto smoothEase = [&](float value) {
        value = localClamp(value);
        const float value2 = value * value;
        const float value3 = value2 * value;
        return value3 * (10.0f + value * (-15.0f + 6.0f * value));
    };
    const float mirrorX = std::fabs(x - 0.5f) * 2.0f;
    const float mirrorY = std::fabs(y - 0.5f) * 2.0f;

    switch (pattern) {
    case LedMotionPattern::PrismKaleidoMatrix: { // Ribbon Exchange
        // Two wide ribbons slide across each other; their offsets, curvature
        // and thickness exchange roles on a smooth closed cycle.
        const float a = wavePhase;
        const float u = x - 0.5f;
        const float drift = 0.21f * std::sin(a) + 0.06f * std::sin(2.0f * a);
        const float bendA = 0.18f * std::cos(a) + 0.05f * std::sin(3.0f * a);
        const float bendB = -0.16f * std::cos(a + 0.85f) + 0.045f * std::cos(2.0f * a);
        const float curveA = 0.31f + drift + bendA * u + 0.12f * std::sin(a + u * 2.5f);
        const float curveB = 0.69f - drift + bendB * u + 0.12f * std::sin(a + 2.2f - u * 2.5f);
        const float widthA = rows <= 1u ? 0.29f : 0.10f;
        const float widthB = rows <= 1u ? 0.32f : 0.115f;
        const float ribbonA = motionBand(y - curveA, widthA);
        const float ribbonB = motionBand(y - curveB, widthB);
        const float exchange = motionBand(y - (0.5f + 0.22f * std::sin(a + u * 2.0f)),
            rows <= 1u ? 0.26f : 0.065f) * 0.28f;
        return std::max(exchange, std::max(ribbonA, ribbonB));
    }
    case LedMotionPattern::MirrorFacetCascade: { // Crossing Currents
        // Opposing flowing ribbons now change width, curvature and crossing
        // location through a smooth, closed multi-beat cycle.
        const float a = wavePhase;
        const float bend = 0.19f * std::sin(a) + 0.055f * std::sin(2.0f * a);
        const float drift = 0.22f * std::cos(a);
        const float u = x - 0.5f - drift;
        const float curveA = 0.50f + bend +
            (0.20f + 0.035f * std::cos(a)) * std::sin(a + u * 3.3f);
        const float curveB = 0.50f - bend +
            (0.20f + 0.035f * std::cos(a)) * std::sin(-a + u * 3.3f + 3.14159265f);
        const float width = rows <= 1u ? 0.29f : 0.088f;
        const float aFront = motionBand(y - curveA, width);
        const float bFront = motionBand(y - curveB, width);
        const float crossX = 0.5f + 0.27f * std::sin(a) + 0.07f * std::sin(2.0f * a);
        const float crossY = 0.5f + 0.10f * std::cos(a);
        const float crossing = motionBand(y - crossY, rows <= 1u ? 0.30f : 0.06f) *
            motionBand(x - crossX, 0.13f) * 0.34f;
        const float bridge = motionBand(y - (0.5f + 0.16f * std::sin(a + u * 2.0f)),
            rows <= 1u ? 0.28f : 0.07f) * 0.22f;
        return std::max(crossing, std::max(bridge, std::max(aFront, bFront)));
    }
    case LedMotionPattern::InfiniteMirrorRecursion: { // Tilted Ribbon
        // A broad diagonal ribbon sweeps through several linked inclinations;
        // the center drift, curvature and a second soft edge all loop smoothly.
        const float a = wavePhase;
        const float slope = 0.58f * std::sin(a) + 0.18f * std::sin(2.0f * a);
        const float curve = 0.15f * std::cos(a) + 0.045f * std::sin(3.0f * a);
        const float drift = 0.19f * std::cos(a) + 0.065f * std::sin(2.0f * a);
        const float u = x - 0.5f;
        const float center = 0.5f + drift + slope * u + curve * (1.0f - 4.0f * u * u);
        const float width = rows <= 1u ? 0.34f : 0.112f;
        const float ribbon = motionBand(y - center, width);
        const float edgeOffset = 0.085f * std::cos(a + u * 2.0f);
        const float highlight = motionBand(y - (center - edgeOffset),
            rows <= 1u ? 0.34f : 0.052f) * 0.32f;
        const float echoCenter = 0.5f - 0.24f * std::sin(a + 1.25f) * u;
        const float echo = motionBand(y - echoCenter, rows <= 1u ? 0.30f : 0.072f) * 0.20f;
        return std::max(ribbon, std::max(highlight, echo));
    }
    case LedMotionPattern::KaleidoMirrorFolding: { // Rolling Panel
        // A rounded rectangular frame rolls, compresses and expands while
        // its center traces a looping path and a second inset frame lags behind.
        const float a = wavePhase;
        const float centerX = 0.5f + 0.17f * std::sin(a) + 0.055f * std::sin(2.0f * a);
        const float centerY = 0.5f + 0.13f * std::cos(a) - 0.045f * std::sin(2.0f * a);
        const float rot = 0.5f * a + 0.12f * std::sin(2.0f * a);
        const float c = std::cos(rot), s = std::sin(rot);
        const float dx = x - centerX, dy = y - centerY;
        const float rx = dx * c + dy * s, ry = -dx * s + dy * c;
        const float breathe = 0.5f + 0.5f * std::sin(a + 0.7f);
        const float halfW = 0.18f + 0.10f * breathe;
        const float halfH = rows <= 1u ? 0.0f : 0.22f + 0.11f * (1.0f - breathe);
        const float nx = std::fabs(rx) / halfW;
        if (rows <= 1u) return motionBand(nx - 1.0f, 0.12f);
        const float ny = std::fabs(ry) / halfH;
        const float edge = std::max(nx, ny);
        const float outer = motionBand(edge - 1.0f, 0.11f);
        const float inner = motionBand(edge - 0.72f, 0.07f) * 0.25f;
        const float lagRot = rot - 0.28f;
        const float lx = (x - (centerX - 0.055f * std::sin(a))) * std::cos(lagRot) +
            (y - (centerY + 0.045f * std::cos(a))) * std::sin(lagRot);
        const float ly = -(x - (centerX - 0.055f * std::sin(a))) * std::sin(lagRot) +
            (y - (centerY + 0.045f * std::cos(a))) * std::cos(lagRot);
        const float inset = std::max(std::fabs(lx) / (halfW * 0.70f),
            std::fabs(ly) / (halfH * 0.70f));
        return std::max(outer, std::max(inner, motionBand(inset - 1.0f, 0.09f) * 0.20f));
    }
    case LedMotionPattern::HolographicTessellation: { // Depth-Shift Window Layers
        // Four open frames glide on separate depth lanes, with distinct
        // phase, width and gentle vertical drift to make actual parallax.
        float result=0.0f;
        const float width=std::max(0.025f,1.25f/static_cast<float>(std::max<uint16_t>(columns,rows)));
        for(int layer=0;layer<4;++layer){
            const float f=static_cast<float>(layer);
            const float lane=0.16f+f*0.22f;
            const float travel=0.5f+0.5f*std::sin(wavePhase*(0.70f+f*0.12f)+f*1.37f);
            const float cx=0.10f+0.80f*travel;
            const float cy=lane+0.035f*std::sin(wavePhase*1.3f+f);
            const float hw=0.12f+f*0.035f,hh=0.075f+f*0.018f;
            const float nx=std::fabs(x-cx)/hw,ny=std::fabs(y-cy)/hh;
            const float edge=std::max(motionBand(nx-1.0f,width),motionBand(ny-1.0f,width));
            result=std::max(result,edge*(0.92f-f*0.13f));
        }
        return result;
    }
    case LedMotionPattern::TwinCrescentSweep: { // Twin-Front Sweep Bounce
        // Two broad, slightly curved fronts travel toward one another, pass
        // through the center, then exchange sides. Sinusoidal travel and
        // integer harmonics keep the bounce and full loop phase-continuous.
        const float p = wavePhase;
        const float separation = 0.405f * std::cos(p);
        const float bend = 0.028f * std::sin(p) +
            0.014f * std::sin(2.0f * p);
        const float frontA = 0.5f - separation + bend * std::sin(y * PI2);
        const float frontB = 0.5f + separation - bend * std::sin(y * PI2 + 0.7f);
        const float width = rows <= 2u ? 0.23f : 0.092f;
        const float leadA = centeredBand(x - frontA, 0.0f, width);
        const float leadB = centeredBand(x - frontB, 0.0f, width);
        const float echoA = centeredBand(x - (frontA - 0.105f), 0.0f,
            width * 0.62f) * 0.34f;
        const float echoB = centeredBand(x - (frontB + 0.105f), 0.0f,
            width * 0.62f) * 0.34f;
        const float crossSweep = centeredBand(
            y - (0.5f + 0.12f * std::sin(p + x * PI2)),
            0.0f, rows <= 2u ? 0.16f : 0.052f) * 0.24f;
        return 0.025f + 0.975f * std::max(
            std::max(leadA, leadB),
            std::max(std::max(echoA, echoB), crossSweep));
    }
    case LedMotionPattern::SpiralFreeMirrorFlip: { // Staggered Rainfall Cascade + Mirror Diagonal Diamond
        // Three crisp vertical columns on the shared canvas. The left and
        // right columns retain Sliding Panel Exchange; the center runs
        // opposing diagonal rainfall followed by mirrored diamond geometry.
        const float cycle = phase;
        const float p = wavePhase;
        const uint16_t panelCount = (stroboPanelCount == 5u || stroboPanelCount == 7u)
            ? stroboPanelCount : 3u;
        const float panelIndexValue = y * static_cast<float>(panelCount);
        const uint16_t panelIndex = std::min<uint16_t>(
            panelCount - 1u, static_cast<uint16_t>(panelIndexValue));
        const float localY = panelIndexValue - static_cast<float>(panelIndex);

        // Left/right columns: crisp rectangular sliding panels in each
        // configured vertical segment; no blurred shadows or ghost trails.
        const float sideLocalX = x < 0.5f
            ? x / 0.30f : (x - 0.70f) / 0.30f;
        const float sx = localClamp(sideLocalX);
        const float sy = localY;
        const float exchange = 0.5f - 0.5f * std::cos(p);
        const float panelAX = 0.22f + 0.48f * exchange;
        const float panelBX = 0.78f - 0.48f * exchange;
        const float panelAY = 0.30f + 0.12f * std::sin(p);
        const float panelBY = 0.70f - 0.12f * std::sin(p);
        const float blockHalfW = 0.205f;
        const float blockHalfH = 0.225f;
        const auto crispBlock = [&](float cx, float cy) {
            const float dx = std::fabs(sx - cx);
            const float dy = std::fabs(sy - cy);
            const float inside = (dx <= blockHalfW && dy <= blockHalfH) ? 1.0f : 0.0f;
            const float borderX = centeredBand(dx - blockHalfW, 0.0f, 0.025f) *
                (dy <= blockHalfH + 0.025f ? 1.0f : 0.0f);
            const float borderY = centeredBand(dy - blockHalfH, 0.0f, 0.025f) *
                (dx <= blockHalfW + 0.025f ? 1.0f : 0.0f);
            const float centerStripe = centeredBand(dx, 0.0f, 0.018f) *
                (dy <= blockHalfH ? 1.0f : 0.0f) * 0.62f;
            return std::max(inside * 0.90f,
                std::max(std::max(borderX, borderY), centerStripe));
        };
        const float blockA = crispBlock(panelAX, panelAY);
        const float blockB = crispBlock(panelBX, panelBY);
        const float exchangeBar = centeredBand(
            sy - (0.50f + 0.10f * std::sin(p + sx * PI2)),
            0.0f, 0.022f) * 0.72f;
        const float sideEffect = std::max(
            std::max(blockA, blockB), exchangeBar);
        const float sideMask = (x <= 0.30f || x >= 0.70f) ? 1.0f : 0.0f;
        const float sidePanels = sideEffect * sideMask;

        // Center-column diagonal rainfall, with two opposing slopes.
        const float cx = (x - 0.35f) / 0.30f;
        const float centerMask = (x >= 0.40f && x <= 0.60f) ? 1.0f : 0.0f;
        const float rainPhase = wrap01(cycle / 0.58f);
        float rainfall = 0.0f;
        for (int lane = 0; lane < 2; ++lane) {
            const float t = wrap01(rainPhase * 1.18f + lane * 0.50f);
            const float headY = -0.18f + 1.36f * t;
            const float headX1 = 0.12f + 0.76f * t;
            const float headX2 = 0.88f - 0.76f * t;
            const float behind = headY - y;
            if (behind >= 0.0f && behind <= 0.48f) {
                const float tailX1 = headX1 - 0.76f * behind;
                const float tailX2 = headX2 + 0.76f * behind;
                const float tailShape = localClamp(1.0f - behind / 0.48f);
                const float line1 = centeredBand(cx - tailX1, 0.0f, 0.052f) *
                    tailShape * centerMask;
                const float line2 = centeredBand(cx - tailX2, 0.0f, 0.052f) *
                    tailShape * centerMask;
                const float head1 = centeredBand(cx - headX1, 0.0f, 0.075f) *
                    centeredBand(y - headY, 0.0f, 0.085f) * centerMask;
                const float head2 = centeredBand(cx - headX2, 0.0f, 0.075f) *
                    centeredBand(y - headY, 0.0f, 0.085f) * centerMask;
                rainfall = std::max(rainfall,
                    std::max(std::max(line1 * 0.92f, head1),
                             std::max(line2 * 0.92f, head2)));
            }
        }

        // Second center stage: two mirrored diamond outlines travel along
        // opposing diagonal paths. Broad edges and a restrained inner facet
        // keep the diamond silhouette readable on sparse LED matrices.
        const float diamondPhase = wrap01((cycle - 0.58f) / 0.42f);
        const float da = PI2 * diamondPhase;
        const float diamondX1 = 0.50f + 0.17f * std::sin(da);
        const float diamondY1 = 0.50f + 0.22f * std::cos(da);
        const float diamondX2 = 1.0f - diamondX1;
        const float diamondY2 = 1.0f - diamondY1;
        const float diamondWidth = 0.30f + 0.045f * std::sin(da + 0.7f);
        const float diamondHeight = 0.22f + 0.035f * std::cos(da + 0.7f);
        const auto diamondFacet = [&](float px, float py, float scale) {
            const float dx = std::fabs(px - 0.5f) / (diamondWidth * scale);
            const float dy = std::fabs(py - 0.5f) / (diamondHeight * scale);
            const float edge = dx + dy;
            const float outline = motionBand(edge - 1.0f, 0.22f);
            const float inner = motionBand(edge - 0.68f, 0.18f) * 0.38f;
            return std::max(outline, inner);
        };
        const float localCenterX = (x - 0.40f) / 0.20f;
        const float diamondA = diamondFacet(
            localCenterX - (diamondX1 - 0.5f), y - (diamondY1 - 0.5f), 1.0f);
        const float diamondB = diamondFacet(
            localCenterX - (diamondX2 - 0.5f), y - (diamondY2 - 0.5f), 0.82f);
        const float diagonalLink = centeredBand(
            (localCenterX - 0.5f) -
            0.42f * std::sin(da) * (y - 0.5f), 0.0f, 0.045f) * 0.42f;
        const float mirrorDiamond = std::max(
            std::max(diamondA, diamondB), diagonalLink) * centerMask;

        const float rainIn = smoothMotion(cycle / 0.07f);
        const float rainOut = 1.0f - smoothMotion((cycle - 0.49f) / 0.10f);
        const float rainWeight = rainIn * rainOut;
        const float diamondIn = smoothMotion((cycle - 0.56f) / 0.10f);
        const float diamondOut = 1.0f - smoothMotion((cycle - 0.90f) / 0.10f);
        const float diamondWeight = diamondIn * diamondOut;
        const float centerEffect = std::max(
            rainfall * rainWeight, mirrorDiamond * diamondWeight);

        // Spatial routing is exclusive: side columns only show Sliding
        // Panel Exchange; rainfall and mirrored diamonds stay in the center.
        if (x < 0.35f || x > 0.65f)
            return 0.025f + 0.975f * sidePanels;
        if (x >= 0.40f && x <= 0.60f)
            return 0.025f + 0.975f * centerEffect;
        return 0.025f;
    }
    case LedMotionPattern::DiamondChainRelay: { // Mirror Split Passage
        // Mirrored polygon walls part from the center, form a broad passage,
        // drift diagonally, then glide back through the center.
        const float p = wavePhase;
        const float open = 0.5f - 0.5f * std::cos(p);
        const float sway = 0.075f * std::sin(2.0f * p);
        const float halfGap = 0.075f + 0.285f * open;
        const float centerLine = 0.5f + sway + 0.075f * std::sin(p + y * PI2);
        const float leftWall = x - (centerLine - halfGap - 0.10f * (y - 0.5f));
        const float rightWall = x - (centerLine + halfGap + 0.10f * (y - 0.5f));
        const float wallWidth = rows <= 2u ? 0.15f : 0.068f;
        const float walls = std::max(centeredBand(leftWall, 0.0f, wallWidth),
                                     centeredBand(rightWall, 0.0f, wallWidth));
        const float lintel = centeredBand(y - (0.5f + 0.27f * std::sin(p + x * PI2 * 0.5f)),
            0.0f, rows <= 2u ? 0.16f : 0.065f) * (0.22f + 0.28f * open);
        return 0.025f + 0.975f * std::max(walls, lintel);
    }
    case LedMotionPattern::ShutterBloom: {
        // Multi-stage shutter bloom: four leaves open, rotate their diagonal
        // emphasis, then close with a soft elastic return. Integer harmonics
        // make the complete cycle meet without a phase discontinuity.
        const float p = wavePhase;
        const float open = 0.5f - 0.5f * std::cos(p);
        const float secondary = 0.5f - 0.5f * std::cos(2.0f * p + 0.55f);
        const float twist = 0.14f * std::sin(p) + 0.055f * std::sin(2.0f * p);
        const float ax = std::fabs(x - 0.5f), ay = std::fabs(y - 0.5f);
        const float leafCount = 1.0f + 0.10f * std::sin(2.0f * p);
        const float reachX = 0.095f + 0.34f * open + 0.055f * secondary;
        const float reachY = 0.095f + 0.29f * open + 0.045f * (1.0f - secondary);
        const float leafA = std::fabs(ax - reachX + twist * ay);
        const float leafB = std::fabs(ay - reachY - twist * ax);
        const float diagonal = std::fabs(ax * leafCount + ay -
            (0.13f + 0.43f * open + 0.035f * secondary));
        const float width = rows <= 2u ? 0.18f : 0.072f;
        return 0.025f + 0.975f * std::max(
            std::max(centeredBand(leafA, 0.0f, width),
                     centeredBand(leafB, 0.0f, width)),
            centeredBand(diagonal, 0.0f, width * 0.92f) * 0.76f);
    }
    case LedMotionPattern::WaveformBridge: { // Sliding Panel Exchange
        // Two broad rectangular panels travel on linked elliptical paths.
        // They slide diagonally, exchange upper/lower positions, then return
        // through the same smooth orbit with layered seams and soft panel fill.
        const float p = wavePhase;
        const float travelX = 0.235f * std::sin(p);
        const float travelY = 0.235f * std::cos(p);
        const float centerAX = 0.5f + travelX;
        const float centerAY = 0.5f - travelY;
        const float centerBX = 0.5f - travelX;
        const float centerBY = 0.5f + travelY;
        const float halfWidth = 0.335f + 0.018f * std::sin(2.0f * p);
        const float halfHeight = 0.205f + 0.014f * std::cos(2.0f * p);
        const float edgeWidth = rows <= 2u ? 0.17f : 0.060f;
        const auto panelShape = [&](float centerX, float centerY) {
            const float dx = std::fabs(x - centerX);
            const float dy = std::fabs(y - centerY);
            const float insideX = localClamp((halfWidth - dx) / edgeWidth);
            const float insideY = localClamp((halfHeight - dy) / edgeWidth);
            const float fill = insideX * insideY * 0.42f;
            const float edgeX = centeredBand(dx - halfWidth, 0.0f,
                edgeWidth * 0.72f) * insideY;
            const float edgeY = centeredBand(dy - halfHeight, 0.0f,
                edgeWidth * 0.72f) * insideX;
            const float seam = std::max(
                centeredBand(dx, 0.0f, rows <= 2u ? 0.13f : 0.042f) * insideY,
                centeredBand(dy, 0.0f, rows <= 2u ? 0.13f : 0.042f) * insideX
            ) * 0.30f;
            return std::max(fill, std::max(std::max(edgeX, edgeY), seam));
        };
        const float panelA = panelShape(centerAX, centerAY);
        const float panelB = panelShape(centerBX, centerBY);
        const float exchangeSeam = centeredBand(
            y - (0.5f + 0.055f * std::sin(p + x * PI2)),
            0.0f, rows <= 2u ? 0.15f : 0.048f) * 0.20f;
        return 0.025f + 0.975f * std::max(
            std::max(panelA, panelB), exchangeSeam);
    }
    case LedMotionPattern::GeometricFractalBloom: { // Folded Sweep
        // The main fold travels and exchanges crest/trough while its width,
        // tilt and a second offset fold evolve in a longer smooth variation.
        const float a = wavePhase;
        const float b = a + 1.30f + 0.16f * std::sin(a);
        const float shift = 0.19f * std::sin(a) + 0.055f * std::sin(2.0f * a);
        const float slope = 0.44f * std::cos(a) + 0.12f * std::sin(2.0f * a);
        const float u = x - 0.5f - shift;
        const float mainFold = 0.5f + slope * u +
            (0.16f + 0.055f * std::cos(a)) * std::sin(a) * (1.0f - 3.0f * u * u);
        const float secondaryShift = 0.13f * std::sin(b);
        const float secondary = 0.5f - (0.29f + 0.06f * std::cos(b)) *
            std::cos(b) * (x - 0.5f - secondaryShift) +
            0.07f * std::sin(b + u * 2.4f);
        const float width = rows <= 1u ? 0.33f : 0.102f;
        const float front = motionBand(y - mainFold, width);
        const float echo = motionBand(y - secondary, rows <= 1u ? 0.35f : 0.067f) * 0.52f;
        const float foldBridge = motionBand(y - (0.5f + 0.18f * std::sin(a + u * 2.8f)),
            rows <= 1u ? 0.30f : 0.075f) * 0.25f;
        return std::max(foldBridge, std::max(front, echo));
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
    case LedMotionPattern::LeftToRight:
    case LedMotionPattern::RightToLeft: {
        // Crisp, full-height matrix runner: narrow bright front plus a short
        // discrete tail. Avoid the broad feathered bands that blurred at distance.
        const bool reverse = pattern == LedMotionPattern::RightToLeft;
        const float travel = fract(phase);
        const float headX = reverse ? 1.08f - travel * 1.16f : -0.08f + travel * 1.16f;
        const float dx = reverse ? headX - x : x - headX;
        const float cellWidth = 1.0f / static_cast<float>(
            std::max<uint16_t>(1u, columns));
        const float head = clamp01(1.0f - std::fabs(dx) /
            std::max(0.035f, cellWidth * 0.72f));
        const float tailDistance = reverse ? x - headX : headX - x;
        const float tail = tailDistance > 0.0f && tailDistance < 0.20f
            ? 0.58f * (1.0f - tailDistance / 0.20f) : 0.0f;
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
        const float travel = multiAxisPosition;
        const float crossCurrent = std::sin(multiAxisWavePhase * 0.48f +
            multiAxisCrossPosition * PI2 * 0.62f);
        const float flow = 0.5f + 0.5f * std::sin(
            multiAxisWavePhase - travel * PI2 * 1.35f + crossCurrent * 0.24f);
        return 0.10f + 0.90f * smooth01(flow);
    }
    case LedMotionPattern::Wave: {
        // A wide traveling crest with a mild vertical bend, not a sharp
        // repeating stripe; the phase remains continuous across the canvas.
        const float travel = multiAxisPosition + 0.16f *
            std::sin(multiAxisCrossPosition * PI2);
        return 0.08f + 0.92f * (0.5f + 0.5f *
            std::sin(multiAxisWavePhase - travel * PI2 * 0.92f));
    }
    case LedMotionPattern::Diagonal: {
        const float d = fract(multiAxisMotionPhase - multiAxisPosition);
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
        const float distance = multiAxisReverseLeg
            ? (multiAxisPosition - multiAxisMotionPhase)
            : (multiAxisMotionPhase - multiAxisPosition);
        if (std::fabs(distance) < 0.025f)
            return 1.0f;
        if (distance >= 0.0f && distance < 0.30f)
            return 0.12f + 0.88f * (1.0f - distance / 0.30f);
        return 0.025f;
    }
    case LedMotionPattern::LaserWeld: {
        // A diagonal welding path with a hot core, molten trail and tiny sparks.
        const float path = multiAxisPosition;
        const float distance = multiAxisReverseLeg
            ? (path - multiAxisMotionPhase)
            : (multiAxisMotionPhase - path);
        if (std::fabs(distance) < 0.035f)
            return 1.0f;
        if (distance >= 0.0f && distance < 0.19f) {
            const float trail = 1.0f - distance / 0.19f;
            const float spark = fract(x * 37.0f + y * 19.0f + multiAxisMotionPhase * 11.0f);
            return spark > 0.88f ? 1.0f : 0.18f + 0.72f * trail;
        }
        return 0.025f;
    }
    case LedMotionPattern::MeteorShower: {
        // Three diagonal meteor lanes with a bright head and fading tail.
        const float lane = fract(multiAxisCrossPosition * 3.0f);
        const float head = fract(multiAxisMotionPhase * 1.35f +
            std::floor(multiAxisCrossPosition * 3.0f) * 0.31f);
        const float d = multiAxisReverseLeg
            ? fract(multiAxisPosition * 0.82f - head)
            : fract(head - multiAxisPosition * 0.82f);
        const float tail = d < 0.34f ? 1.0f - d / 0.34f : 0.0f;
        const float sparkle = 0.82f + 0.18f * std::sin(multiAxisWavePhase * 2.0f + lane * PI2);
        return 0.025f + 0.975f * tail * sparkle;
    }
    case LedMotionPattern::CometChase: {
        // Two comet heads chase around the strip with unequal tail lengths.
        const float a = multiAxisReverseLeg
            ? fract(multiAxisPosition - multiAxisMotionPhase)
            : fract(multiAxisMotionPhase - multiAxisPosition);
        const float b = multiAxisReverseLeg
            ? fract(multiAxisPosition - multiAxisMotionPhase + 0.5f)
            : fract(multiAxisMotionPhase - multiAxisPosition + 0.5f);
        const float ta = a < 0.30f ? 1.0f - a / 0.30f : 0.0f;
        const float tb = b < 0.18f ? 1.0f - b / 0.18f : 0.0f;
        return 0.025f + 0.975f * std::max(ta, tb * 0.78f);
    }
    case LedMotionPattern::KnightScanner: {
        // A single scanner bar travels to each end and reverses smoothly.
        const float travel = phase < 0.5f ? phase * 2.0f : 2.0f - phase * 2.0f;
        const float distance = std::fabs(multiAxisPosition - travel);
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
        const float column = std::floor(multiAxisCrossPosition * 8.0f);
        const float stream = fract(multiAxisPosition * 2.6f -
            multiAxisMotionPhase * (1.1f + fract(column * 0.37f)));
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
        // DIAMOND EXPANSION PULSE: one broad diamond grows from the center,
        // reaches the canvas edges, then contracts along the same clean path.
        const float px = std::fabs(x - 0.5f) * aspectScaleX;
        const float py = std::fabs(y - 0.5f) * aspectScaleY;
        const float distance = px + py;
        const float expansion = 0.5f - 0.5f * std::cos(wavePhase);
        const float radius = 0.035f + 0.455f * expansion;
        const float cellScale = static_cast<float>(
            std::max<uint16_t>(1u, std::max(columns, rows)));
        const float lineWidth = std::max(0.018f, 1.25f / cellScale);
        const float outline = clamp01(1.0f -
            std::fabs(distance - radius) / lineWidth);
        const float innerFill = clamp01((radius - distance) /
            std::max(0.025f, lineWidth * 1.8f)) * 0.22f;
        return std::max(outline, innerFill);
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
        // STARBURST FOLDING: each blade is assembled cell-by-cell from its
        // hub to a moving tip. Alternate blades lag, then fold back to center.
        const float px = (x - 0.5f) * aspectScaleX;
        const float py = (y - 0.5f) * aspectScaleY;
        const float radius = std::sqrt(px * px + py * py);
        const float angle = std::atan2(py, px);
        const float matrixScale = static_cast<float>(
            std::max<uint16_t>(1u, std::max(columns, rows)));
        float result = 0.0f;
        for (int blade = 0; blade < 8; ++blade) {
            const float direction = static_cast<float>(blade) * (PI2 / 8.0f);
            const float lag = (blade & 1) ? 0.13f : 0.0f;
            const float localPhase = wrap01(phase + lag);
            const float open = localPhase < 0.5f
                ? smoothEase(localPhase * 2.0f)
                : 1.0f - smoothEase((localPhase - 0.5f) * 2.0f);
            const float delta = std::fabs(std::atan2(
                std::sin(angle - direction), std::cos(angle - direction)));
            const float along = radius * std::cos(delta);
            const float across = radius * std::sin(delta);
            const float tip = 0.08f + 0.62f * open;
            const float bladeWidth = 0.035f + 0.018f * open;
            const float cellAlong = clamp01((tip - along) * matrixScale * 0.8f + 0.5f);
            const float cellAcross = clamp01((bladeWidth - across) * matrixScale * 0.75f + 0.5f);
            const float hubCut = clamp01((along - 0.045f) * matrixScale + 0.5f);
            result = std::max(result, cellAlong * cellAcross * hubCut);
        }
        return std::max(result, clamp01(1.0f - radius * 14.0f) * 0.5f);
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
        // DIAMOND WAVE CASCADE: four clear diamond contours expand and
        // contract in a staggered sequence, creating a flowing outward wave.
        const float px = std::fabs(x - 0.5f) * aspectScaleX;
        const float py = std::fabs(y - 0.5f) * aspectScaleY;
        const float distance = px + py;
        const float cellScale = static_cast<float>(
            std::max<uint16_t>(1u, std::max(columns, rows)));
        const float lineWidth = std::max(0.018f, 1.3f / cellScale);
        float cascade = 0.0f;
        for (int wave = 0; wave < 4; ++wave) {
            const float offset = static_cast<float>(wave) * (PI2 / 4.0f);
            const float expansion = 0.5f - 0.5f *
                std::cos(wavePhase - offset);
            const float radius = 0.035f + 0.455f * expansion;
            const float outline = clamp01(1.0f -
                std::fabs(distance - radius) / lineWidth);
            cascade = std::max(cascade,
                outline * (1.0f - static_cast<float>(wave) * 0.08f));
        }
        return cascade;
    }

    case LedMotionPattern::WSlide: case LedMotionPattern::WScroll:
    case LedMotionPattern::WWipe: case LedMotionPattern::WMirror:
    case LedMotionPattern::BracketSlide: case LedMotionPattern::BracketScroll:
    case LedMotionPattern::BracketWipe: case LedMotionPattern::BracketMirror:
    case LedMotionPattern::FrameSlide: case LedMotionPattern::FrameScroll:
    case LedMotionPattern::FrameWipe: case LedMotionPattern::FrameMirror:
    case LedMotionPattern::DiamondSlide: case LedMotionPattern::DiamondScroll:
    case LedMotionPattern::DiamondWipe: case LedMotionPattern::DiamondMirror: {
        // Each panel owns a complete, independent geometric field. Motion is
        // evaluated in that panel's local LED grid; no shared-canvas centering,
        // diagonal orbit, vertical drift or texture-like 2-axis sampling.
        int shape = -1; // 0=W, 1=X, 2=frame [], 3=diamond
        int mode = -1;  // 0=slide, 1=scroll, 2=wipe, 3=mirror
        switch (pattern) {
        case LedMotionPattern::WSlide: shape=0; mode=0; break;
        case LedMotionPattern::WScroll: shape=0; mode=1; break;
        case LedMotionPattern::WWipe: shape=0; mode=2; break;
        case LedMotionPattern::WMirror: shape=0; mode=3; break;
        case LedMotionPattern::BracketSlide: shape=1; mode=0; break;
        case LedMotionPattern::BracketScroll: shape=1; mode=1; break;
        case LedMotionPattern::BracketWipe: shape=1; mode=2; break;
        case LedMotionPattern::BracketMirror: shape=1; mode=3; break;
        case LedMotionPattern::FrameSlide: shape=2; mode=0; break;
        case LedMotionPattern::FrameScroll: shape=2; mode=1; break;
        case LedMotionPattern::FrameWipe: shape=2; mode=2; break;
        case LedMotionPattern::FrameMirror: shape=2; mode=3; break;
        case LedMotionPattern::DiamondSlide: shape=3; mode=0; break;
        case LedMotionPattern::DiamondScroll: shape=3; mode=1; break;
        case LedMotionPattern::DiamondWipe: shape=3; mode=2; break;
        case LedMotionPattern::DiamondMirror: shape=3; mode=3; break;
        default: return 0.025f;
        }

        const float cols = static_cast<float>(std::max<uint16_t>(1u, columns));
        const float rws = static_cast<float>(std::max<uint16_t>(1u, rows));
        const float cellX = 1.0f / cols;
        const float cellY = 1.0f / rws;
        const float cellDiagonal = std::sqrt(cellX * cellX + cellY * cellY);
        // Keep the stroke close to one LED cell. No broad feather or glow:
        // the shape must read as a crisp matrix drawing from a distance.
        const float stroke = std::max(0.006f, cellDiagonal * 0.48f);

        const auto segmentDistance = [&](float px, float py,
            float ax, float ay, float bx, float by) {
            const float vx = bx - ax, vy = by - ay;
            const float wx = px - ax, wy = py - ay;
            const float len = vx * vx + vy * vy;
            const float t = len > 0.000001f
                ? clamp01((wx * vx + wy * vy) / len) : 0.0f;
            const float ex = px - (ax + t * vx);
            const float ey = py - (ay + t * vy);
            return std::sqrt(ex * ex + ey * ey);
        };

        const auto sourceShape = [&](float px, float py) {
            float distance = 1.0f;
            if (shape == 0) {
                // Broad W uses almost the entire panel width and height.
                distance = std::min(std::min(
                    segmentDistance(px,py,0.035f,0.10f,0.27f,0.90f),
                    segmentDistance(px,py,0.27f,0.90f,0.50f,0.10f)),
                    std::min(
                    segmentDistance(px,py,0.50f,0.10f,0.73f,0.90f),
                    segmentDistance(px,py,0.73f,0.90f,0.965f,0.10f)));
            } else if (shape == 1) {
                // X spans the panel, rather than being a small central glyph.
                distance = std::min(
                    segmentDistance(px,py,0.035f,0.035f,0.965f,0.965f),
                    segmentDistance(px,py,0.965f,0.035f,0.035f,0.965f));
            } else if (shape == 2) {
                // Open rectangular frame reaches close to all four panel edges.
                distance = std::min(std::min(
                    segmentDistance(px,py,0.045f,0.08f,0.045f,0.92f),
                    segmentDistance(px,py,0.045f,0.08f,0.34f,0.08f)),
                    std::min(std::min(
                    segmentDistance(px,py,0.045f,0.92f,0.34f,0.92f),
                    segmentDistance(px,py,0.955f,0.08f,0.955f,0.92f)),
                    std::min(
                    segmentDistance(px,py,0.955f,0.08f,0.66f,0.08f),
                    segmentDistance(px,py,0.955f,0.92f,0.66f,0.92f))));
            } else {
                // Diamond nearly fills the panel, with four clean straight sides.
                distance = std::min(std::min(
                    segmentDistance(px,py,0.50f,0.035f,0.965f,0.50f),
                    segmentDistance(px,py,0.965f,0.50f,0.50f,0.965f)),
                    std::min(
                    segmentDistance(px,py,0.50f,0.965f,0.035f,0.50f),
                    segmentDistance(px,py,0.035f,0.50f,0.50f,0.035f)));
            }
            return distance <= stroke ? 1.0f : 0.025f;
        };

        const auto fract = [](float value) {
            return value - std::floor(value);
        };
        const float p = fract(phase);
        const float triangle = 1.0f - std::fabs(2.0f * p - 1.0f);
        float sampleX = x;
        float sampleY = y;
        float reveal = 1.0f;

        if (mode == 0) {
            // SLIDE: translate the complete shape horizontally and return.
            // Vertical position and geometry are unchanged for the full cycle.
            const float offset = (triangle - 0.5f) * 0.34f;
            sampleX = x - offset;
        } else if (mode == 1) {
            // SCROLL: continuous left-to-right horizontal wrap. Unlike Slide,
            // the pattern does not reverse at the panel edge.
            sampleX = fract(x - p);
        } else if (mode == 2) {
            // WIPE: five complete directional legs in one long cycle:
            // left-to-right, right-to-left, center-out, edge-to-center,
            // then a smooth ping-pong leg. Every leg starts from a fully
            // concealed canvas and reaches full reveal before changing.
            const float legClock = p * 5.0f;
            const int leg = std::min(4, static_cast<int>(std::floor(legClock)));
            const float legProgress = fract(legClock);
            float front = legProgress;
            bool fromCenter = false;
            bool fromEdges = false;
            if (leg == 1) front = 1.0f - legProgress;
            else if (leg == 2) fromCenter = true;
            else if (leg == 3) fromEdges = true;
            else if (leg == 4) front = 1.0f - legProgress;
            const float frontColumn = std::floor(front * cols) / cols;
            const float edgeWidth = std::max(cellX * 0.60f, 0.004f);
            if (fromCenter)
                reveal = std::fabs(x - 0.5f) <= frontColumn * 0.5f + edgeWidth ? 1.0f : 0.025f;
            else if (fromEdges)
                reveal = (x <= frontColumn * 0.5f + edgeWidth || x >= 1.0f - frontColumn * 0.5f - edgeWidth) ? 1.0f : 0.025f;
            else
                reveal = (leg == 1 || leg == 4) ? (x >= 1.0f - frontColumn - edgeWidth ? 1.0f : 0.025f)
                    : (x <= frontColumn + edgeWidth ? 1.0f : 0.025f);
        } else {
            // MIRROR: fixed vertical mirror axis, never rotates. The two
            // halves reflect toward/away from the center in sync while Y stays
            // unchanged. The fold line is always vertical in panel-local space.
            const float foldTravel = 0.18f * triangle;
            const float localX = std::fabs(x - 0.5f);
            sampleX = 0.5f + std::max(0.0f, localX - foldTravel);
        }

        const float glyph = sourceShape(sampleX, sampleY);
        return reveal <= 0.025f ? 0.025f : glyph;
    }

    case LedMotionPattern::RocketWipe:
    case LedMotionPattern::RocketBounce:
    case LedMotionPattern::RocketChase:
    case LedMotionPattern::RocketConvoy: {
        // Preserve the user's exact 5-row aircraft-like matrix silhouette:
        // solid body cells with two long, dotted propulsion lanes behind it.
        // No pointed nose, fins, or conventional rocket icon geometry.
        const float p=phase-std::floor(phase);
        const float smooth=p*p*(3.0f-2.0f*p);
        float lead=-0.38f+1.76f*p,dir=1.0f;
        int count=1;
        float spacing=0.0f;
        if(pattern==LedMotionPattern::RocketBounce){
            if(p<0.5f) lead=-0.34f+1.68f*(smooth*2.0f);
            else {const float q=(p-0.5f)*2.0f;lead=1.34f-1.68f*(q*q*(3.0f-2.0f*q));dir=-1.0f;}
        } else if(pattern==LedMotionPattern::RocketChase){count=3;spacing=0.40f;}
        else if(pattern==LedMotionPattern::RocketConvoy){count=4;spacing=0.48f;}
        const float matrixW=0.88f, matrixH=matrixW*(5.0f/18.0f);
        const float cellW=matrixW/18.0f, cellH=matrixH/5.0f;
        float result=0.025f;
        for(int n=0;n<count;++n){
            const float cx=lead-static_cast<float>(n)*spacing;
            const float left=cx-matrixW*0.5f;
            const float localX=(x-left)/cellW;
            const float localY=(y-0.5f+matrixH*0.5f)/cellH;
            const int col=static_cast<int>(std::floor(localX));
            const int row=static_cast<int>(std::floor(localY));
            if(col<0||col>=18||row<0||row>=5) continue;
            // Reverse the whole silhouette when the aircraft travels left,
            // keeping both propulsion lanes trailing behind its direction.
            const int c=(dir<0.0f)?17-col:col;
            bool body=false,propulsion=false;
            // 18x5 aircraft-like rocket: pointed nose, swept wings,
            // central fuselage and two separate dotted booster trails.
            if(row==0) body=(c>=13&&c<=15);
            else if(row==1){propulsion=(c>=0&&c<=8&&(c%2)==0);body=(c>=9&&c<=16);}
            else if(row==2) body=(c>=5&&c<=17);
            else if(row==3){propulsion=(c>=0&&c<=8&&(c%2)==0);body=(c>=9&&c<=16);}
            else if(row==4) body=(c>=13&&c<=15);
            const float cellCenterX=left+(col+0.5f)*cellW;
            const float cellCenterY=0.5f-matrixH*0.5f+(row+0.5f)*cellH;
            const float inside=(std::fabs(x-cellCenterX)<=cellW*0.48f&&std::fabs(y-cellCenterY)<=cellH*0.48f)?1.0f:0.0f;
            const float value=inside*(body?0.94f:(propulsion?0.58f:0.0f));
            result=std::max(result,value);
        }
        return clamp01(result);
    }

    case LedMotionPattern::MultiSourceRipple:
    case LedMotionPattern::ChevronDoubleRunner: {
        const float radiusA=0.035f+0.43f*(0.5f-0.5f*std::cos(wavePhase));
        const float radiusB=0.035f+0.43f*(0.5f-0.5f*std::cos(wavePhase+PI2*0.5f));
        const float width=std::max(0.022f,1.35f/static_cast<float>(std::max<uint16_t>(columns,rows)));
        const float da=std::sqrt((x-0.27f)*(x-0.27f)+(y-0.5f)*(y-0.5f));
        const float db=std::sqrt((x-0.73f)*(x-0.73f)+(y-0.5f)*(y-0.5f));
        return std::max(motionBand(da-radiusA,width),motionBand(db-radiusB,width));
    }
    case LedMotionPattern::RectangularRipple:
    case LedMotionPattern::ChevronTripleRunner: {
        const float radius=0.025f+0.475f*(0.5f-0.5f*std::cos(wavePhase));
        const float distance=std::max(std::fabs(x-0.5f),std::fabs(y-0.5f));
        const float width=std::max(0.018f,1.2f/static_cast<float>(std::max<uint16_t>(columns,rows)));
        return motionBand(distance-radius,width);
    }
    case LedMotionPattern::DiagonalInterference:
    case LedMotionPattern::ChevronDoubleOpposingPair: {
        const float a=std::sin((x+y)*PI2*3.5f-wavePhase);
        const float b=std::sin((x-y)*PI2*3.5f+wavePhase);
        return std::max(motionBand(a,0.24f),motionBand(b,0.24f));
    }
    case LedMotionPattern::ParallelRippleTrain:
    case LedMotionPattern::ChevronTripleOpposingPair: {
        // Four separate wavefronts advance diagonally across the shared matrix.
        float result=0.0f;
        const float width=std::max(0.035f,1.5f/static_cast<float>(std::max<uint16_t>(columns,rows)));
        for(int lane=0;lane<4;++lane){
            const float offset=static_cast<float>(lane)*0.245f;
            const float front=wrap01(phase*0.82f+offset);
            const float projected=x*0.64f+y*0.36f;
            const float distance=std::fabs(wrap01(projected-front+0.5f)-0.5f);
            const float wave=motionBand(distance,width);
            const float tail=motionBand(distance-width*2.2f,width*2.6f)*0.28f;
            result=std::max(result,wave+tail);
        }
        return result;
    }
    case LedMotionPattern::CrossRipple:
    case LedMotionPattern::ChevronFadeTrail: {
        const float radius=0.025f+0.45f*(0.5f-0.5f*std::cos(wavePhase));
        const float dx=std::fabs(x-0.5f),dy=std::fabs(y-0.5f);
        const float width=std::max(0.02f,1.25f/static_cast<float>(std::max<uint16_t>(columns,rows)));
        return std::max(motionBand(dx-radius,width),motionBand(dy-radius,width));
    }
    case LedMotionPattern::BoundaryReboundRipple:
    case LedMotionPattern::ChevronDelayedCascade: {
        const float radius=0.02f+0.94f*(0.5f-0.5f*std::cos(wavePhase));
        const float d1=std::sqrt(x*x+(y-0.5f)*(y-0.5f));
        const float d2=std::sqrt((1.0f-x)*(1.0f-x)+(y-0.5f)*(y-0.5f));
        const float width=std::max(0.022f,1.3f/static_cast<float>(std::max<uint16_t>(columns,rows)));
        return std::max(motionBand(d1-radius,width),motionBand(d2-radius,width)*0.88f);
    }
    case LedMotionPattern::CascadingRippleField:
    case LedMotionPattern::ChevronCascade:
    case LedMotionPattern::ChevronTeleportBurst: {
        const float width=std::max(0.022f,1.3f/static_cast<float>(std::max<uint16_t>(columns,rows)));
        float result=0.0f;
        for(int source=0;source<3;++source){
            const float offset=static_cast<float>(source)*0.3333333f;
            const float radius=0.025f+0.43f*(0.5f-0.5f*std::cos(PI2*(phase+offset)));
            const float cy=0.22f+0.28f*static_cast<float>(source);
            const float d=std::sqrt((x-0.5f)*(x-0.5f)+(y-cy)*(y-cy));
            result=std::max(result,motionBand(d-radius,width));
        }
        return result;
    }
    case LedMotionPattern::AccordionFold: {
        // A traveling crease crosses the shared canvas and alternates fold faces.
        const float travel=0.5f-0.5f*std::cos(wavePhase);
        const float projection=x*0.78f+y*0.22f;
        const float crease=0.08f+0.84f*travel;
        const float distance=std::fabs(projection-crease);
        const float width=std::max(0.03f,1.4f/static_cast<float>(std::max<uint16_t>(columns,rows)));
        const float edge=motionBand(distance,width);
        const float face=0.5f+0.5f*std::cos((projection-crease)*PI2*4.0f+wavePhase);
        const float movingFace=motionBand(projection-crease,width*5.0f)*(0.35f+0.65f*face);
        return std::max(edge,movingFace);
    }
    case LedMotionPattern::BookFold:
    case LedMotionPattern::ChevronSpiralVortex: {
        const float fold=0.5f-0.5f*std::cos(wavePhase);
        const float hinge=std::fabs(x-0.5f);
        const float wingEdge=0.02f+0.46f*fold;
        const float width=std::max(0.025f,1.35f/static_cast<float>(std::max<uint16_t>(columns,rows)));
        const float crease=motionBand(hinge-wingEdge,width);
        const float spine=motionBand(hinge,width*0.75f);
        const float light=0.58f+0.42f*std::cos((y-0.5f)*PI2+wavePhase);
        return std::max(crease,spine*light);
    }
    case LedMotionPattern::DiagonalHingeFold: {
        const float fold=0.5f-0.5f*std::cos(wavePhase);
        const float projection=(x+y)*0.5f;
        const float crease=0.04f+0.92f*fold;
        const float width=std::max(0.025f,1.35f/static_cast<float>(std::max<uint16_t>(columns,rows)));
        return motionBand(projection-crease,width);
    }
    case LedMotionPattern::AlternatingTileFold:
        // Retired Matrix Rain slot. Keep its numeric ID/profile compatibility,
        // but route it to a distinct moving ribbon instead of the failed rain.
        return motionBand(y - (0.5f + 0.34f * std::sin(wavePhase + x * PI2)), 0.11f);
    case LedMotionPattern::RibbonSweepTransit: {
        // PIXEL WATERWHEEL: six broad paddles rotate around a fixed axle.
        // The angular field is periodic, so the last frame meets the first
        // without a reset or a direction snap.
        const float px = (x - 0.5f) * aspectScaleX;
        const float py = (y - 0.5f) * aspectScaleY;
        float result = 0.0f;
        for (int blade = 0; blade < 6; ++blade) {
            const float a = wavePhase + static_cast<float>(blade) * (PI2 / 6.0f);
            const float c = std::cos(a), s = std::sin(a);
            const float radial = px * c + py * s;
            const float tangent = -px * s + py * c;
            const float paddle = motionBand(radial - 0.285f, 0.155f) *
                motionBand(tangent, 0.060f);
            const float spoke = motionBand(tangent, 0.024f) *
                motionBand(radial - 0.105f, 0.085f);
            result = std::max(result, std::max(paddle, spoke * 0.72f));
        }
        const float hub = motionBand(std::sqrt(px * px + py * py), 0.075f);
        return std::max(result, hub);
    }
    case LedMotionPattern::SineCrossingCurrents: {
        // FRACTAL TREE GROWTH: branch tiers unfold from the trunk and retract
        // in reverse order. Cosine easing makes both ends of the growth cycle
        // stationary rather than abruptly switching between tree states.
        struct Branch { float x1, y1, x2, y2; int depth; };
        static const Branch branches[15] = {
            {0.50f,0.94f,0.50f,0.62f,0},
            {0.50f,0.62f,0.29f,0.43f,1}, {0.50f,0.62f,0.71f,0.43f,1},
            {0.29f,0.43f,0.18f,0.24f,2}, {0.29f,0.43f,0.39f,0.22f,2},
            {0.71f,0.43f,0.61f,0.22f,2}, {0.71f,0.43f,0.82f,0.24f,2},
            {0.18f,0.24f,0.10f,0.10f,3}, {0.18f,0.24f,0.23f,0.08f,3},
            {0.39f,0.22f,0.33f,0.06f,3}, {0.39f,0.22f,0.47f,0.08f,3},
            {0.61f,0.22f,0.53f,0.08f,3}, {0.61f,0.22f,0.67f,0.06f,3},
            {0.82f,0.24f,0.77f,0.08f,3}, {0.82f,0.24f,0.90f,0.10f,3}
        };
        const float growth = 0.5f - 0.5f * std::cos(wavePhase);
        const float sx = static_cast<float>(std::max<uint16_t>(1u, columns));
        const float sy = static_cast<float>(std::max<uint16_t>(1u, rows));
        const auto segmentDistance = [&](float ax, float ay, float bx, float by) {
            const float vx = (bx - ax) * sx, vy = (by - ay) * sy;
            const float wx = (x - ax) * sx, wy = (y - ay) * sy;
            const float len2 = std::max(0.0001f, vx * vx + vy * vy);
            const float t = localClamp((wx * vx + wy * vy) / len2);
            const float dx = wx - t * vx, dy = wy - t * vy;
            return std::sqrt(dx * dx + dy * dy);
        };
        float result = 0.0f;
        const float width = 0.72f;
        for (int i = 0; i < 15; ++i) {
            const Branch& b = branches[i];
            const float start = static_cast<float>(b.depth) * 0.19f;
            const float reveal = smoothMotion((growth - start) / 0.25f);
            if (reveal <= 0.001f) continue;
            const float ex = b.x1 + (b.x2 - b.x1) * reveal;
            const float ey = b.y1 + (b.y2 - b.y1) * reveal;
            const float d = segmentDistance(b.x1, b.y1, ex, ey);
            result = std::max(result, motionBand(d, width) * (0.72f + 0.28f * reveal));
        }
        return result;
    }
    case LedMotionPattern::PixelStaircaseMarch: {
        // PIXEL TIDAL CURRENT: three broad counter-flowing lanes. Their
        // curved crests travel continuously through the shared canvas and
        // exchange strength without hard phase boundaries.
        const float cols = static_cast<float>(std::max<uint16_t>(1u, columns));
        const float rowsF = static_cast<float>(std::max<uint16_t>(1u, rows));
        float result = 0.0f;
        for (int lane = 0; lane < 3; ++lane) {
            const float laneId = static_cast<float>(lane);
            const float direction = (lane == 1) ? -1.0f : 1.0f;
            const float center = 0.18f + laneId * 0.32f +
                0.045f * std::sin(x * PI2 * 1.35f + wavePhase * direction + laneId * 1.7f);
            const float laneWidth = std::max(0.055f, 1.65f / rowsF);
            const float band = motionBand(y - center, laneWidth);
            const float crestPhase = x * PI2 * 2.25f - wavePhase * direction + laneId * PI2 / 3.0f;
            const float crest = 0.5f + 0.5f * std::cos(crestPhase);
            const float packets = 0.24f + 0.76f * crest * crest * crest;
            const float shoulder = 0.18f * motionBand(y - (center + 0.075f * std::sin(crestPhase)), laneWidth * 1.65f);
            result = std::max(result, band * packets + shoulder);
        }
        (void)cols;
        return localClamp(result);
    }
    case LedMotionPattern::OrbitBeaconRelay: {
        // MOLECULAR BOND EXCHANGE: seven fixed atoms retain their positions
        // while bonds trade between a ring and alternating cross-links.
        // Both bond families fade through one another on a closed sinusoidal
        // cycle; no topology change occurs in a single frame.
        const float sx = static_cast<float>(std::max<uint16_t>(1u, columns));
        const float sy = static_cast<float>(std::max<uint16_t>(1u, rows));
        const float atomX[7] = {0.50f,0.50f,0.76f,0.88f,0.50f,0.12f,0.24f};
        const float atomY[7] = {0.50f,0.16f,0.34f,0.66f,0.84f,0.66f,0.34f};
        const auto lineDistance = [&](int ia, int ib) {
            const float ax=atomX[ia], ay=atomY[ia], bx=atomX[ib], by=atomY[ib];
            const float vx=(bx-ax)*sx, vy=(by-ay)*sy;
            const float wx=(x-ax)*sx, wy=(y-ay)*sy;
            const float t=localClamp((wx*vx+wy*vy)/std::max(0.0001f,vx*vx+vy*vy));
            const float dx=wx-t*vx, dy=wy-t*vy;
            return std::sqrt(dx*dx+dy*dy);
        };
        const float exchange = 0.5f + 0.5f * std::cos(wavePhase);
        const float ringWeight = 0.18f + 0.82f * exchange;
        const float spokeWeight = 1.0f - 0.82f * exchange;
        const float bondWidth = 0.62f;
        float result = 0.0f;
        for (int i=1;i<7;++i) {
            const int next = (i==6)?1:i+1;
            result = std::max(result, motionBand(lineDistance(i,next),bondWidth)*ringWeight);
        }
        const int linksA[3] = {1,3,5};
        const int linksB[3] = {2,4,6};
        for (int i=0;i<3;++i) {
            result = std::max(result, motionBand(lineDistance(0,linksA[i]),bondWidth)*spokeWeight);
            result = std::max(result, motionBand(lineDistance(0,linksB[i]),bondWidth)*(1.0f-spokeWeight*0.35f));
        }
        for (int i=0;i<7;++i) {
            const float dx=(x-atomX[i])*sx, dy=(y-atomY[i])*sy;
            const float atom=motionBand(std::sqrt(dx*dx+dy*dy),1.05f);
            result=std::max(result,atom*(i==0?1.0f:0.82f));
        }
        return result;
    }
    case LedMotionPattern::TwinGatePassage: {
        // KNIGHT'S TOUR MARCH: a single bright cell follows a closed 64-square
        // knight tour. Smooth interpolation between each L-move and a short
        // fading trail make the route legible without teleporting at corners.
        static const int8_t tour[64][2] = {
            {0,0},{1,2},{2,0},{0,1},{1,3},{0,5},{1,7},{3,6},
            {5,7},{7,6},{6,4},{7,2},{6,0},{4,1},{6,2},{7,0},
            {5,1},{3,0},{1,1},{0,3},{1,5},{0,7},{2,6},{4,7},
            {6,6},{7,4},{5,5},{6,7},{7,5},{6,3},{7,1},{5,0},
            {3,1},{1,0},{2,2},{4,3},{2,4},{4,5},{3,7},{1,6},
            {0,4},{2,5},{0,6},{2,7},{4,6},{3,4},{5,3},{3,2},
            {4,0},{6,1},{7,3},{5,2},{3,3},{5,4},{4,2},{2,3},
            {4,4},{6,5},{7,7},{5,6},{3,5},{1,4},{0,2},{2,1}
        };
        const float sx=static_cast<float>(std::max<uint16_t>(1u,columns));
        const float sy=static_cast<float>(std::max<uint16_t>(1u,rows));
        const auto tourPosition = [&](float clock, float& px, float& py) {
            const float q = wrap01(clock) * 64.0f;
            const int index = static_cast<int>(std::floor(q)) & 63;
            const int next = (index + 1) & 63;
            const float t = q - std::floor(q);
            const float dx = static_cast<float>(tour[next][0] - tour[index][0]);
            const float dy = static_cast<float>(tour[next][1] - tour[index][1]);
            // Each move is drawn as a real two-leg L, not a diagonal shortcut.
            // Alternate which leg leads to avoid a repeated visual bias.
            const bool xFirst = (std::fabs(dx) == 1.0f) == ((index & 1) == 0);
            float stepX = 0.0f, stepY = 0.0f;
            if (t < 0.5f) {
                const float leg = smoothMotion(t * 2.0f);
                if (xFirst) stepX = (std::fabs(dx) == 1.0f ? dx : 0.0f) * leg;
                else stepY = (std::fabs(dy) == 1.0f ? dy : 0.0f) * leg;
            } else {
                const float leg = smoothMotion((t - 0.5f) * 2.0f);
                if (xFirst) {
                    stepX = (std::fabs(dx) == 1.0f ? dx : 0.0f);
                    stepY = (std::fabs(dy) == 2.0f ? dy : 0.0f) * leg;
                } else {
                    stepY = (std::fabs(dy) == 1.0f ? dy : 0.0f);
                    stepX = (std::fabs(dx) == 2.0f ? dx : 0.0f) * leg;
                }
            }
            px = (static_cast<float>(tour[index][0]) + stepX + 0.5f) / 8.0f;
            py = (static_cast<float>(tour[index][1]) + stepY + 0.5f) / 8.0f;
        };
        float hx=0.0f,hy=0.0f;
        tourPosition(phase,hx,hy);
        const float dx=(x-hx)*sx, dy=(y-hy)*sy;
        float result=motionBand(std::sqrt(dx*dx+dy*dy),1.85f);
        // Keep a distinct trail on the previous visited squares. Sampling
        // whole tour steps makes progress obvious even on sparse LED grids.
        for(int tail=1;tail<=7;++tail){
            float tx=0.0f,ty=0.0f;
            tourPosition(phase-static_cast<float>(tail)/64.0f,tx,ty);
            const float ddx=(x-tx)*sx, ddy=(y-ty)*sy;
            const float fade=1.0f-static_cast<float>(tail)*0.105f;
            result=std::max(result,motionBand(std::sqrt(ddx*ddx+ddy*ddy),1.35f)*fade);
        }
        return result;
    }
    case LedMotionPattern::DiagonalFlipCurrent: {
        // FALLING LEAF DRIFT: three tapered leaf silhouettes float downward
        // on curved paths. Each leaf fades fully at the loop seam, so its
        // return to the top is invisible and the cycle remains seamless.
        const float sx=static_cast<float>(std::max<uint16_t>(1u,columns));
        const float sy=static_cast<float>(std::max<uint16_t>(1u,rows));
        float result=0.0f;
        for(int leaf=0;leaf<3;++leaf){
            const float offset=static_cast<float>(leaf)/3.0f;
            const float p=wrap01(phase+offset);
            const float cx=0.5f+0.29f*std::sin(p*PI2+offset*2.1f);
            const float cy=0.08f+0.84f*p;
            const float angle=0.48f*std::sin(p*PI2+offset*1.7f)+
                0.16f*std::cos(p*PI2*2.0f+offset);
            const float c=std::cos(angle),s=std::sin(angle);
            const float dx=(x-cx)*sx,dy=(y-cy)*sy;
            const float u=dx*c+dy*s;
            const float v=-dx*s+dy*c;
            const float along=std::fabs(v);
            // Enlarge both axes in LED-cell units so the leaf silhouette
            // remains readable on compact 24x7 and similarly sparse matrices.
            const float halfLength=std::max(2.0f,sy*0.28f);
            const float taper=std::max(0.0f,1.0f-along/halfLength);
            const float halfWidth=std::max(1.20f,sx*0.10f)*taper;
            const float body=motionBand(u,halfWidth)*motionBand(along-halfLength*0.48f,halfLength*0.54f);
            const float vein=motionBand(u,0.42f)*motionBand(along-halfLength*0.48f,halfLength*0.50f)*0.62f;
            const float fade=std::sin(3.14159265f*p);
            result=std::max(result,(std::max(body,vein))*fade*fade);
        }
        return result;
    }
    case LedMotionPattern::ZipperFold: {
        const float travel=0.5f-0.5f*std::cos(wavePhase);
        const float left=0.5f-0.48f*travel,right=0.5f+0.48f*travel;
        const float teeth=std::fabs(std::sin(y*PI2*7.0f));
        const float width=std::max(0.025f,1.4f/static_cast<float>(std::max<uint16_t>(columns,rows)));
        return std::max(motionBand(x-left,width)*(0.58f+0.42f*teeth),
                        motionBand(x-right,width)*(0.58f+0.42f*teeth));
    }
    case LedMotionPattern::PleatedFold: {
        const float projection=(x*0.72f+y*0.28f)*PI2*5.0f;
        const float pleat=std::fabs(std::sin(projection+wavePhase));
        const float width=std::max(0.09f,1.8f/static_cast<float>(std::max<uint16_t>(columns,rows)));
        return std::max(motionBand(pleat,0.18f),motionBand(pleat-0.48f,width)*0.52f);
    }

    case LedMotionPattern::RippleTopHalfCircle:
    case LedMotionPattern::RippleBottomHalfCircle:
    case LedMotionPattern::RippleLeftHalfCircle:
    case LedMotionPattern::RippleRightHalfCircle: {
        // Four independent wavefronts travel from one edge toward the
        // opposite side. Each front is a true 180-degree radial arc; staggered
        // phase offsets keep several clean arcs visible without a hard reset.
        const float dx = x - 0.5f, dy = y - 0.5f;
        float radius = 0.0f;
        bool visible = false;
        switch (pattern) {
        case LedMotionPattern::RippleTopHalfCircle:
            radius = std::sqrt(dx * dx + y * y);
            visible = y >= 0.0f; break;
        case LedMotionPattern::RippleBottomHalfCircle:
            radius = std::sqrt(dx * dx + (1.0f-y) * (1.0f-y));
            visible = y <= 1.0f; break;
        case LedMotionPattern::RippleLeftHalfCircle:
            radius = std::sqrt(x * x + dy * dy);
            visible = x >= 0.0f; break;
        case LedMotionPattern::RippleRightHalfCircle:
            radius = std::sqrt((1.0f-x) * (1.0f-x) + dy * dy);
            visible = x <= 1.0f; break;
        default: break;
        }
        if (!visible) return 0.025f;
        const float maxRadius = 1.12f;
        const float cellStep = 1.0f / static_cast<float>(
            std::max<uint16_t>(1u, std::max(columns, rows)));
        const float width = std::max(0.032f, std::min(0.075f, cellStep * 1.35f));
        float intensity = 0.0f;
        for (int ring = 0; ring < 4; ++ring) {
            const float ringPhase = fract(phase +
                static_cast<float>(ring) * 0.195f);
            const float front = ringPhase * maxRadius;
            const float distance = std::fabs(radius - front);
            const float core = clamp01(1.0f - distance / width);
            const float softEdge = clamp01(1.0f -
                distance / (width * 2.2f)) * 0.18f;
            const float fade = 1.0f - static_cast<float>(ring) * 0.13f;
            intensity = std::max(intensity, (core + softEdge) * fade);
        }
        return std::max(0.025f, clamp01(intensity));
    }
    case LedMotionPattern::DiamondRipple:
    case LedMotionPattern::WRipple: {
        // Continuous traveling water ripples only: fixed wave geometry,
        // with several moving wavefronts and no breathing/zoom effect.
        const bool diamond = pattern == LedMotionPattern::DiamondRipple;
        const auto fract = [](float value) {
            return value - std::floor(value);
        };
        const float cellStep = 1.0f / static_cast<float>(
            std::max<uint16_t>(1u, std::max(columns, rows)));
        const float stroke = std::max(0.045f,
            std::min(0.095f, cellStep * 2.0f));
        const auto segDist = [&](float px, float py,
            float ax, float ay, float bx, float by) {
            const float vx = bx - ax, vy = by - ay;
            const float wx = px - ax, wy = py - ay;
            const float len = vx * vx + vy * vy;
            const float q = len > 0.00001f
                ? clamp01((wx * vx + wy * vy) / len) : 0.0f;
            const float dx = px - (ax + q * vx);
            const float dy = py - (ay + q * vy);
            return std::sqrt(dx * dx + dy * dy);
        };

        float fieldDistance = 0.0f;
        if (diamond) {
            // Static diamond distance field; wave rings travel through it.
            fieldDistance = std::fabs(x - 0.5f) * 0.90f +
                std::fabs(y - 0.5f) * 0.96f;
        } else {
            // Eight-point crystal/star source contour. Its silhouette stays
            // fixed; only concentric wavefronts travel outward from its facets.
            const float dx = x - 0.5f;
            const float dy = y - 0.5f;
            const float radius = std::sqrt(dx * dx + dy * dy);
            const float angle = std::atan2(dy, dx);
            const float crystalEdge = 0.345f + 0.105f * std::cos(4.0f * angle);
            fieldDistance = std::fabs(radius - crystalEdge);
        }

        // The wave phase advances linearly and wraps seamlessly. Each band
        // fades as it passes; geometry itself never expands or contracts.
        // Ping-pong travel: the wavefronts ease outward, then retrace
        // their path inward. Both cycle endpoints share the same state, so
        // the loop never snaps back to the origin.
        const float cycle = fract(phase);
        const float leg = cycle < 0.5f ? cycle * 2.0f : (1.0f - cycle) * 2.0f;
        const float eased = leg * leg * (3.0f - 2.0f * leg);
        const float waveTravel = eased * (diamond ? 0.90f : 0.78f);
        float result = 0.0f;
        const int ringCount = 6;
        const float ringSpacing = diamond ? 0.15f : 0.14f;
        for (int ring = 0; ring < ringCount; ++ring) {
            // Keep a staggered train of rings present for the whole cycle.
            // They move together forward/backward instead of being born or
            // discarded at phase wrap.
            const float radius = waveTravel +
                static_cast<float>(ring) * ringSpacing;
            const float distance = std::fabs(fieldDistance - radius);
            const float core = clamp01(1.0f - distance / stroke);
            const float halo = clamp01(1.0f -
                distance / (stroke * 2.8f)) * 0.25f;
            const float fade = 1.0f - static_cast<float>(ring) *
                (diamond ? 0.14f : 0.16f);
            result = std::max(result, (core + halo) * fade);
        }
        return clamp01(result);
    }

    case LedMotionPattern::DragonOrbitFlutter: { // Checkerboard Mountain Rise
        // A broad checkerboard mountain is built from four nested terraces,
        // not a single chevron line. The moving front rises, holds, then
        // mirrors downward; the cells themselves keep travelling on both axes.
        const bool mirrored = phase >= 0.5f;
        const float p = mirrored ? (phase - 0.5f) * 2.0f : phase * 2.0f;
        const uint16_t safeRows = std::max<uint16_t>(1u, rows);
        const uint16_t safeCols = std::max<uint16_t>(1u, columns);
        const uint16_t panelCount = (stroboPanelCount == 3u ||
            stroboPanelCount == 5u || stroboPanelCount == 7u)
            ? stroboPanelCount : 5u;
        const uint16_t baseTileW = std::max<uint16_t>(1u,
            static_cast<uint16_t>((safeCols + panelCount * 2u - 1u) /
                (panelCount * 2u)));
        const uint16_t baseTileH = std::max<uint16_t>(1u,
            static_cast<uint16_t>((safeRows + 3u) / 4u));

        const float distanceFromBase = mirrored ? y : (1.0f - y);
        const float rise = smoothEase(p);
        if (distanceFromBase > rise)
            return 0.0f;

        const float behindFront = std::max(0.0f, rise - distanceFromBase);
        const float mountainWidth = behindFront * 0.96f;
        const float sideDistance = std::fabs(x - 0.5f);
        if (sideDistance > mountainWidth + 0.06f)
            return 0.0f;

        const float side = x < 0.5f ? -1.0f : 1.0f;
        const float horizontalTravel =
            p * static_cast<float>(safeCols) * 0.72f;
        const float verticalTravel =
            p * static_cast<float>(safeRows) * 0.90f;
        const float movingColumn = static_cast<float>(column) -
            side * horizontalTravel;
        const float movingRow = static_cast<float>(row) +
            (mirrored ? -verticalTravel : verticalTravel);

        const int baseCheckerCol = static_cast<int>(std::floor(
            movingColumn / static_cast<float>(baseTileW)));
        const int baseCheckerRow = static_cast<int>(std::floor(
            movingRow / static_cast<float>(baseTileH)));
        const bool baseLit = ((baseCheckerCol + baseCheckerRow) & 1) == 0;
        float result = baseLit ? 0.24f : 0.035f;

        // Each terrace is a parallel, stepped chevron contour. Different
        // checker tile scales and offsets keep the layers visibly separate.
        const float contourWidth = std::max(
            1.45f / static_cast<float>(safeCols),
            1.25f / static_cast<float>(safeRows));
        for (int layer = 0; layer < 4; ++layer) {
            const float inset = 1.0f - static_cast<float>(layer) * 0.19f;
            const float layerWidth = mountainWidth * inset;
            const float edgeDistance = std::fabs(sideDistance - layerWidth);
            const float contour = clamp01(
                1.0f - edgeDistance / (contourWidth * (1.0f + layer * 0.12f)));
            const uint16_t tileW = std::max<uint16_t>(
                1u, static_cast<uint16_t>(baseTileW + layer / 2));
            const uint16_t tileH = std::max<uint16_t>(
                1u, static_cast<uint16_t>(baseTileH + (layer & 1)));
            const int checkerCol = static_cast<int>(std::floor(
                (movingColumn + static_cast<float>(layer * tileW) * 0.37f) /
                static_cast<float>(tileW)));
            const int checkerRow = static_cast<int>(std::floor(
                (movingRow + static_cast<float>(layer * tileH) * 0.53f) /
                static_cast<float>(tileH)));
            const bool lit = ((checkerCol + checkerRow + layer) & 1) == 0;
            const float layerLevel = lit ? 0.92f : 0.16f;
            const float layerStrength = 0.88f -
                static_cast<float>(layer) * 0.10f;
            result = std::max(result,
                contour * layerLevel * layerStrength);
        }

        // A brighter crest line makes the summit readable even on a short matrix.
        const float crestDistance = std::fabs(distanceFromBase - rise);
        const float crest = clamp01(1.0f -
            crestDistance * static_cast<float>(safeRows) * 1.45f);
        result = std::max(result, crest * 0.72f);
        return clamp01(result);
    }

    case LedMotionPattern::BlackHole: {
        // NESTED FRAME BREATHING: four rectangular cell frames are built
        // outward in sequence, hold, then contract inward one matrix cell at a time.
        const float cx = (static_cast<float>(columns) - 1.0f) * 0.5f;
        const float cy = (static_cast<float>(rows) - 1.0f) * 0.5f;
        const float nx = std::fabs(static_cast<float>(column) - cx) /
            std::max(0.5f, cx);
        const float ny = std::fabs(static_cast<float>(row) - cy) /
            std::max(0.5f, cy);
        const float radius = std::max(nx, ny);
        const float cell = 1.25f / std::max(1.0f,
            static_cast<float>(std::max(columns, rows)));
        float result = 0.0f;
        for (int frame = 0; frame < 4; ++frame) {
            const float offset = frame * 0.19f;
            const float local = wrap01(phase - offset);
            const float expansion = local < 0.48f
                ? smoothEase(local / 0.48f)
                : (local < 0.62f ? 1.0f :
                    1.0f - smoothEase((local - 0.62f) / 0.38f));
            const float edge = 0.10f + expansion * 0.88f;
            const float line = clamp01(1.0f -
                std::fabs(radius - edge) / std::max(0.012f, cell));
            result = std::max(result, line * (1.0f - frame * 0.09f));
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
        // Legacy ID retained, but its visual is now a smooth ladder transit.
        // Each fixed rung carries a runner that eases at both ends; cosine
        // motion has matching position and velocity at the loop boundary.
        const float rungCount = static_cast<float>(std::max<uint16_t>(1u,
            std::min<uint16_t>(7u, rows)));
        const float rungIndex = std::min(rungCount - 1.0f,
            std::floor(y * rungCount));
        const float rungCenter = (rungIndex + 0.5f) / rungCount;
        const float rungLine = clamp01(1.0f -
            std::fabs(y - rungCenter) * rungCount * 2.2f);
        const float travel = 0.5f - 0.5f *
            std::cos(wavePhase - rungIndex * 0.52f);
        const float head = 0.08f + travel * 0.84f;
        const float beam = clamp01(1.0f -
            std::fabs(x - head) * std::max<float>(7.0f, columns * 0.82f));
        const float trailDistance = head - x;
        const float trail = trailDistance > 0.0f && trailDistance < 0.22f
            ? (1.0f - trailDistance / 0.22f) * 0.62f : 0.0f;
        const float rail = std::max(
            clamp01(1.0f - std::fabs(x - 0.08f) *
                std::max<float>(8.0f, columns)),
            clamp01(1.0f - std::fabs(x - 0.92f) *
                std::max<float>(8.0f, columns)));
        return 0.018f + 0.982f * std::max(
            rungLine * std::max(beam, trail), rail * 0.28f);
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
        // Smooth shared-canvas Ladder Switch. Keep the rung geometry fixed;
        // use cosine ping-pong motion so runners reverse at endpoints without
        // a fract() wrap, sudden reset, or discontinuous loop seam.
        const bool vertical = pattern == LedMotionPattern::LadderSweepVertical;
        const uint16_t rungCount = std::max<uint16_t>(2u,
            std::min<uint16_t>(7u, vertical ? columns : rows));
        const float rungCoord = vertical ? x : y;
        const float along = vertical ? y : x;
        const uint16_t rung = std::min<uint16_t>(rungCount - 1u,
            static_cast<uint16_t>(clamp01(rungCoord) * rungCount));
        const float rungCenter = (static_cast<float>(rung) + 0.5f) /
            static_cast<float>(rungCount);
        const float rungLine = clamp01(1.0f -
            std::fabs(rungCoord - rungCenter) * rungCount * 2.1f);

        const float rungPhase = wavePhase + static_cast<float>(rung) * 0.48f;
        float travel = 0.5f - 0.5f * std::cos(rungPhase);
        if (pattern == LedMotionPattern::LadderSweepReverse ||
            (pattern == LedMotionPattern::LadderSweepAlternating && (rung & 1u)))
            travel = 1.0f - travel;

        float headA = 0.06f + travel * 0.88f;
        float headB = 0.94f - travel * 0.88f;
        if (pattern == LedMotionPattern::LadderSweepCenterOut) {
            headA = 0.50f + travel * 0.44f;
            headB = 0.50f - travel * 0.44f;
        } else if (pattern == LedMotionPattern::LadderSweepCenterIn) {
            headA = 0.06f + travel * 0.44f;
            headB = 0.94f - travel * 0.44f;
        }

        if (pattern == LedMotionPattern::LadderSweepDiagonal) {
            const float diagonal = rungCoord + along * 0.30f;
            const float diagonalRung = std::fabs(diagonal -
                (std::floor(diagonal * rungCount) + 0.5f) / rungCount);
            const float slanted = clamp01(1.0f -
                diagonalRung * rungCount * 2.0f);
            const float diagonalTravel = 0.5f - 0.5f *
                std::cos(wavePhase + along * 2.2f);
            const float diagonalHead = 0.06f + diagonalTravel * 0.88f;
            return slanted * motionBand(along - diagonalHead, 0.065f);
        }

        const float scale = std::max<float>(8.0f,
            (vertical ? rows : columns) * 0.95f);
        const float beamA = clamp01(1.0f - std::fabs(along - headA) * scale);
        const float beamB = clamp01(1.0f - std::fabs(along - headB) * scale);
        float runners = beamA;
        if (pattern == LedMotionPattern::LadderSweepCenterOut ||
            pattern == LedMotionPattern::LadderSweepCenterIn ||
            pattern == LedMotionPattern::LadderSweepDoubleRunner)
            runners = std::max(beamA, beamB);

        const float switchPulse = 0.5f + 0.5f *
            std::sin(wavePhase + static_cast<float>(rung) * 0.72f);
        const float rungGlow = rungLine *
            (0.20f + 0.24f * switchPulse + 0.56f * runners);
        const float railCoord = vertical ? x : y;
        const float railA = clamp01(1.0f - std::fabs(railCoord - 0.08f) *
            std::max<float>(8.0f, vertical ? columns : rows));
        const float railB = clamp01(1.0f - std::fabs(railCoord - 0.92f) *
            std::max<float>(8.0f, vertical ? columns : rows));
        const float railSwitch = std::max(
            railA * (0.25f + 0.75f * switchPulse),
            railB * (1.0f - 0.65f * switchPulse));
        return std::max(rungGlow, railSwitch * 0.52f);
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
    case LedMotionPattern::ArrowRight: {
        // Retired Chevron Runner glyphs are now clean full-height sweep fronts.
        const float travel=phase;
        const float front=pattern==LedMotionPattern::ArrowRight
            ? -0.10f+1.20f*travel : 1.10f-1.20f*travel;
        const float width=std::max(0.035f,1.35f/
            static_cast<float>(std::max<uint16_t>(columns,rows)));
        return motionBand(x-front,width);
    }
    case LedMotionPattern::ArrowUp:
    case LedMotionPattern::ArrowDown: {
        const float travel=phase;
        const float front=pattern==LedMotionPattern::ArrowDown
            ? -0.10f+1.20f*travel : 1.10f-1.20f*travel;
        const float width=std::max(0.035f,1.35f/
            static_cast<float>(std::max<uint16_t>(columns,rows)));
        return motionBand(y-front,width);
    }
    case LedMotionPattern::OpposingArrows: {
        const float travel=0.5f-0.5f*std::cos(wavePhase);
        const float left=0.02f+0.46f*travel;
        const float right=0.98f-0.46f*travel;
        const float width=std::max(0.035f,1.35f/
            static_cast<float>(std::max<uint16_t>(columns,rows)));
        return std::max(motionBand(x-left,width),motionBand(x-right,width));
    }
    }
    (void)columns;
    (void)rows;
    return 1.0f;
}

} // namespace VLS
