#include "matrix_animation_engine.h"
#include "led_motion_engine.h"
#include "profile_storage.h"
#include <mod/thirdparty/stb/stb_image.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include <mod/thirdparty/stb/stb_truetype.h>

#include <algorithm>

#include <cmath>
#include <cctype>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace VLS {

namespace {

constexpr float PI = 3.14159265358979323846f;
constexpr float TWO_PI = 6.28318530717958647692f;

float Clamp01(float value) {
    if (value < 0.0f) return 0.0f;
    if (value > 1.0f) return 1.0f;
    return value;
}

float Wrap01(float value) {
    return value - std::floor(value);
}

void ApplyPanelDirection(
    LedColorDirection direction,
    float& x,
    float& y
) {
    const float oldX = x;
    const float oldY = y;
    switch (direction) {
    case LedColorDirection::RightToLeft: x = 1.0f - oldX; break;
    case LedColorDirection::TopToBottom: x = oldY; y = 1.0f - oldX; break;
    case LedColorDirection::BottomToTop: x = 1.0f - oldY; y = oldX; break;
    case LedColorDirection::DiagonalDown: x = (oldX + oldY) * 0.5f; break;
    case LedColorDirection::DiagonalUp: x = (oldX + 1.0f - oldY) * 0.5f; break;
    case LedColorDirection::CenterOut: x = std::fabs(oldX - 0.5f) * 2.0f; break;
    case LedColorDirection::EdgeToCenter: x = 1.0f - std::fabs(oldX - 0.5f) * 2.0f; break;
    case LedColorDirection::LeftToRight:
    default: break;
    }
}

void ResolvePanelDensity(
    const StroboWavePanelConfig& panel,
    uint16_t columns,
    uint16_t rows,
    float& densityX,
    float& densityY
) {
    densityX = 1.0f;
    densityY = 1.0f;
    switch (panel.densityMode) {
    case MotionDensityMode::Adaptive:
        // Detail-heavy local patterns benefit from more samples on larger panels;
        // broad sweeps and line patterns retain breathing room.
        switch (panel.motionPattern) {
        case LedMotionPattern::PrismPulse:
        case LedMotionPattern::FlameFlicker:
        case LedMotionPattern::MeteorShower:
        case LedMotionPattern::CometChase:
        case LedMotionPattern::LadderSweepPulse:
        case LedMotionPattern::TripleMirrorWave:
        case LedMotionPattern::SegmentedCenterExpand:
        case LedMotionPattern::AuroraFlow:
        case LedMotionPattern::Waterfall:
        case LedMotionPattern::Vortex:
        case LedMotionPattern::Spiral:
        case LedMotionPattern::TwinSpiral:
        case LedMotionPattern::OrbitRing:
        case LedMotionPattern::CometOrbit:
        case LedMotionPattern::ChevronCascade:
        case LedMotionPattern::LadderSweep:
        case LedMotionPattern::LadderSweepReverse:
        case LedMotionPattern::LadderSweepCenterOut:
        case LedMotionPattern::LadderSweepCenterIn:
        case LedMotionPattern::LadderSweepDoubleRunner:
        case LedMotionPattern::GatlingGun:
        case LedMotionPattern::LadderSweepDiagonal:
        case LedMotionPattern::LadderSweepVertical:
        case LedMotionPattern::LadderSweepAlternating:
        case LedMotionPattern::MirrorDiagonalCross:
        case LedMotionPattern::MirrorDiagonalConverge:
        case LedMotionPattern::MirrorDiagonalDiverge:
        case LedMotionPattern::SegmentedFlutterWave:
        case LedMotionPattern::MirrorDiagonalReverse:
        case LedMotionPattern::MirrorDiagonalDouble:
        case LedMotionPattern::MirrorDiagonalDiamond:
        case LedMotionPattern::BulletBarrage:
        case LedMotionPattern::PanelSegmentedFlutterWave:
        case LedMotionPattern::PairedPanelSegmentedFlutterWave:
        case LedMotionPattern::PairedPanelSegmentedFlutterWaveV2:
        case LedMotionPattern::PairedPanelSegmentedFlutterWaveV3:
        case LedMotionPattern::PairedPanelSegmentedFlutterWaveV4:
        case LedMotionPattern::SinglePanelFlutterWave:
        case LedMotionPattern::PairPanelFlutterWave:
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
    case LedMotionPattern::WRipple:
    case LedMotionPattern::DragonOrbitFlutter:
        case LedMotionPattern::DualCounterRotatingWindmills:
        case LedMotionPattern::CenterClashDispersion:
        case LedMotionPattern::MultiAxisCenterBurst:
        case LedMotionPattern::Starburst:
        case LedMotionPattern::ReflectiveWave:
        case LedMotionPattern::Ripple:
            densityX = std::max(1.0f, static_cast<float>(columns) / 21.0f);
            densityY = std::max(1.0f, static_cast<float>(rows) / 7.0f);
            break;
        default:
            break;
        }
        break;
    case MotionDensityMode::Fixed:
        break;
    case MotionDensityMode::Scalable:
        densityX = std::max(0.25f, static_cast<float>(columns) / 21.0f);
        densityY = std::max(0.25f, static_cast<float>(rows) / 7.0f);
        break;
    case MotionDensityMode::Custom:
        densityX = panel.densityX;
        densityY = panel.densityY;
        break;
    }
}

bool UsesGlobalRadialGeometry(LedMotionPattern pattern) {
    switch (pattern) {
    case LedMotionPattern::CenterOut:
    case LedMotionPattern::EdgeToCenter:
    case LedMotionPattern::CenterCollision:
    case LedMotionPattern::DiagonalCollision:
    case LedMotionPattern::CollisionRebound:
    case LedMotionPattern::CenterSplit:
    case LedMotionPattern::SideCollision:
    case LedMotionPattern::ZoomIn:
    case LedMotionPattern::ZoomOut:
    case LedMotionPattern::Ripple:
    case LedMotionPattern::Windmill:
    case LedMotionPattern::Spiral:
    case LedMotionPattern::Starburst:
    case LedMotionPattern::CenterBurst:
    case LedMotionPattern::DiagonalCenterBurst:
    case LedMotionPattern::CrossBurst:
    case LedMotionPattern::RadialBurst:
    case LedMotionPattern::MultiCollision:
    case LedMotionPattern::CornerBurst:
    case LedMotionPattern::TwinSpiral:
    case LedMotionPattern::OrbitRing:
    case LedMotionPattern::Vortex:
    case LedMotionPattern::OrbitingBeacons:
    case LedMotionPattern::SquareExpand:
    case LedMotionPattern::SquareCollapse:
    case LedMotionPattern::CircleExpand:
    case LedMotionPattern::CircleCollapse:
    case LedMotionPattern::TriangleConverge:
    case LedMotionPattern::CometOrbit:
    case LedMotionPattern::ChevronCascade:
    case LedMotionPattern::ChevronTeleportBurst:
    case LedMotionPattern::ChevronSpiralVortex:
    case LedMotionPattern::DotSpiral:
    case LedMotionPattern::TwinDotVortex:
    case LedMotionPattern::DoubleCoreDotVortex:
    case LedMotionPattern::BlackHole:
    case LedMotionPattern::MultiAxisCenterBurst:
    case LedMotionPattern::SegmentedCenterExpand:
        return true;
    default:
        return false;
    }
}

static bool UsesPanelLocalGeometry(LedMotionPattern pattern) {
    switch (pattern) {
    case LedMotionPattern::Checkerboard:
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
    case LedMotionPattern::BoxCrossfire:
    case LedMotionPattern::BoxSplitBurst:
    case LedMotionPattern::SinglePanelFlutterWave:
    case LedMotionPattern::PairPanelFlutterWave:
    // Preserve the exact panel-local behavior used by build 1280 for these
    // geometric families. Their per-panel direction/density/phase controls
    // are intentional and visually preferred over one global field.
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
        return true;
    default:
        return false;
    }
}

bool UsesSharedCanvasMotion(LedMotionPattern pattern) {
    switch (pattern) {
    case LedMotionPattern::DragonOrbitFlutter:
    case LedMotionPattern::TetrisDrop:
    case LedMotionPattern::EqualizerBars:
    case LedMotionPattern::LadderSweepPulse:
    case LedMotionPattern::LadderSweep:
    case LedMotionPattern::LadderSweepReverse:
    case LedMotionPattern::LadderSweepCenterOut:
    case LedMotionPattern::LadderSweepCenterIn:
    case LedMotionPattern::LadderSweepDoubleRunner:
    case LedMotionPattern::LadderSweepDiagonal:
    case LedMotionPattern::LadderSweepVertical:
    case LedMotionPattern::LadderSweepAlternating:
    case LedMotionPattern::MirroredDiagonal:
    case LedMotionPattern::MirrorDiagonalCross:
    case LedMotionPattern::MirrorDiagonalConverge:
    case LedMotionPattern::MirrorDiagonalDiverge:
    case LedMotionPattern::SegmentedFlutterWave:
    case LedMotionPattern::DoubleSegmentedFlutterWave:
    case LedMotionPattern::TripleSegmentedFlutterWave:
    case LedMotionPattern::FiveDragonsSequential:
    case LedMotionPattern::FiveDragonsTeleport:
    case LedMotionPattern::PanelSegmentedFlutterWave:
    case LedMotionPattern::PairedPanelSegmentedFlutterWave:
    case LedMotionPattern::PairedPanelSegmentedFlutterWaveV2:
    case LedMotionPattern::PairedPanelSegmentedFlutterWaveV3:
    case LedMotionPattern::PairedPanelSegmentedFlutterWaveV4:
    case LedMotionPattern::MirrorDiagonalReverse:
    case LedMotionPattern::MirrorDiagonalDouble:
    case LedMotionPattern::MirrorDiagonalDiamond:
    case LedMotionPattern::BulletBarrage:
    case LedMotionPattern::DualCounterRotatingWindmills:
    case LedMotionPattern::CenterClashDispersion:
    case LedMotionPattern::RetiredAdvancedMotionSlot:
    case LedMotionPattern::TwinStreamSerpentine:
    case LedMotionPattern::QuadStreamSerpentine:
    case LedMotionPattern::TwinStreamCurvedPull:
    case LedMotionPattern::QuadStreamCurvedPull:
    case LedMotionPattern::DotSpiral:
    case LedMotionPattern::TwinDotVortex:
    case LedMotionPattern::DoubleCoreDotVortex:
    case LedMotionPattern::BlackHole:
    case LedMotionPattern::PinballRicochet:
    case LedMotionPattern::KineticFan:
    case LedMotionPattern::MechanicalIris:
    case LedMotionPattern::HolographicDimension:
    case LedMotionPattern::HolographicKaleidoscope:
    case LedMotionPattern::MeteorGalaxy:
    case LedMotionPattern::PrismKaleidoMatrix:
    case LedMotionPattern::MirrorFacetCascade:
    case LedMotionPattern::InfiniteMirrorRecursion:
    case LedMotionPattern::KaleidoMirrorFolding:
    case LedMotionPattern::HolographicTessellation:
    case LedMotionPattern::GeometricFractalBloom:
    // Appended procedural patterns are also whole-canvas fields. These IDs
    // must be recognized here as well as in the motion evaluator, otherwise
    // coordinated panel mode falls back to panel-local coordinates.
    case LedMotionPattern::TwinCrescentSweep:
    case LedMotionPattern::SpiralFreeMirrorFlip:
    case LedMotionPattern::DiamondChainRelay:
    case LedMotionPattern::ShutterBloom:
    case LedMotionPattern::WaveformBridge:
    // Ripple patterns remain whole-canvas fields.
    case LedMotionPattern::DiamondRipple:
    case LedMotionPattern::WRipple:
    case LedMotionPattern::RippleTopHalfCircle:
    case LedMotionPattern::RippleBottomHalfCircle:
    case LedMotionPattern::RippleLeftHalfCircle:
    case LedMotionPattern::RippleRightHalfCircle:
        return true;
    default:
        return false;
    }
}

float EvaluatePanelMotion(
    const LedEffectConfig& effect,
    const StroboWavePanelConfig& panel,
    uint16_t column,
    uint16_t panelIndex,
    uint16_t localRow,
    const MotionFrameState& frame
) {
    const PanelMotionCompositionMode mode = effect.stroboCompositionMode;
    const bool unified = mode == PanelMotionCompositionMode::UnifiedGeometry;
    const bool coordinated = mode == PanelMotionCompositionMode::CoordinatedMotion;
    // A global-geometry main pattern is authoritative: panel overrides are
    // suspended for that cycle so one spiral/radial front cannot tear at seams.
    const bool mainPatternUsesGlobalGeometry =
        coordinated && (UsesGlobalRadialGeometry(frame.pattern) ||
                        UsesSharedCanvasMotion(frame.pattern));
    const bool inheritMainPattern = unified || mainPatternUsesGlobalGeometry ||
        (coordinated && !panel.useCustomMotionPattern);
    LedMotionPattern selectedPattern = inheritMainPattern
        ? frame.pattern : panel.motionPattern;
    // Older profiles may still contain retired panel-level pattern IDs.
    // Resolve them to a safe directional default without changing stored enum IDs.
    switch (selectedPattern) {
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
        selectedPattern = LedMotionPattern::LeftToRight;
        break;
    default:
        break;
    }
    const bool globalRadial = coordinated &&
        UsesGlobalRadialGeometry(selectedPattern);
    const bool wholeCanvasPattern = UsesSharedCanvasMotion(selectedPattern);
    const bool useGlobalCoordinates = !UsesPanelLocalGeometry(selectedPattern) &&
        (unified || globalRadial || wholeCanvasPattern);

    const uint32_t panelStride = static_cast<uint32_t>(effect.stroboPanelRows) +
        effect.stroboPanelGapRows;
    const uint32_t totalRows =
        static_cast<uint32_t>(effect.stroboPanelCount) * effect.stroboPanelRows +
        static_cast<uint32_t>(effect.stroboPanelCount - 1u) * effect.stroboPanelGapRows;
    const uint32_t globalRow = static_cast<uint32_t>(panelIndex) * panelStride +
        localRow;
    const uint16_t totalColumns = effect.stroboPanelColumns;
    const uint16_t safeTotalRows = static_cast<uint16_t>(
        std::max<uint32_t>(1u, totalRows));

    float x = 0.0f;
    float y = 0.0f;
    uint16_t sampleColumn = 0;
    uint16_t sampleRow = 0;
    uint16_t sampleColumns = totalColumns;
    uint16_t sampleRows = safeTotalRows;
    float aspectX = 1.0f;
    float aspectY = 1.0f;

    if (useGlobalCoordinates) {
        // Every panel samples the same logical field. The panel's row offset
        // is retained, so radial centers and spiral arms continue across the
        // complete stack instead of restarting at each panel boundary.
        x = (static_cast<float>(column) + 0.5f) /
            static_cast<float>(std::max<uint16_t>(1u, totalColumns));
        y = (static_cast<float>(globalRow) + 0.5f) /
            static_cast<float>(safeTotalRows);
        sampleColumn = column;
        sampleRow = static_cast<uint16_t>(std::min<uint32_t>(
            safeTotalRows - 1u, globalRow));
        const float maxDimension = static_cast<float>(
            std::max<uint16_t>(totalColumns, safeTotalRows));
        const float canvasAspectX = static_cast<float>(totalColumns) / maxDimension;
        const float canvasAspectY = static_cast<float>(safeTotalRows) / maxDimension;
        if (UsesGlobalRadialGeometry(selectedPattern)) {
            aspectX = canvasAspectX;
            aspectY = canvasAspectY;
        }
    } else {
        // Independent / non-radial coordinated motion keeps the existing
        // per-panel coordinate transform, direction and density controls.
        x = (static_cast<float>(column) + 0.5f) /
            static_cast<float>(std::max<uint16_t>(1u, effect.stroboPanelColumns));
        y = (static_cast<float>(localRow) + 0.5f) /
            static_cast<float>(std::max<uint16_t>(1u, effect.stroboPanelRows));
        // Mirror first in panel-local coordinates, then apply the selected
        // directional transform and density. This keeps mirror independent
        // from motion direction and does not affect neighboring panels.
        if (panel.mirrorHorizontal) x = 1.0f - x;
        if (panel.mirrorVertical) y = 1.0f - y;
        ApplyPanelDirection(panel.direction, x, y);

        float densityX = 1.0f, densityY = 1.0f;
        ResolvePanelDensity(panel, effect.stroboPanelColumns,
            effect.stroboPanelRows, densityX, densityY);
        x = Clamp01((x - 0.5f) * densityX + 0.5f);
        y = Clamp01((y - 0.5f) * densityY + 0.5f);
        sampleColumn = static_cast<uint16_t>(
            std::min<uint32_t>(effect.stroboPanelColumns - 1u,
                static_cast<uint32_t>(x * effect.stroboPanelColumns)));
        sampleRow = static_cast<uint16_t>(
            std::min<uint32_t>(effect.stroboPanelRows - 1u,
                static_cast<uint32_t>(y * effect.stroboPanelRows)));
        sampleColumns = effect.stroboPanelColumns;
        sampleRows = effect.stroboPanelRows;
    }

    // Per-panel phase shifts would tear a unified spiral/radial front at
    // panel seams. Keep one shared phase for global geometry; only local
    // directional / independent motion may use a panel-specific offset.
    const float phase = Wrap01(frame.phase +
        (useGlobalCoordinates ? 0.0f : panel.phaseOffset));
    const float elapsedCycles = frame.elapsedCycles;
    const float nextIntensity = EvaluateMotionIntensity(
        selectedPattern, x, y, phase, sampleColumn, sampleRow,
        sampleColumns, sampleRows, aspectX, aspectY, elapsedCycles,
        effect.stroboPanelStackEnabled ? effect.stroboPanelCount : 0u,
        effect.stroboPanelRows, effect.stroboPanelGapRows,
        static_cast<uint8_t>(effect.spermatozoaMode),
        effect.spermatozoaLaneCount
    );

    if (inheritMainPattern && frame.transitionProgress < 0.9999f) {
        const float previousIntensity = EvaluateMotionIntensity(
            frame.previousPattern, x, y, phase, sampleColumn, sampleRow,
            sampleColumns, sampleRows,
            UsesGlobalRadialGeometry(frame.previousPattern)
                ? static_cast<float>(totalColumns) /
                    static_cast<float>(std::max<uint16_t>(totalColumns, safeTotalRows))
                : 1.0f,
            UsesGlobalRadialGeometry(frame.previousPattern)
                ? static_cast<float>(safeTotalRows) /
                    static_cast<float>(std::max<uint16_t>(totalColumns, safeTotalRows))
                : 1.0f,
            elapsedCycles,
            effect.stroboPanelStackEnabled ? effect.stroboPanelCount : 0u,
            effect.stroboPanelRows, effect.stroboPanelGapRows,
            static_cast<uint8_t>(effect.spermatozoaMode),
            effect.spermatozoaLaneCount
        );
        const float transitionCoverage = TransitionEngine::EvaluateIncoming(
            EffectTransitionMode::Wipe,
            EffectTransitionDirection::LeftToRight,
            frame.transitionProgress,
            x, y, sampleColumn, sampleRow,
            sampleColumns, sampleRows,
            (static_cast<uint32_t>(sampleColumns) << 16) |
                static_cast<uint32_t>(sampleRows)
        );
        return previousIntensity * (1.0f - transitionCoverage) +
            nextIntensity * transitionCoverage;
    }
    return nextIntensity;
}

uint8_t ClampColor(float value) {
    if (value < 0.0f) value = 0.0f;
    if (value > 255.0f) value = 255.0f;
    return static_cast<uint8_t>(value);
}

const EyeTextureDesign* ResolveEyeTextureDesignAtStep(
    const LedEffectConfig& effect,
    uint32_t step
) {
    const size_t count = effect.eyeTextures.size();
    if (count == 0)
        return nullptr;
    size_t selected = effect.eyeTextureIndex < count
        ? effect.eyeTextureIndex : 0;
    switch (effect.eyeTexturePlayback) {
    case EyeTexturePlaybackMode::Manual:
        break;
    case EyeTexturePlaybackMode::Automatic:
    case EyeTexturePlaybackMode::Random: {
        // Automatic chooses a stable pseudo-random pair at each interval;
        // Sequence remains the explicit ordered 1..N playback mode.
        uint32_t value = step ^ 0xA511E9B3u;
        value ^= value >> 16; value *= 0x7FEB352Du;
        value ^= value >> 15; value *= 0x846CA68Bu;
        value ^= value >> 16;
        selected = value % count;
        break;
    }
    case EyeTexturePlaybackMode::Sequence:
        if (!effect.eyeTextureSequence.empty()) {
            const size_t sequenceIndex = step % effect.eyeTextureSequence.size();
            selected = effect.eyeTextureSequence[sequenceIndex] % count;
        } else {
            selected = step % count;
        }
        break;
    }
    return &effect.eyeTextures[selected];
}

const EyeTextureDesign* ResolveEyeTextureDesign(
    const LedEffectConfig& effect,
    uint32_t timeMs
) {
    const uint32_t interval = effect.eyeTextureIntervalMs < 500
        ? 500u : effect.eyeTextureIntervalMs;
    return ResolveEyeTextureDesignAtStep(effect, timeMs / interval);
}

struct EyeTextureTransition {
    const EyeTextureDesign* previous = nullptr;
    float progress = 1.0f;
};

EyeTextureTransition ResolveEyeTextureTransition(
    const LedEffectConfig& effect,
    uint32_t timeMs
) {
    EyeTextureTransition transition;
    if (effect.eyeTexturePlayback == EyeTexturePlaybackMode::Manual ||
        effect.eyeTextures.size() < 2)
        return transition;
    const uint32_t interval = effect.eyeTextureIntervalMs < 500
        ? 500u : effect.eyeTextureIntervalMs;
    const uint32_t step = timeMs / interval;
    const uint32_t phase = timeMs % interval;
    const uint32_t duration = std::max<uint32_t>(
        100u, std::min<uint32_t>(300u, interval / 3u));
    if (step == 0 || phase >= duration)
        return transition;
    transition.previous = ResolveEyeTextureDesignAtStep(effect, step - 1u);
    const float t = Clamp01(static_cast<float>(phase) / duration);
    transition.progress = t * t * (3.0f - 2.0f * t);
    return transition;
}

EyeMotion ResolveEyeMotionAtStep(
    const LedEffectConfig& effect,
    uint32_t step
) {
    if (effect.eyeMotionPlayback == MotionPlaybackMode::Manual)
        return effect.eyeMotion;
    static const EyeMotion order[] = {
        EyeMotion::Idle, EyeMotion::LookLeft, EyeMotion::LookRight,
        EyeMotion::LookUp, EyeMotion::LookDown, EyeMotion::LookUpLeft,
        EyeMotion::LookUpRight, EyeMotion::LookDownLeft,
        EyeMotion::LookDownRight, EyeMotion::Scan, EyeMotion::Shake,
        EyeMotion::Wink
    };
    const uint32_t count = static_cast<uint32_t>(
        sizeof(order) / sizeof(order[0])
    );
    if (effect.eyeMotionPlayback == MotionPlaybackMode::Automatic)
        return order[step % count];
    if (effect.eyeMotionPlayback == MotionPlaybackMode::Sequential)
        return order[step % count];
    uint32_t value = step ^ 0x9E3779B9u;
    value ^= value >> 16; value *= 0x7FEB352Du;
    value ^= value >> 15; value *= 0x846CA68Bu;
    value ^= value >> 16;
    return order[value % count];
}

EyeMotion ResolveEyeMotion(const LedEffectConfig& effect, uint32_t timeMs) {
    const uint32_t interval = effect.eyeMotionIntervalMs < 500
        ? 500u : effect.eyeMotionIntervalMs;
    return ResolveEyeMotionAtStep(effect, timeMs / interval);
}

void GetEyeGazeForMotion(
    EyeMotion motion,
    float time,
    float& gazeX,
    float& gazeY
) {
    gazeX = std::sin(time / 900.0f) * 0.055f;
    gazeY = std::sin(time / 1250.0f) * 0.035f;
    switch (motion) {
    case EyeMotion::LookLeft: gazeX = -0.30f; gazeY = 0.0f; break;
    case EyeMotion::LookRight: gazeX = 0.30f; gazeY = 0.0f; break;
    case EyeMotion::LookUp: gazeX = 0.0f; gazeY = -0.28f; break;
    case EyeMotion::LookDown: gazeX = 0.0f; gazeY = 0.28f; break;
    case EyeMotion::LookUpLeft: gazeX = -0.24f; gazeY = -0.22f; break;
    case EyeMotion::LookUpRight: gazeX = 0.24f; gazeY = -0.22f; break;
    case EyeMotion::LookDownLeft: gazeX = -0.24f; gazeY = 0.22f; break;
    case EyeMotion::LookDownRight: gazeX = 0.24f; gazeY = 0.22f; break;
    case EyeMotion::Scan: gazeX = std::sin(time / 430.0f) * 0.31f; gazeY = 0.0f; break;
    case EyeMotion::Shake:
        gazeX = std::sin(time / 90.0f) * 0.25f;
        gazeY = std::sin(time / 130.0f) * 0.08f;
        break;
    case EyeMotion::Idle:
    case EyeMotion::Wink:
    default: break;
    }
}

void ResolveEyeGaze(
    const LedEffectConfig& effect,
    uint32_t timeMs,
    float speed,
    EyeMotion activeMotion,
    float& gazeX,
    float& gazeY
) {
    const float time = static_cast<float>(timeMs) * speed;
    GetEyeGazeForMotion(activeMotion, time, gazeX, gazeY);
    if (effect.eyeMotionPlayback == MotionPlaybackMode::Manual)
        return;

    const uint32_t interval = effect.eyeMotionIntervalMs < 500
        ? 500u : effect.eyeMotionIntervalMs;
    const uint32_t phase = timeMs % interval;
    const uint32_t transitionMs = 240u;
    if (phase >= transitionMs)
        return;

    const uint32_t step = timeMs / interval;
    if (step == 0)
        return;
    const EyeMotion previousMotion = ResolveEyeMotionAtStep(effect, step - 1u);
    float previousX = 0.0f, previousY = 0.0f;
    GetEyeGazeForMotion(previousMotion, time, previousX, previousY);
    const float p = Clamp01(static_cast<float>(phase) / transitionMs);
    const float eased = p * p * (3.0f - 2.0f * p);
    gazeX = previousX + (gazeX - previousX) * eased;
    gazeY = previousY + (gazeY - previousY) * eased;
}

void HSVtoRGB(
    float hue,
    uint8_t& red,
    uint8_t& green,
    uint8_t& blue
) {
    hue = std::fmod(hue, 360.0f);
    if (hue < 0.0f)
        hue += 360.0f;

    const float c = 1.0f;
    const float x = c * (
        1.0f - std::fabs(std::fmod(hue / 60.0f, 2.0f) - 1.0f)
    );

    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;

    if (hue < 60.0f) {
        r = c; g = x;
    } else if (hue < 120.0f) {
        r = x; g = c;
    } else if (hue < 180.0f) {
        g = c; b = x;
    } else if (hue < 240.0f) {
        g = x; b = c;
    } else if (hue < 300.0f) {
        r = x; b = c;
    } else {
        r = c; b = x;
    }

    red = ClampColor(r * 255.0f);
    green = ClampColor(g * 255.0f);
    blue = ClampColor(b * 255.0f);
}

bool ReadPpmToken(const std::string& data, size_t& position, std::string& token) {
    token.clear();
    while (position < data.size()) {
        if (std::isspace(static_cast<unsigned char>(data[position]))) { ++position; continue; }
        if (data[position] == '#') {
            while (position < data.size() && data[position] != '\n') ++position;
            continue;
        }
        break;
    }
    while (position < data.size() &&
           !std::isspace(static_cast<unsigned char>(data[position])) &&
           data[position] != '#') {
        token.push_back(data[position++]);
    }
    return !token.empty();
}

enum class EyeSemanticPart : uint8_t {
    Unknown = 0, Sclera = 1, Iris = 2, Pupil = 3, Eyebrow = 4
};
struct EyeComponentBounds {
    uint32_t pixels = 0;
    uint32_t minX = 0, minY = 0, maxX = 0, maxY = 0;
    double sumX = 0.0, sumY = 0.0;
    float centerX = 0.0f, centerY = 0.0f;
};
struct EyeLayerBounds {
    uint32_t pixels = 0;
    uint32_t minX = 0, minY = 0, maxX = 0, maxY = 0;
    double weightedX = 0.0, weightedY = 0.0, totalAlpha = 0.0;
    float centerX = 0.0f, centerY = 0.0f;
    float radiusX = 0.0f, radiusY = 0.0f;
    bool valid = false;
};

EyeLayerBounds MeasureEyeLayerBounds(
    const std::vector<uint8_t>& mask,
    uint16_t width,
    uint16_t height,
    bool rightEye
) {
    EyeLayerBounds bounds;
    if (width == 0 || height == 0 ||
        mask.size() != static_cast<size_t>(width) * height)
        return bounds;
    (void)rightEye;
    const uint32_t halfStart = 0u;
    const uint32_t halfEnd = width;
    bounds.minX = halfEnd;
    bounds.minY = height;
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = halfStart; x < halfEnd; ++x) {
            const uint8_t alpha = mask[static_cast<size_t>(y) * width + x];
            if (alpha < 8u) continue;
            ++bounds.pixels;
            bounds.minX = std::min(bounds.minX, x);
            bounds.minY = std::min(bounds.minY, y);
            bounds.maxX = std::max(bounds.maxX, x);
            bounds.maxY = std::max(bounds.maxY, y);
            bounds.weightedX += static_cast<double>(x) * alpha;
            bounds.weightedY += static_cast<double>(y) * alpha;
            bounds.totalAlpha += alpha;
        }
    }
    const uint32_t halfWidth = std::max<uint32_t>(1u, halfEnd - halfStart);
    if (bounds.pixels < 2u || bounds.totalAlpha <= 0.0 ||
        bounds.maxX < bounds.minX || bounds.maxY < bounds.minY)
        return EyeLayerBounds();
    bounds.centerX = static_cast<float>(
        (bounds.weightedX / bounds.totalAlpha - halfStart + 0.5) / halfWidth);
    bounds.centerY = static_cast<float>(
        (bounds.weightedY / bounds.totalAlpha + 0.5) / height);
    bounds.radiusX = std::max(0.008f,
        static_cast<float>(bounds.maxX - bounds.minX + 1u) /
        (2.0f * halfWidth));
    bounds.radiusY = std::max(0.008f,
        static_cast<float>(bounds.maxY - bounds.minY + 1u) /
        (2.0f * height));
    bounds.valid = true;
    return bounds;
}
struct EyeSemanticAnalysis {
    std::vector<uint8_t> labels;
    uint32_t counts[5] = {};
    uint32_t minX[5] = {}, minY[5] = {}, maxX[5] = {}, maxY[5] = {};
    double sumX[5] = {}, sumY[5] = {};
    float centerX[5] = {}, centerY[5] = {};
    EyeComponentBounds components[5][2] = {};
    uint8_t componentCount[5] = {};
    bool analyzed = false;
    float confidence = 0.0f;
};
struct TextureCacheEntry {
    std::string name;
    bool layeredOnly = false;
    std::vector<uint8_t> pixels;
    // Original iris RGBA is retained separately so a moving pupil can expose
    // the clean iris pixels that were underneath it in the authored PNG.
    std::vector<uint8_t> irisPixels;
    uint16_t width = 0;
    uint16_t height = 0;
    uint32_t lastAttemptMs = 0;
    bool valid = false;
    EyeSemanticAnalysis eyeParts;
    // Cached alpha masks for clipping translated iris/pupil pixels.
    std::vector<uint8_t> eyeMask;
    std::vector<uint8_t> irisLayerMask;
    std::vector<uint8_t> pupilLayerMask;
    // Exact per-eye geometry measured from authored layer alpha, not color
    // heuristics. Slot 0 is the left half; slot 1 is the right half.
    EyeLayerBounds layeredIrisBounds[2];
    EyeLayerBounds layeredPupilBounds[2];
    // Eyelids are kept as compact RGBA4444 layers so blink animation can
    // move them independently without retaining two extra full RGBA images.
    std::vector<uint16_t> upperEyelidPixels;
    std::vector<uint16_t> lowerEyelidPixels;
    bool hasLayeredEyelids = false;
    // Numbered custom assets contain iris+pupil only; procedural sclera/shape
    // remains underneath instead of being erased by the transparent PNG area.
    bool irisPupilPairOnly = false;
};

// Compose the authored transparent PNG layers once when a design enters the
// bounded cache. Per-frame sampling then uses the cached RGBA composite; no
// filesystem access or image decoding occurs in the pixel loop.
bool LoadLayeredEyeSet(const std::string& pairName, TextureCacheEntry& entry) {
    // Pair names are generated internally as pair1..pair32; no folder IDs,
    // registration step, or user-provided path is accepted.
    if (pairName.size() < 5 || pairName.compare(0, 4, "pair") != 0)
        return false;
    char* end = nullptr;
    const unsigned long parsed = std::strtoul(pairName.c_str() + 4, &end, 10);
    if (end == pairName.c_str() + 4 || *end != '\0' || parsed < 1 || parsed > 32)
        return false;
    const uint8_t pairIndex = static_cast<uint8_t>(parsed);

    std::string irisPng, pupilPng;
    if (!ProfileStorage::LoadEyePairPng(pairIndex, false, irisPng) ||
        !ProfileStorage::LoadEyePairPng(pairIndex, true, pupilPng) ||
        irisPng.empty() || pupilPng.empty() ||
        irisPng.size() > static_cast<size_t>(0x7fffffff) ||
        pupilPng.size() > static_cast<size_t>(0x7fffffff))
        return false;

    const auto decode = [](const std::string& encoded, int& width, int& height,
                           std::vector<uint8_t>& pixels) -> bool {
        const auto* bytes = reinterpret_cast<const stbi_uc*>(encoded.data());
        const int byteCount = static_cast<int>(encoded.size());
        if (!stbi_info_from_memory(bytes, byteCount, &width, &height, nullptr) ||
            width <= 0 || height <= 0 || width > 1024 || height > 1024)
            return false;
        stbi_uc* image = stbi_load_from_memory(
            bytes, byteCount, &width, &height, nullptr, STBI_rgb_alpha);
        if (image == nullptr) return false;
        const size_t bytesCount = static_cast<size_t>(width) * height * 4u;
        pixels.assign(image, image + bytesCount);
        stbi_image_free(image);
        return true;
    };

    int irisWidth = 0, irisHeight = 0, pupilWidth = 0, pupilHeight = 0;
    std::vector<uint8_t> iris, pupil;
    if (!decode(irisPng, irisWidth, irisHeight, iris) ||
        !decode(pupilPng, pupilWidth, pupilHeight, pupil) ||
        irisWidth != pupilWidth || irisHeight != pupilHeight)
        return false;

    // Each numbered PNG is ONE eye element. Preserve its native canvas:
    // the renderer maps this complete image independently onto both eyes.
    const uint16_t width = static_cast<uint16_t>(irisWidth);
    const uint16_t height = static_cast<uint16_t>(irisHeight);
    const size_t pixelCount = static_cast<size_t>(irisWidth) * irisHeight;
    std::vector<uint8_t> composite(pixelCount * 4u, 0u);
    std::vector<uint8_t> eyeMask(pixelCount, 255u);
    std::vector<uint8_t> irisMask(pixelCount, 0u);
    std::vector<uint8_t> pupilMask(pixelCount, 0u);

    for (size_t i = 0; i < pixelCount; ++i) {
        const size_t src = i * 4u;
        const uint8_t ia = iris[src + 3u];
        const uint8_t pa = static_cast<uint8_t>(
            (static_cast<uint16_t>(pupil[src + 3u]) * ia) / 255u);
        irisMask[i] = ia;
        pupilMask[i] = pa;

        // Composite the transparent pupil over the transparent iris.
        const float af = ia / 255.0f;
        const float bf = pa / 255.0f;
        const float outA = bf + af * (1.0f - bf);
        if (outA <= 0.0001f) continue;
        for (size_t c = 0; c < 3; ++c) {
            const float value = (pupil[src + c] * bf +
                iris[src + c] * af * (1.0f - bf)) / outA;
            composite[src + c] = static_cast<uint8_t>(
                std::max(0.0f, std::min(255.0f, value)) + 0.5f);
        }
        composite[src + 3u] = static_cast<uint8_t>(outA * 255.0f + 0.5f);
    }

    entry.pixels.swap(composite);
    entry.irisPixels.swap(iris);
    entry.eyeMask.swap(eyeMask);
    entry.irisLayerMask.swap(irisMask);
    entry.pupilLayerMask.swap(pupilMask);
    entry.layeredIrisBounds[0] = MeasureEyeLayerBounds(
        entry.irisLayerMask, width, height, false);
    entry.layeredIrisBounds[1] = MeasureEyeLayerBounds(
        entry.irisLayerMask, width, height, true);
    entry.layeredPupilBounds[0] = MeasureEyeLayerBounds(
        entry.pupilLayerMask, width, height, false);
    entry.layeredPupilBounds[1] = MeasureEyeLayerBounds(
        entry.pupilLayerMask, width, height, true);
    entry.upperEyelidPixels.clear();
    entry.lowerEyelidPixels.clear();
    entry.hasLayeredEyelids = false;
    entry.irisPupilPairOnly = true;
    entry.width = width;
    entry.height = height;
    entry.valid = width > 0 && height > 0 &&
        !entry.pixels.empty() &&
        entry.layeredIrisBounds[0].valid &&
        entry.layeredPupilBounds[0].valid;
    return entry.valid;
}

// Cached conservative pixel classification; flattened PNGs have no layer data.
void AnalyzeEyeSemanticParts(TextureCacheEntry& entry) {
    entry.eyeParts.labels.clear();
    std::fill(entry.eyeParts.counts, entry.eyeParts.counts + 5, 0u);
    std::fill(entry.eyeParts.minX, entry.eyeParts.minX + 5, entry.width);
    std::fill(entry.eyeParts.minY, entry.eyeParts.minY + 5, entry.height);
    std::fill(entry.eyeParts.maxX, entry.eyeParts.maxX + 5, 0u);
    std::fill(entry.eyeParts.maxY, entry.eyeParts.maxY + 5, 0u);
    std::fill(entry.eyeParts.sumX, entry.eyeParts.sumX + 5, 0.0);
    std::fill(entry.eyeParts.sumY, entry.eyeParts.sumY + 5, 0.0);
    std::fill(entry.eyeParts.centerX, entry.eyeParts.centerX + 5, 0.0f);
    std::fill(entry.eyeParts.centerY, entry.eyeParts.centerY + 5, 0.0f);
    std::fill(entry.eyeParts.componentCount, entry.eyeParts.componentCount + 5, 0u);
    for (uint8_t label = 0; label < 5; ++label) {
        for (uint8_t slot = 0; slot < 2; ++slot)
            entry.eyeParts.components[label][slot] = EyeComponentBounds();
    }
    entry.eyeParts.analyzed = false;
    entry.eyeParts.confidence = 0.0f;
    if (!entry.valid || !entry.width || !entry.height) return;
    const size_t count = static_cast<size_t>(entry.width) * entry.height;
    entry.eyeParts.labels.assign(count, 0);
    uint32_t iris = 0, pupil = 0, sclera = 0, brow = 0;
    for (uint16_t y = 0; y < entry.height; ++y) {
        for (uint16_t x = 0; x < entry.width; ++x) {
            const size_t p = (static_cast<size_t>(y) * entry.width + x) * 4u;
            const uint8_t r=entry.pixels[p], g=entry.pixels[p+1],
                b=entry.pixels[p+2], a=entry.pixels[p+3];
            if (a < 24) continue;
            const int hi=std::max(r,std::max(g,b)), lo=std::min(r,std::min(g,b));
            const int sat=hi-lo, lum=(r*30+g*59+b*11)/100;
            const float nx=(static_cast<float>(x)+0.5f)/entry.width;
            const float ny=(static_cast<float>(y)+0.5f)/entry.height;
            EyeSemanticPart part=EyeSemanticPart::Unknown;
            if (lum<=48 && ny<0.36f && nx>0.04f && nx<0.96f) {
                part=EyeSemanticPart::Eyebrow; ++brow;
            } else if (lum<=40 && ny>0.15f && ny<0.90f) {
                part=EyeSemanticPart::Pupil; ++pupil;
            } else if (sat>=36 && lum>24 && ny>0.10f && ny<0.94f) {
                part=EyeSemanticPart::Iris; ++iris;
            } else if (lum>=145 && sat<=70) {
                part=EyeSemanticPart::Sclera; ++sclera;
            }
            const uint8_t label=static_cast<uint8_t>(part);
            entry.eyeParts.labels[static_cast<size_t>(y)*entry.width+x]=label;
            ++entry.eyeParts.counts[label];
            if (label != 0) {
                entry.eyeParts.minX[label] = std::min<uint32_t>(entry.eyeParts.minX[label], x);
                entry.eyeParts.minY[label] = std::min<uint32_t>(entry.eyeParts.minY[label], y);
                entry.eyeParts.maxX[label] = std::max<uint32_t>(entry.eyeParts.maxX[label], x);
                entry.eyeParts.maxY[label] = std::max<uint32_t>(entry.eyeParts.maxY[label], y);
                entry.eyeParts.sumX[label] += x;
                entry.eyeParts.sumY[label] += y;
            }
        }
    }
    // Split each semantic candidate mask into connected regions. Keep the
    // two largest regions per class so a side-by-side pair of eyes remains
    // distinguishable. Reuse the label buffer as the visited map: pixels
    // are restored after each flood fill, avoiding a second full-size mask.
    std::vector<uint32_t> componentQueue;
    for (uint8_t label = 1; label < 5; ++label) {
        entry.eyeParts.componentCount[label] = 0;
        for (uint32_t seed = 0; seed < count; ++seed) {
            if (entry.eyeParts.labels[seed] != label) continue;
            componentQueue.clear();
            componentQueue.push_back(seed);
            entry.eyeParts.labels[seed] = static_cast<uint8_t>(label | 0x80u);
            EyeComponentBounds component;
            component.minX = entry.width;
            component.minY = entry.height;
            while (!componentQueue.empty()) {
                const uint32_t index = componentQueue.back();
                componentQueue.pop_back();
                const uint32_t px = index % entry.width;
                const uint32_t py = index / entry.width;
                ++component.pixels;
                component.minX = std::min(component.minX, px);
                component.minY = std::min(component.minY, py);
                component.maxX = std::max(component.maxX, px);
                component.maxY = std::max(component.maxY, py);
                component.sumX += px;
                component.sumY += py;
                const uint32_t y0 = py > 0 ? py - 1u : py;
                const uint32_t y1 = std::min<uint32_t>(entry.height - 1u, py + 1u);
                const uint32_t x0 = px > 0 ? px - 1u : px;
                const uint32_t x1 = std::min<uint32_t>(entry.width - 1u, px + 1u);
                for (uint32_t ny = y0; ny <= y1; ++ny) {
                    for (uint32_t nx = x0; nx <= x1; ++nx) {
                        const uint32_t neighbor = ny * entry.width + nx;
                        if (entry.eyeParts.labels[neighbor] == label) {
                            entry.eyeParts.labels[neighbor] = static_cast<uint8_t>(label | 0x80u);
                            componentQueue.push_back(neighbor);
                        }
                    }
                }
            }
            component.centerX = component.pixels
                ? static_cast<float>(component.sumX / component.pixels) : 0.0f;
            component.centerY = component.pixels
                ? static_cast<float>(component.sumY / component.pixels) : 0.0f;
            const uint8_t slot = entry.eyeParts.componentCount[label];
            if (slot < 2) {
                entry.eyeParts.components[label][slot] = component;
                entry.eyeParts.componentCount[label] = slot + 1;
            } else {
                uint8_t smallest = entry.eyeParts.components[label][0].pixels <=
                    entry.eyeParts.components[label][1].pixels ? 0 : 1;
                if (component.pixels > entry.eyeParts.components[label][smallest].pixels)
                    entry.eyeParts.components[label][smallest] = component;
            }
        }
        if (entry.eyeParts.componentCount[label] == 2 &&
            entry.eyeParts.components[label][1].pixels >
            entry.eyeParts.components[label][0].pixels) {
            std::swap(entry.eyeParts.components[label][0],
                      entry.eyeParts.components[label][1]);
        }
    }
    // Remove the temporary visited bit after all components are measured.
    for (size_t i = 0; i < entry.eyeParts.labels.size(); ++i)
        entry.eyeParts.labels[i] &= 0x7Fu;
    for (uint8_t label = 1; label < 5; ++label) {
        const uint32_t n = entry.eyeParts.counts[label];
        if (n) {
            entry.eyeParts.centerX[label] = static_cast<float>(entry.eyeParts.sumX[label] / n);
            entry.eyeParts.centerY[label] = static_cast<float>(entry.eyeParts.sumY[label] / n);
        }
    }
    const bool hasIrisRegion = entry.eyeParts.componentCount[
        static_cast<uint8_t>(EyeSemanticPart::Iris)] > 0;
    const bool hasPupilRegion = entry.eyeParts.componentCount[
        static_cast<uint8_t>(EyeSemanticPart::Pupil)] > 0;
    const bool hasScleraPixels = sclera > std::max<uint32_t>(4u, count / 100u);
    entry.eyeParts.confidence =
        (hasIrisRegion && iris > std::max<uint32_t>(3u, count / 500u) ? 0.40f : 0.0f) +
        (hasPupilRegion && pupil > std::max<uint32_t>(2u, count / 1000u) ? 0.25f : 0.0f) +
        (hasScleraPixels ? 0.25f : 0.0f) +
        (brow > std::max<uint32_t>(2u, count / 300u) ? 0.10f : 0.0f);
    entry.eyeParts.analyzed=true;
}

// Shared bounded cache lets the procedural renderer detect a failed or
// evicted custom texture and keep the eye visible instead of suppressing it.
TextureCacheEntry g_eyeTextureCache[2];
uint32_t g_nextEyeTextureSlot = 0;

// One eye-motion snapshot is prepared per placement/frame and reused by every
// matrix pixel. This avoids repeating time-based gaze and blink calculations
// inside the hot pixel loop.
struct EyeFrameStateCache {
    const LedEffectConfig* effect = nullptr;
    uint32_t timeMs = 0;
    EyeOverlayState state;
    const EyeTextureDesign* textureDesign = nullptr;
    const EyeTextureDesign* previousTextureDesign = nullptr;
    float textureTransitionProgress = 1.0f;
    bool valid = false;
};
EyeFrameStateCache g_eyeFrameStateCache;

bool IsCustomTextureReady(const std::string& textureName, bool layeredOnly) {
    if (textureName.empty())
        return false;
    for (size_t i = 0; i < 2; ++i) {
        if (g_eyeTextureCache[i].name == textureName &&
            g_eyeTextureCache[i].layeredOnly == layeredOnly)
            return g_eyeTextureCache[i].valid;
    }
    return false;
}

TextureCacheEntry* GetOrLoadCustomTexture(
    const std::string& textureName,
    uint32_t timeMs,
    bool layeredOnly
) {
    if (textureName.empty())
        return nullptr;
        TextureCacheEntry* entry = nullptr;
        for (size_t i = 0; i < 2; ++i) {
            if (g_eyeTextureCache[i].name == textureName &&
                g_eyeTextureCache[i].layeredOnly == layeredOnly) {
                entry = &g_eyeTextureCache[i];
                // A missing/temporarily unreadable file is not retried per pixel.
                // Retry at most once every 3 seconds so adding a texture at runtime
                // can recover without causing repeated filesystem reads.
                if (!entry->valid && timeMs - entry->lastAttemptMs >= 3000u) {
                    entry->name.clear();
                    entry = nullptr;
                } else {
                    break;
                }
            }
        }
        if (entry == nullptr) {
            entry = &g_eyeTextureCache[g_nextEyeTextureSlot++ % 2u];
            entry->name = textureName;
            entry->layeredOnly = layeredOnly;
            entry->valid = false;
            entry->width = entry->height = 0;
            entry->pixels.clear();
            entry->irisPixels.clear();
            entry->eyeMask.clear();
            entry->irisLayerMask.clear();
            entry->pupilLayerMask.clear();
            entry->layeredIrisBounds[0] = EyeLayerBounds();
            entry->layeredIrisBounds[1] = EyeLayerBounds();
            entry->layeredPupilBounds[0] = EyeLayerBounds();
            entry->layeredPupilBounds[1] = EyeLayerBounds();
            entry->upperEyelidPixels.clear();
            entry->lowerEyelidPixels.clear();
            entry->hasLayeredEyelids = false;
            entry->irisPupilPairOnly = false;
            // Cache slots are reused for different texture names. Reset the
            // semantic analysis as well, otherwise the next texture can
            // inherit stale labels/components and skip its one-time analysis.
            entry->eyeParts = EyeSemanticAnalysis();
            entry->lastAttemptMs = timeMs;
    
            std::string data, token;
            // Registered eye designs are strict folder assets. Legacy
            // single-image mode is kept separate and never probes eye_designs.
            if (layeredOnly)
                LoadLayeredEyeSet(textureName, *entry);
            if (!layeredOnly && !entry->valid &&
                ProfileStorage::LoadTexturePng(textureName, data) &&
                !data.empty() && data.size() <= static_cast<size_t>(0x7fffffff)) {
                const stbi_uc* encoded =
                    reinterpret_cast<const stbi_uc*>(data.data());
                const int encodedSize = static_cast<int>(data.size());
                int w = 0, h = 0;
                // Reject oversized images before asking stb_image to allocate
                // the decoded bitmap, keeping peak memory bounded on Android.
                if (stbi_info_from_memory(encoded, encodedSize, &w, &h, nullptr) &&
                    w > 0 && w <= 1024 && h > 0 && h <= 1024) {
                    stbi_uc* decoded = stbi_load_from_memory(
                        encoded, encodedSize, &w, &h, nullptr, STBI_rgb_alpha
                    );
                    if (decoded != nullptr) {
                        const size_t decodedBytes =
                            static_cast<size_t>(w) * static_cast<size_t>(h) * 4u;
                        entry->pixels.resize(decodedBytes);
                        std::memcpy(entry->pixels.data(), decoded, decodedBytes);
                        entry->width = static_cast<uint16_t>(w);
                        entry->height = static_cast<uint16_t>(h);
                        entry->valid = true;
                        stbi_image_free(decoded);
                    }
                }
            }
            if (!layeredOnly && !entry->valid &&
                ProfileStorage::LoadTexturePpm(textureName, data)) {
                size_t pos = 0;
                if (ReadPpmToken(data, pos, token) && token == "P3" &&
                    ReadPpmToken(data, pos, token)) {
                    const int w = std::atoi(token.c_str());
                    if (ReadPpmToken(data, pos, token)) {
                        const int h = std::atoi(token.c_str());
                        if (ReadPpmToken(data, pos, token)) {
                            const int maxValue = std::atoi(token.c_str());
                            if (w > 0 && w <= 1024 && h > 0 && h <= 1024 &&
                                maxValue > 0 && maxValue <= 255) {
                                const size_t pixelCount =
                                    static_cast<size_t>(w) * static_cast<size_t>(h);
                                entry->pixels.assign(pixelCount * 4u, 0);
                                bool ok = true;
                                for (size_t i = 0; i < pixelCount * 3u; ++i) {
                                    if (!ReadPpmToken(data, pos, token)) {
                                        ok = false;
                                        break;
                                    }
                                    const int value = std::atoi(token.c_str());
                                    if (value < 0 || value > maxValue) {
                                        ok = false;
                                        break;
                                    }
                                    entry->pixels[(i / 3u) * 4u + (i % 3u)] =
                                        static_cast<uint8_t>((value * 255) / maxValue);
                                }
                                if (ok) {
                                    for (size_t i = 0; i < pixelCount; ++i)
                                        entry->pixels[i * 4u + 3u] = 255;
                                    entry->width = static_cast<uint16_t>(w);
                                    entry->height = static_cast<uint16_t>(h);
                                    entry->valid = true;
                                } else {
                                    entry->pixels.clear();
                                }
                            }
                        }
                    }
                }
            }
        }
    
        // Numbered transparent iris/pupil layers have exact alpha geometry.
        // Color-based classification is reserved for flattened legacy art.
        if (entry->valid && !entry->irisPupilPairOnly &&
            !entry->eyeParts.analyzed)
            AnalyzeEyeSemanticParts(*entry);
        return entry;
}


bool FindSemanticRingSample(
    const TextureCacheEntry* entry,
    bool pairedEyes,
    bool leftEye,
    uint8_t targetLabel,
    float centerX,
    float centerY,
    float directionX,
    float directionY,
    float radiusX,
    float radiusY,
    float& resultU,
    float& resultV
) {
    if (entry == nullptr || entry->width == 0 || entry->height == 0 ||
        entry->eyeParts.labels.empty())
        return false;
    const float directionLength = std::sqrt(
        directionX * directionX + directionY * directionY);
    if (directionLength < 0.0001f)
        return false;
    directionX /= directionLength;
    directionY /= directionLength;
    for (uint8_t probe = 0; probe < 8; ++probe) {
        const float scale = 1.10f + 0.16f * probe;
        const float candidateU = centerX + directionX * scale * radiusX;
        const float candidateV = centerY + directionY * scale * radiusY;
        if (candidateU <= 0.0f || candidateU >= 1.0f ||
            candidateV <= 0.0f || candidateV >= 1.0f)
            continue;
        const float fullU = !pairedEyes ? candidateU :
            (leftEye ? candidateU * 0.5f : 0.5f + candidateU * 0.5f);
        const uint32_t px = std::min<uint32_t>(
            entry->width - 1u,
            static_cast<uint32_t>(fullU * entry->width));
        const uint32_t py = std::min<uint32_t>(
            entry->height - 1u,
            static_cast<uint32_t>(candidateV * entry->height));
        const size_t labelIndex = static_cast<size_t>(py) * entry->width + px;
        if (labelIndex < entry->eyeParts.labels.size() &&
            entry->eyeParts.labels[labelIndex] == targetLabel) {
            resultU = candidateU;
            resultV = candidateV;
            return true;
        }
    }
    return false;
}

void ApplyCustomTexture(
    const LedEffectConfig& effect,
    const std::string& textureName,
    const EyeTextureDesign* design,
    const LedMatrixConfig& matrix,
    uint16_t column,
    uint16_t row,
    uint32_t timeMs,
    float speed,
    EyeMotion eyeMotion,
    float blinkAmount,
    MatrixPixelOutput& output
) {
    if (textureName.empty() || matrix.columns == 0 ||
        matrix.rows == 0 || !output.visible)
        return;

    // Two bounded decoded-image slots cap the legacy/composite RGBA texture
    // memory at 8 MiB. Layered eyelids use compact RGBA4444 buffers (2 bytes
    // per pixel per lid). Image decoding/allocation occurs only on cache load.
    TextureCacheEntry* entry = GetOrLoadCustomTexture(textureName, timeMs, design != nullptr);
    if (entry == nullptr || !entry->valid)
        return;
    bool clipLayeredEye = false;
    float layeredDestinationU = 0.5f;
    float layeredDestinationV = 0.5f;
    float layeredIrisMoveX = 0.0f;
    float layeredIrisMoveY = 0.0f;
    bool layeredEyePaired = false;
    bool layeredEyeLeft = true;
    bool layeredDestinationInsideIris = false;
    const std::vector<uint8_t>* samplePixels = &entry->pixels;
    bool forceTransparentSample = false;
    float u = (static_cast<float>(column) + 0.5f) /
        static_cast<float>(matrix.columns);
    float v = (static_cast<float>(row) + 0.5f) /
        static_cast<float>(matrix.rows);
    if (effect.type == LedEffectType::StroboEyes) {
        // Keep the authored eye artwork fixed. Only a calibrated iris region
        // (including its pupil) is translated; the complete texture is never
        // scaled, mirrored, or shifted to simulate gaze.
        // Matrix halves are two render destinations, not two texture halves.
        // Both eyes sample the complete single-eye PNG canvas.
        const bool singleEyeAsset = entry->irisPupilPairOnly;
        const bool pairedEyes = singleEyeAsset && matrix.columns >= 2u;
        const bool leftEye = !pairedEyes || column < (matrix.columns / 2u);
        layeredEyePaired = pairedEyes;
        layeredEyeLeft = leftEye;
        const float localU = !pairedEyes ? u :
            (leftEye ? u * 2.0f : (u - 0.5f) * 2.0f);
        const float eyeV = v;
        clipLayeredEye = !entry->eyeMask.empty();
        layeredDestinationU = singleEyeAsset ? localU : (!pairedEyes ? localU :
            (leftEye ? localU * 0.5f : 0.5f + localU * 0.5f));
        layeredDestinationV = eyeV;
        const bool hasDesignMapping =
            design != nullptr && design->mappingConfigured;
        // The effect-level UV controls are the live manual fallback for an
        // uncalibrated design. Previously the mere presence of a design caused
        // its untouched defaults to shadow these controls, so slider changes
        // appeared to do nothing.
        float irisCenterX = hasDesignMapping
            ? design->irisCenterX : effect.eyeTextureIrisCenterX;
        float irisCenterY = hasDesignMapping
            ? design->irisCenterY : effect.eyeTextureIrisCenterY;
        float irisRadiusX = hasDesignMapping
            ? design->irisRadiusX : effect.eyeTextureIrisRadiusX;
        float irisRadiusY = hasDesignMapping
            ? design->irisRadiusY : effect.eyeTextureIrisRadiusY;
        const bool effectIrisUvCustomized =
            std::fabs(effect.eyeTextureIrisCenterX - 0.50f) > 0.0001f ||
            std::fabs(effect.eyeTextureIrisCenterY - 0.50f) > 0.0001f ||
            std::fabs(effect.eyeTextureIrisRadiusX - 0.25f) > 0.0001f ||
            std::fabs(effect.eyeTextureIrisRadiusY - 0.30f) > 0.0001f;
        const bool effectPupilUvCustomized =
            std::fabs(effect.eyeTexturePupilCenterX - 0.50f) > 0.0001f ||
            std::fabs(effect.eyeTexturePupilCenterY - 0.50f) > 0.0001f ||
            std::fabs(effect.eyeTexturePupilRadiusX - 0.10f) > 0.0001f ||
            std::fabs(effect.eyeTexturePupilRadiusY - 0.14f) > 0.0001f;
        bool hasMapping = hasDesignMapping || effectIrisUvCustomized;
        const uint8_t layeredEyeSlot = leftEye ? 0u : 1u;
        const EyeLayerBounds& authoredIrisBounds =
            entry->layeredIrisBounds[layeredEyeSlot];
        const float sourceIrisCenterX = authoredIrisBounds.valid
            ? authoredIrisBounds.centerX : irisCenterX;
        const float sourceIrisCenterY = authoredIrisBounds.valid
            ? authoredIrisBounds.centerY : irisCenterY;
        const float sourceIrisRadiusX = authoredIrisBounds.valid
            ? authoredIrisBounds.radiusX : irisRadiusX;
        const float sourceIrisRadiusY = authoredIrisBounds.valid
            ? authoredIrisBounds.radiusY : irisRadiusY;
        const bool hasAuthoredIrisBounds =
            !hasDesignMapping && !effectIrisUvCustomized &&
            authoredIrisBounds.valid;
        if (hasAuthoredIrisBounds) {
            irisCenterX = authoredIrisBounds.centerX;
            irisCenterY = authoredIrisBounds.centerY;
            irisRadiusX = authoredIrisBounds.radiusX;
            irisRadiusY = authoredIrisBounds.radiusY;
            hasMapping = true;
        }
        const bool tryAutomaticMapping = !hasMapping;
        // Numbered transparent layers already provide exact iris/pupil bounds.
        // Semantic detection remains available only for flattened legacy art.
        if (tryAutomaticMapping && !entry->irisPupilPairOnly &&
            entry->eyeParts.confidence >= 0.90f &&
            entry->eyeParts.componentCount[
                static_cast<uint8_t>(EyeSemanticPart::Iris)] > 0) {
            const uint8_t irisLabel = static_cast<uint8_t>(EyeSemanticPart::Iris);
            const uint32_t halfStart = !pairedEyes || leftEye ? 0u : entry->width / 2u;
            const uint32_t halfEnd = !pairedEyes ? entry->width :
                (leftEye ? entry->width / 2u : entry->width);
            const EyeComponentBounds* best = nullptr;
            for (uint8_t i = 0; i < entry->eyeParts.componentCount[irisLabel]; ++i) {
                const EyeComponentBounds& candidate =
                    entry->eyeParts.components[irisLabel][i];
                if (candidate.centerX >= halfStart && candidate.centerX < halfEnd &&
                    (best == nullptr || candidate.pixels > best->pixels))
                    best = &candidate;
            }
            if (best != nullptr && best->pixels >= 3u) {
                const float halfWidth = static_cast<float>(halfEnd - halfStart);
                irisCenterX = (best->centerX - static_cast<float>(halfStart)) / halfWidth;
                irisCenterY = best->centerY / static_cast<float>(entry->height);
                irisRadiusX = std::max(0.015f,
                    static_cast<float>(best->maxX - best->minX + 1u) /
                    (2.0f * halfWidth));
                irisRadiusY = std::max(0.015f,
                    static_cast<float>(best->maxY - best->minY + 1u) /
                    (2.0f * static_cast<float>(entry->height)));

                // Validate the candidate in this eye half, not merely against
                // global texture confidence. This prevents one valid eye from
                // accidentally authorizing a false iris in the other half.
                bool hasNearbyPupil = false;
                const uint8_t pupilLabel =
                    static_cast<uint8_t>(EyeSemanticPart::Pupil);
                for (uint8_t i = 0;
                     i < entry->eyeParts.componentCount[pupilLabel]; ++i) {
                    const EyeComponentBounds& candidate =
                        entry->eyeParts.components[pupilLabel][i];
                    if (candidate.pixels < 2u ||
                        candidate.centerX < halfStart ||
                        candidate.centerX >= halfEnd)
                        continue;
                    const float candidateX =
                        (candidate.centerX + 0.5f -
                         static_cast<float>(halfStart)) / halfWidth;
                    const float candidateY =
                        (candidate.centerY + 0.5f) /
                        static_cast<float>(entry->height);
                    const float dx =
                        (candidateX - irisCenterX) / irisRadiusX;
                    const float dy =
                        (candidateY - irisCenterY) / irisRadiusY;
                    if (dx * dx + dy * dy < 0.70f) {
                        hasNearbyPupil = true;
                        break;
                    }
                }

                bool hasScleraInEye = false;
                const uint8_t scleraLabel =
                    static_cast<uint8_t>(EyeSemanticPart::Sclera);
                for (uint8_t i = 0;
                     i < entry->eyeParts.componentCount[scleraLabel]; ++i) {
                    const EyeComponentBounds& candidate =
                        entry->eyeParts.components[scleraLabel][i];
                    if (candidate.maxX >= halfStart &&
                        candidate.minX < halfEnd &&
                        candidate.pixels > 4u) {
                        hasScleraInEye = true;
                        break;
                    }
                }
                hasMapping = hasNearbyPupil && hasScleraInEye;
            }
        }
        // Explicit effect defaults remain a fallback only when no per-texture
        // design exists. An uncalibrated design with weak detection stays still.
        if (!hasMapping && design == nullptr)
            hasMapping = true;

        if (hasMapping && irisRadiusX > 0.001f && irisRadiusY > 0.001f) {
            float gazeX = 0.0f;
            float gazeY = 0.0f;
            ResolveEyeGaze(effect, timeMs, speed, eyeMotion, gazeX, gazeY);

            const float irisMoveX = gazeX * irisRadiusX * 0.68f;
            const float irisMoveY = gazeY * irisRadiusY * 0.68f;
            layeredIrisMoveX = irisMoveX;
            layeredIrisMoveY = irisMoveY;
            const float sourceDx = (localU - sourceIrisCenterX) / sourceIrisRadiusX;
            const float sourceDy = (v - sourceIrisCenterY) / sourceIrisRadiusY;
            const float destinationDx =
                (localU - irisCenterX - irisMoveX) / irisRadiusX;
            const float destinationDy =
                (v - irisCenterY - irisMoveY) / irisRadiusY;
            const bool inSourceIris =
                sourceDx * sourceDx + sourceDy * sourceDy <= 1.0f;
            const bool inDestinationIris =
                destinationDx * destinationDx +
                destinationDy * destinationDy <= 1.0f;
            layeredDestinationInsideIris = inDestinationIris;

            float sampleLocalU = localU;
            float sampleV = v;
            // A flattened PNG has no hidden layer behind the iris. When the
            // iris moves, sampling a fixed-radius ring can land on another
            // iris-colored pixel and leave a second, stationary iris behind.
            // Prefer a nearby pixel already classified as sclera. This lookup
            // is bounded to eight probes and runs only for pixels in the old
            // iris footprint; no per-frame buffer or allocation is needed.
            if (inDestinationIris) {
                // Resample the authored iris bounds into the live target
                // size/position controls while retaining the source PNG art.
                sampleLocalU = sourceIrisCenterX +
                    (localU - irisCenterX - irisMoveX) *
                    (sourceIrisRadiusX / irisRadiusX);
                sampleV = sourceIrisCenterY +
                    (v - irisCenterY - irisMoveY) *
                    (sourceIrisRadiusY / irisRadiusY);
            } else if (inSourceIris) {
                if (entry->irisPupilPairOnly) {
                    // This PNG contains only iris/pupil. Reveal the procedural
                    // eyeball where the iris has moved away; do not leave a ghost.
                    forceTransparentSample = true;
                } else if (!FindSemanticRingSample(entry, pairedEyes, leftEye,
                        static_cast<uint8_t>(EyeSemanticPart::Sclera),
                        sourceIrisCenterX, sourceIrisCenterY, sourceDx, sourceDy,
                        sourceIrisRadiusX, sourceIrisRadiusY,
                        sampleLocalU, sampleV)) {
                    const float radius = std::sqrt(
                        sourceDx * sourceDx + sourceDy * sourceDy);
                    const float scale = radius > 0.0001f
                        ? 1.18f / radius : 1.18f;
                    sampleLocalU =
                        sourceIrisCenterX + sourceDx * scale * sourceIrisRadiusX;
                    sampleV =
                        sourceIrisCenterY + sourceDy * scale * sourceIrisRadiusY;
                }
            }

            // Find the pupil component belonging to this eye. Its movement is
            // a second transform layered over the iris, not a whole-texture
            // zoom or a mirror operation.
            float pupilCenterX = hasDesignMapping
                ? design->pupilCenterX : effect.eyeTexturePupilCenterX;
            float pupilCenterY = hasDesignMapping
                ? design->pupilCenterY : effect.eyeTexturePupilCenterY;
            float pupilRadiusX = hasDesignMapping
                ? design->pupilRadiusX : effect.eyeTexturePupilRadiusX;
            float pupilRadiusY = hasDesignMapping
                ? design->pupilRadiusY : effect.eyeTexturePupilRadiusY;
            bool hasPupil = (hasDesignMapping || effectPupilUvCustomized) &&
                pupilRadiusX > 0.001f && pupilRadiusY > 0.001f;
            const EyeLayerBounds& authoredPupilBounds =
                entry->layeredPupilBounds[layeredEyeSlot];
            const float sourcePupilCenterX = authoredPupilBounds.valid
                ? authoredPupilBounds.centerX : pupilCenterX;
            const float sourcePupilCenterY = authoredPupilBounds.valid
                ? authoredPupilBounds.centerY : pupilCenterY;
            const float sourcePupilRadiusX = authoredPupilBounds.valid
                ? authoredPupilBounds.radiusX : pupilRadiusX;
            const float sourcePupilRadiusY = authoredPupilBounds.valid
                ? authoredPupilBounds.radiusY : pupilRadiusY;
            if (!hasDesignMapping && !effectPupilUvCustomized &&
                authoredPupilBounds.valid) {
                pupilCenterX = authoredPupilBounds.centerX;
                pupilCenterY = authoredPupilBounds.centerY;
                pupilRadiusX = authoredPupilBounds.radiusX;
                pupilRadiusY = authoredPupilBounds.radiusY;
                hasPupil = true;
            }
            if (!hasPupil) {
                const uint8_t pupilLabel = static_cast<uint8_t>(EyeSemanticPart::Pupil);
                const uint32_t halfStart = !pairedEyes || leftEye ? 0u : entry->width / 2u;
                const uint32_t halfEnd = !pairedEyes ? entry->width :
                    (leftEye ? entry->width / 2u : entry->width);
                const float halfWidth = static_cast<float>(std::max<uint32_t>(1u, halfEnd-halfStart));
                const EyeComponentBounds* bestPupil = nullptr;
                float bestDistance = 1000000.0f;
                for (uint8_t i = 0; i < entry->eyeParts.componentCount[pupilLabel]; ++i) {
                    const EyeComponentBounds& candidate = entry->eyeParts.components[pupilLabel][i];
                    if (candidate.centerX < halfStart || candidate.centerX >= halfEnd)
                        continue;
                    const float cx = (candidate.centerX + 0.5f - halfStart) / halfWidth;
                    const float cy = (candidate.centerY + 0.5f) / entry->height;
                    const float dx = (cx - irisCenterX) / irisRadiusX;
                    const float dy = (cy - irisCenterY) / irisRadiusY;
                    const float distance = dx * dx + dy * dy;
                    if (distance < 0.70f && distance < bestDistance) {
                        bestDistance = distance;
                        bestPupil = &candidate;
                    }
                }
                if (bestPupil != nullptr && bestPupil->pixels >= 2u) {
                    pupilCenterX = (bestPupil->centerX + 0.5f - halfStart) / halfWidth;
                    pupilCenterY = (bestPupil->centerY + 0.5f) / entry->height;
                    pupilRadiusX = std::max(0.008f,
                        static_cast<float>(bestPupil->maxX-bestPupil->minX+1u) /
                        (2.0f * halfWidth));
                    pupilRadiusY = std::max(0.008f,
                        static_cast<float>(bestPupil->maxY-bestPupil->minY+1u) /
                        (2.0f * entry->height));
                    hasPupil = true;
                }
            }

            if (hasPupil) {
                // The iris follows 68% of the gaze vector; the pupil receives
                // the remaining 32%, allowing a distinct pupil-in-iris shift.
                const float pupilExtraX = gazeX * irisRadiusX * 0.32f;
                const float pupilExtraY = gazeY * irisRadiusY * 0.32f;
                const float pupilDestX = pupilCenterX + irisMoveX + pupilExtraX;
                const float pupilDestY = pupilCenterY + irisMoveY + pupilExtraY;
                const float pdx = (localU - pupilDestX) / pupilRadiusX;
                const float pdy = (v - pupilDestY) / pupilRadiusY;
                const bool inDestinationPupil = pdx*pdx + pdy*pdy <= 1.0f;
                const float sourcePdx = (localU - sourcePupilCenterX) / sourcePupilRadiusX;
                const float sourcePdy = (v - sourcePupilCenterY) / sourcePupilRadiusY;
                const bool inOldPupil = sourcePdx*sourcePdx + sourcePdy*sourcePdy <= 1.0f;
                if (inDestinationPupil) {
                    // Independently scale and reposition the pupil over the
                    // iris; its source center remains the PNG-authored center.
                    sampleLocalU = sourcePupilCenterX +
                        (localU - pupilDestX) * (sourcePupilRadiusX / pupilRadiusX);
                    sampleV = sourcePupilCenterY +
                        (v - pupilDestY) * (sourcePupilRadiusY / pupilRadiusY);
                } else if (inOldPupil) {
                    if (entry->irisPupilPairOnly &&
                        entry->irisPixels.size() == static_cast<size_t>(entry->width) *
                            entry->height * 4u) {
                        // Restore the exact iris layer beneath the old pupil.
                        // This avoids a dark pupil ghost after independent movement.
                        samplePixels = &entry->irisPixels;
                        sampleLocalU = localU;
                        sampleV = v;
                    } else if (!FindSemanticRingSample(entry, pairedEyes, leftEye,
                            static_cast<uint8_t>(EyeSemanticPart::Iris),
                            sourcePupilCenterX, sourcePupilCenterY,
                            sourcePdx, sourcePdy,
                            sourcePupilRadiusX, sourcePupilRadiusY,
                            sampleLocalU, sampleV)) {
                        const float radius = std::sqrt(
                            sourcePdx * sourcePdx + sourcePdy * sourcePdy);
                        const float scale = radius > 0.0001f
                            ? 1.20f / radius : 1.20f;
                        sampleLocalU = sourcePupilCenterX +
                            sourcePdx * scale * sourcePupilRadiusX;
                        sampleV = sourcePupilCenterY +
                            sourcePdy * scale * sourcePupilRadiusY;
                    }
                }
            }

            sampleLocalU = Clamp01(sampleLocalU);
            sampleV = Clamp01(sampleV);
            u = singleEyeAsset ? sampleLocalU : (!pairedEyes ? sampleLocalU :
                (leftEye ? sampleLocalU * 0.5f :
                    0.5f + sampleLocalU * 0.5f));
            v = sampleV;
        }

        // The blink aperture is applied after independent eyelid layers have
        // been composited, so authored lids remain visible while closing.
    }

    // Layered iris/pupil PNGs are authored artwork, not a soft photo
    // texture. Bilinear interpolation made fine lines and pupil edges look
    // washed out after the 64x64 matrix downsample. Use point sampling for
    // these layered assets; keep bilinear filtering for legacy flattened art.
    const float fx = Clamp01(u) * static_cast<float>(entry->width - 1u);
    const float fy = Clamp01(v) * static_cast<float>(entry->height - 1u);
    const std::vector<uint8_t>& pixels =
        samplePixels != nullptr && samplePixels->size() == entry->pixels.size()
            ? *samplePixels : entry->pixels;
    uint8_t sampledRed = 0u;
    uint8_t sampledGreen = 0u;
    uint8_t sampledBlue = 0u;
    uint8_t sampledAlpha = 0u;
    if (entry->irisPupilPairOnly) {
        const uint16_t sx = static_cast<uint16_t>(std::min<float>(
            static_cast<float>(entry->width - 1u), std::floor(fx + 0.5f)));
        const uint16_t sy = static_cast<uint16_t>(std::min<float>(
            static_cast<float>(entry->height - 1u), std::floor(fy + 0.5f)));
        const size_t index = (static_cast<size_t>(sy) * entry->width + sx) * 4u;
        sampledRed = pixels[index];
        sampledGreen = pixels[index + 1u];
        sampledBlue = pixels[index + 2u];
        sampledAlpha = pixels[index + 3u];
    } else {
        const uint16_t x0 = static_cast<uint16_t>(fx);
        const uint16_t y0 = static_cast<uint16_t>(fy);
        const uint16_t x1 = static_cast<uint16_t>(x0 + (x0 + 1u < entry->width ? 1u : 0u));
        const uint16_t y1 = static_cast<uint16_t>(y0 + (y0 + 1u < entry->height ? 1u : 0u));
        const float tx = fx - static_cast<float>(x0);
        const float ty = fy - static_cast<float>(y0);
        const size_t i00 = (static_cast<size_t>(y0) * entry->width + x0) * 4u;
        const size_t i10 = (static_cast<size_t>(y0) * entry->width + x1) * 4u;
        const size_t i01 = (static_cast<size_t>(y1) * entry->width + x0) * 4u;
        const size_t i11 = (static_cast<size_t>(y1) * entry->width + x1) * 4u;
        const auto sample = [&](size_t channel) {
            const float top = pixels[i00 + channel] * (1.0f - tx) +
                pixels[i10 + channel] * tx;
            const float bottom = pixels[i01 + channel] * (1.0f - tx) +
                pixels[i11 + channel] * tx;
            return ClampColor(top * (1.0f - ty) + bottom * ty);
        };
        sampledRed = sample(0);
        sampledGreen = sample(1);
        sampledBlue = sample(2);
        sampledAlpha = sample(3);
    }
    if (forceTransparentSample)
        sampledAlpha = 0u;
    // Apply independent live tint to the authored iris and pupil regions.
    // Tint is applied to the PNG sample before compositing over the procedural sclera.
    if (effect.type == LedEffectType::StroboEyes &&
        !entry->irisLayerMask.empty() &&
        entry->irisLayerMask.size() == static_cast<size_t>(entry->width) * entry->height) {
        const uint32_t tintX = std::min<uint32_t>(entry->width - 1u,
            static_cast<uint32_t>(Clamp01(u) * (entry->width - 1u) + 0.5f));
        const uint32_t tintY = std::min<uint32_t>(entry->height - 1u,
            static_cast<uint32_t>(Clamp01(v) * (entry->height - 1u) + 0.5f));
        const size_t tintIndex = static_cast<size_t>(tintY) * entry->width + tintX;
        const bool tintPupil = !entry->pupilLayerMask.empty() &&
            entry->pupilLayerMask[tintIndex] > 0u;
        if (entry->irisLayerMask[tintIndex] > 0u) {
            const uint8_t tr = tintPupil ? effect.eyePupilRed : effect.eyeIrisRed;
            const uint8_t tg = tintPupil ? effect.eyePupilGreen : effect.eyeIrisGreen;
            const uint8_t tb = tintPupil ? effect.eyePupilBlue : effect.eyeIrisBlue;
            sampledRed = static_cast<uint8_t>((static_cast<uint16_t>(sampledRed) * tr) / 255u);
            sampledGreen = static_cast<uint8_t>((static_cast<uint16_t>(sampledGreen) * tg) / 255u);
            sampledBlue = static_cast<uint8_t>((static_cast<uint16_t>(sampledBlue) * tb) / 255u);
        }
    }
    if (entry->irisPupilPairOnly) {
        // Transparent regions reveal the procedural sclera and selected eye shape.
        const uint16_t alpha = sampledAlpha;
        const uint16_t inverseAlpha = 255u - alpha;
        output.red = static_cast<uint8_t>((sampledRed * alpha + output.red * inverseAlpha) / 255u);
        output.green = static_cast<uint8_t>((sampledGreen * alpha + output.green * inverseAlpha) / 255u);
        output.blue = static_cast<uint8_t>((sampledBlue * alpha + output.blue * inverseAlpha) / 255u);
        // Keep the underlying eye's alpha; only the custom iris/pupil is blended.
    } else {
        output.red = sampledRed;
        output.green = sampledGreen;
        output.blue = sampledBlue;
        output.alpha = static_cast<uint8_t>(
            (static_cast<uint16_t>(output.alpha) * sampledAlpha) / 255u
        );
    }
    // Clip translated iris/pupil pixels at their destination against the
    // authored eyeball alpha. This preserves half-circle and sleepy silhouettes.
    if (clipLayeredEye &&
        entry->eyeMask.size() == static_cast<size_t>(entry->width) * entry->height &&
        !entry->irisLayerMask.empty() && !entry->pupilLayerMask.empty()) {
        const uint32_t sourceX = std::min<uint32_t>(entry->width - 1u,
            static_cast<uint32_t>(Clamp01(u) * (entry->width - 1u) + 0.5f));
        const uint32_t sourceY = std::min<uint32_t>(entry->height - 1u,
            static_cast<uint32_t>(Clamp01(v) * (entry->height - 1u) + 0.5f));
        const size_t sourceIndex = static_cast<size_t>(sourceY) * entry->width + sourceX;
        if (entry->irisLayerMask[sourceIndex] > 0u ||
            entry->pupilLayerMask[sourceIndex] > 0u) {
            const uint32_t destX = std::min<uint32_t>(entry->width - 1u,
                static_cast<uint32_t>(Clamp01(layeredDestinationU) *
                    (entry->width - 1u) + 0.5f));
            const uint32_t destY = std::min<uint32_t>(entry->height - 1u,
                static_cast<uint32_t>(Clamp01(layeredDestinationV) *
                    (entry->height - 1u) + 0.5f));
            const size_t destIndex = static_cast<size_t>(destY) * entry->width + destX;
            output.alpha = static_cast<uint8_t>(
                (static_cast<uint16_t>(output.alpha) * entry->eyeMask[destIndex]) / 255u);
            if (entry->pupilLayerMask[sourceIndex] > 0u) {
                // The pupil's destination must remain inside the translated
                // iris, not merely inside the static eyeball silhouette.
                const float destinationLocalU = !layeredEyePaired
                    ? layeredDestinationU
                    : (layeredEyeLeft ? layeredDestinationU * 2.0f
                        : (layeredDestinationU - 0.5f) * 2.0f);
                const float irisSourceLocalU = Clamp01(
                    destinationLocalU - layeredIrisMoveX);
                const float irisSourceV = Clamp01(
                    layeredDestinationV - layeredIrisMoveY);
                const float irisSourceFullU = entry->irisPupilPairOnly
                    ? irisSourceLocalU
                    : (!layeredEyePaired ? irisSourceLocalU
                        : (layeredEyeLeft ? irisSourceLocalU * 0.5f
                            : 0.5f + irisSourceLocalU * 0.5f));
                const uint32_t irisX = std::min<uint32_t>(entry->width - 1u,
                    static_cast<uint32_t>(irisSourceFullU *
                        (entry->width - 1u) + 0.5f));
                const uint32_t irisY = std::min<uint32_t>(entry->height - 1u,
                    static_cast<uint32_t>(irisSourceV *
                        (entry->height - 1u) + 0.5f));
                const size_t irisIndex =
                    static_cast<size_t>(irisY) * entry->width + irisX;
                if (entry->irisPupilPairOnly) {
                    // The paired PNG already clips pupil alpha to the iris.
                    // Also constrain its destination to the live iris aperture.
                    if (!layeredDestinationInsideIris)
                        output.alpha = 0;
                } else {
                    output.alpha = static_cast<uint8_t>(
                        (static_cast<uint16_t>(output.alpha) *
                         entry->irisLayerMask[irisIndex]) / 255u);
                }
            }
        }
    }
    // Animate the two authored eyelid layers independently. The upper lid
    // travels down and the lower lid travels up; the source PNGs remain static.
    bool eyelidPixelVisible = false;
    if (effect.type == LedEffectType::StroboEyes && entry->hasLayeredEyelids) {
        const float close = Clamp01(blinkAmount);
        const float upperV = Clamp01(layeredDestinationV - close * 0.18f);
        const float lowerV = Clamp01(layeredDestinationV + close * 0.18f);
        const auto blendPackedLayer = [&](const std::vector<uint16_t>& layer,
                                          float sampleU, float sampleV) {
            if (layer.size() != static_cast<size_t>(entry->width) * entry->height)
                return false;
            const uint32_t sx = std::min<uint32_t>(entry->width - 1u,
                static_cast<uint32_t>(Clamp01(sampleU) * (entry->width - 1u) + 0.5f));
            const uint32_t sy = std::min<uint32_t>(entry->height - 1u,
                static_cast<uint32_t>(Clamp01(sampleV) * (entry->height - 1u) + 0.5f));
            const uint16_t packed = layer[static_cast<size_t>(sy) * entry->width + sx];
            const uint8_t sr = static_cast<uint8_t>(((packed >> 12u) & 0x0Fu) * 17u);
            const uint8_t sg = static_cast<uint8_t>(((packed >> 8u) & 0x0Fu) * 17u);
            const uint8_t sb = static_cast<uint8_t>(((packed >> 4u) & 0x0Fu) * 17u);
            const uint8_t sa = static_cast<uint8_t>((packed & 0x0Fu) * 17u);
            if (sa == 0u) return false;
            const float sourceAlpha = sa / 255.0f;
            const float destAlpha = output.alpha / 255.0f;
            const float outAlpha = sourceAlpha + destAlpha * (1.0f - sourceAlpha);
            if (outAlpha <= 0.0001f) return false;
            output.red = static_cast<uint8_t>(std::min(255.0f,
                (sr * sourceAlpha + output.red * destAlpha * (1.0f - sourceAlpha)) / outAlpha));
            output.green = static_cast<uint8_t>(std::min(255.0f,
                (sg * sourceAlpha + output.green * destAlpha * (1.0f - sourceAlpha)) / outAlpha));
            output.blue = static_cast<uint8_t>(std::min(255.0f,
                (sb * sourceAlpha + output.blue * destAlpha * (1.0f - sourceAlpha)) / outAlpha));
            output.alpha = static_cast<uint8_t>(outAlpha * 255.0f + 0.5f);
            return true;
        };
        const bool upperVisible = blendPackedLayer(
            entry->upperEyelidPixels, layeredDestinationU, upperV);
        const bool lowerVisible = blendPackedLayer(
            entry->lowerEyelidPixels, layeredDestinationU, lowerV);
        eyelidPixelVisible = upperVisible || lowerVisible;
        // A lid may occupy transparent pixels outside the base eyeball
        // composite. Its own non-zero alpha must therefore make this LED
        // sample visible instead of inheriting the transparent base state.
        if (eyelidPixelVisible && output.alpha > 0u)
            output.visible = true;
    }
    if (effect.type == LedEffectType::StroboEyes) {
        const float close = Clamp01(blinkAmount);
        if (close > 0.001f) {
            const float localEyeU = (layeredDestinationU -
                (matrix.columns >= 2 ? (column < (matrix.columns + 1u) / 2u ? 0.0f : 0.5f) : 0.0f)) *
                (matrix.columns >= 2 ? 2.0f : 1.0f);
            const float eyeX = (localEyeU - 0.5f) * 2.0f;
            const float curve = 0.72f + 0.28f * std::sqrt(
                std::max(0.0f, 1.0f - eyeX * eyeX));
            const float halfOpening = 0.5f * (1.0f - close * 0.96f) * curve;
            if (std::fabs(layeredDestinationV - 0.5f) > halfOpening &&
                !eyelidPixelVisible) {
                output.visible = false;
                output.alpha = 0;
                return;
            }
        }
    }
    output.visible = output.visible && output.alpha > 0;
}

struct TtfFontCacheEntry {
    std::string name;
    // 2x supersampled glyph atlas; layout remains 10x14 logical cells.
    uint8_t glyphs[95][28][20] = {};
    bool valid = false;
};

const TtfFontCacheEntry* FindTtfFont(const std::string& fontName) {
    static TtfFontCacheEntry cache[4];
    static uint32_t nextSlot = 0;
    if (fontName.size() <= 4 || fontName.compare(0, 4, "ttf_") != 0)
        return nullptr;
    const std::string shortName = fontName.substr(4);
    for (size_t i = 0; i < 4; ++i) {
        if (cache[i].name == shortName)
            return cache[i].valid ? &cache[i] : nullptr;
    }
    TtfFontCacheEntry& entry = cache[nextSlot++ % 4u];
    entry.name = shortName;
    entry.valid = false;
    std::memset(entry.glyphs, 0, sizeof(entry.glyphs));
    std::string bytes;
    if (!ProfileStorage::LoadFontTrueType(shortName, bytes))
        return nullptr;
    stbtt_fontinfo font;
    const unsigned char* data = reinterpret_cast<const unsigned char*>(bytes.data());
    const int offset = stbtt_GetFontOffsetForIndex(data, 0);
    if (offset < 0 || !stbtt_InitFont(&font, data, offset))
        return nullptr;
    const float scale = stbtt_ScaleForPixelHeight(&font, 28.0f);
    if (!(scale > 0.0f)) return nullptr;
    for (int glyph = 0; glyph < 95; ++glyph) {
        const int codepoint = glyph + 32;
        int width = 0, height = 0, xoff = 0, yoff = 0;
        unsigned char* bitmap = stbtt_GetCodepointBitmap(
            &font, scale, scale, codepoint, &width, &height, &xoff, &yoff);
        if (bitmap == nullptr) continue;
        const int baseline = 22;
        for (int y = 0; y < height; ++y) {
            const int destY = baseline + yoff + y;
            if (destY < 0 || destY >= 28) continue;
            for (int x = 0; x < width; ++x) {
                const int destX = 2 + xoff + x;
                if (destX < 0 || destX >= 20) continue;
                entry.glyphs[glyph][destY][destX] = bitmap[y * width + x];
            }
        }
        stbtt_FreeBitmap(bitmap, nullptr);
    }
    entry.valid = true;
    return &entry;
}

bool IsTtfGlyphPixelCovered(
    char character, float pixelLeft, float pixelTop, float glyphStep,
    const TtfFontCacheEntry* font
) {
    if (font == nullptr || glyphStep <= 0.0f) return false;
    unsigned char code = static_cast<unsigned char>(character);
    if (code < 32 || code > 126) code = '?';
    const uint8_t (*glyph)[20] = font->glyphs[code - 32];
    const float pixelRight = pixelLeft + 1.0f;
    const float pixelBottom = pixelTop + 1.0f;
    // Each logical glyph cell now contains a 2x2 supersampled coverage field.
    int x0 = std::max(0, static_cast<int>(std::floor(pixelLeft * 2.0f / glyphStep)));
    int x1 = std::min(19, static_cast<int>(std::floor((pixelRight * 2.0f - 0.0001f) / glyphStep)));
    int y0 = std::max(0, static_cast<int>(std::floor(pixelTop * 2.0f / glyphStep)));
    int y1 = std::min(27, static_cast<int>(std::floor((pixelBottom * 2.0f - 0.0001f) / glyphStep)));
    if (x0 > 19 || y0 > 27 || x1 < 0 || y1 < 0) return false;
    uint32_t coverage = 0;
    uint32_t samples = 0;
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            coverage += glyph[y][x];
            ++samples;
        }
    }
    return samples != 0 && coverage / samples > 56u;
}

struct FontCacheEntry {
    std::string name;
    uint8_t glyphs[95][7] = {};
    bool valid = false;
};

uint8_t GetGlyphRow(
    char input,
    uint16_t row,
    const std::string& fontName
) {
    // Six built-in styles plus two custom fonts fit without per-pixel cache churn.
    static FontCacheEntry cache[8];
    static uint32_t nextSlot = 0;
    FontCacheEntry* entry = nullptr;
    for (size_t i = 0; i < 8; ++i) {
        if (cache[i].name == fontName) {
            entry = &cache[i];
            break;
        }
    }
    if (entry == nullptr) {
        entry = &cache[nextSlot++ % 8u];
        entry->name = fontName;
        entry->valid = false;
        std::string bitmap;
        if (ProfileStorage::LoadFontBitmap(fontName, bitmap)) {
            std::string digits;
            digits.reserve(1330);
            for (char c : bitmap) {
                if (!std::isspace(static_cast<unsigned char>(c)))
                    digits.push_back(c);
            }
            if (digits.size() == 1330) {
                bool valid = true;
                for (size_t glyph = 0; glyph < 95 && valid; ++glyph) {
                    for (size_t y = 0; y < 7; ++y) {
                        const size_t pos = (glyph * 7 + y) * 2;
                        unsigned int value = 0;
                        for (size_t k = 0; k < 2; ++k) {
                            const char ch = digits[pos + k];
                            value <<= 4;
                            if (ch >= '0' && ch <= '9')
                                value |= static_cast<unsigned int>(ch - '0');
                            else if (ch >= 'a' && ch <= 'f')
                                value |= static_cast<unsigned int>(ch - 'a' + 10);
                            else if (ch >= 'A' && ch <= 'F')
                                value |= static_cast<unsigned int>(ch - 'A' + 10);
                            else {
                                valid = false;
                                break;
                            }
                        }
                        if (!valid || value > 31u) {
                            valid = false;
                            break;
                        }
                        entry->glyphs[glyph][y] =
                            static_cast<uint8_t>(value);
                    }
                }
                entry->valid = valid;
            }
        }
    }

    if (entry->valid && row < 7) {
        const unsigned char code = static_cast<unsigned char>(input);
        if (code >= 32 && code <= 126)
            return entry->glyphs[code - 32][row];
    }
    if (row >= 7)
        return 0;

    const char ch = static_cast<char>(
        std::toupper(static_cast<unsigned char>(input))
    );
    static const uint8_t font[36][7] = {
        {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14},
        {14,17,1,2,4,8,31}, {30,1,1,14,1,1,30},
        {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
        {6,8,16,30,17,17,14}, {31,1,2,4,8,8,8},
        {14,17,17,14,17,17,14}, {14,17,17,15,1,2,12},
        {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30},
        {14,17,16,16,16,17,14}, {30,17,17,17,17,17,30},
        {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
        {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17},
        {14,4,4,4,4,4,14}, {7,2,2,2,18,18,12},
        {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31},
        {17,27,21,21,17,17,17}, {17,25,25,21,19,19,17},
        {14,17,17,17,17,17,14}, {30,17,17,30,16,16,16},
        {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17},
        {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4},
        {17,17,17,17,17,17,14}, {17,17,17,17,17,10,4},
        {17,17,17,21,21,21,10}, {17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31}
    };
    uint8_t bits = 0;
    if (ch >= '0' && ch <= '9')
        bits = font[ch - '0'][row];
    else if (ch >= 'A' && ch <= 'Z')
        bits = font[10 + ch - 'A'][row];
    else if (ch == '-') bits = row == 3 ? 14 : 0;
    else if (ch == '.') bits = row == 6 ? 4 : 0;
    else if (ch == ':') bits = (row == 2 || row == 5) ? 4 : 0;
    else if (ch == ' ') bits = 0;
    else bits = row == 0 || row == 6 ? 31 : 17;

    if (fontName == "bold" || fontName == "wide") {
        const uint8_t expanded = static_cast<uint8_t>(bits | (bits >> 1) | ((bits << 1) & 0x1Fu));
        bits = fontName == "wide"
            ? static_cast<uint8_t>((expanded | (expanded >> 1)) & 0x1Fu)
            : expanded;
    } else if (fontName == "condensed") {
        bits = static_cast<uint8_t>(((bits >> 1) & 0x07u) << 1);
    } else if (fontName == "italic") {
        const int shift = row < 2 ? 2 : (row < 4 ? 1 : 0);
        bits = static_cast<uint8_t>((bits << shift) & 0x1Fu);
    } else if (fontName == "outline") {
        const uint8_t above = row > 0
            ? GetGlyphRow(input, static_cast<uint16_t>(row - 1), "default") : 0;
        const uint8_t below = row < 6
            ? GetGlyphRow(input, static_cast<uint16_t>(row + 1), "default") : 0;
        const uint8_t horizontalCore = static_cast<uint8_t>(bits & (bits >> 1) & ((bits << 1) & 0x1Fu));
        const uint8_t verticalCore = static_cast<uint8_t>(bits & above & below);
        bits = static_cast<uint8_t>(bits & ~(horizontalCore & verticalCore));
    }
    return static_cast<uint8_t>(bits & 0x1Fu);
}


bool IsGlyphPixelCovered(
    char character,
    float pixelLeft,
    float pixelTop,
    float glyphStep,
    const std::string& fontName
) {
    if (glyphStep <= 0.0f)
        return false;
    static const std::string fallbackFontName = "default";
    const bool isTtfFont = fontName.size() > 4 && fontName.compare(0, 4, "ttf_") == 0;
    const TtfFontCacheEntry* ttfFont =
        isTtfFont ? FindTtfFont(fontName) : nullptr;
    if (ttfFont != nullptr)
        return IsTtfGlyphPixelCovered(
            character, pixelLeft, pixelTop, glyphStep, ttfFont
        );
    const std::string& bitmapFontName = isTtfFont ? fallbackFontName : fontName;

    const float pixelRight = pixelLeft + 1.0f;
    const float pixelBottom = pixelTop + 1.0f;
    const float epsilon = 0.0001f;
    const float strokeBoost = glyphStep < 1.0f
        ? (1.0f - glyphStep) * 0.18f : 0.0f;
    int firstColumn = static_cast<int>(std::floor((pixelLeft - strokeBoost) / glyphStep));
    int lastColumn = static_cast<int>(std::floor((pixelRight + strokeBoost - epsilon) / glyphStep));
    int firstRow = static_cast<int>(std::floor((pixelTop - strokeBoost) / glyphStep));
    int lastRow = static_cast<int>(std::floor((pixelBottom + strokeBoost - epsilon) / glyphStep));

    if (firstColumn < 0) firstColumn = 0;
    if (firstRow < 0) firstRow = 0;
    if (lastColumn > 4) lastColumn = 4;
    if (lastRow > 6) lastRow = 6;
    if (firstColumn > 4 || firstRow > 6 || lastColumn < 0 || lastRow < 0)
        return false;

    // Area-aware nearest-cell sampling: when glyph cells are smaller than one
    // LED pixel, retain any lit source cell covered by that output pixel.
    for (int glyphRow = firstRow; glyphRow <= lastRow; ++glyphRow) {
        const float rowTop = static_cast<float>(glyphRow) * glyphStep - strokeBoost;
        const float rowBottom = static_cast<float>(glyphRow + 1) * glyphStep + strokeBoost;
        if (rowBottom <= pixelTop || rowTop >= pixelBottom)
            continue;
        const uint8_t bits = GetGlyphRow(
            character, static_cast<uint16_t>(glyphRow), bitmapFontName
        );
        for (int glyphColumn = firstColumn; glyphColumn <= lastColumn; ++glyphColumn) {
            const float columnLeft = static_cast<float>(glyphColumn) * glyphStep - strokeBoost;
            const float columnRight = static_cast<float>(glyphColumn + 1) * glyphStep + strokeBoost;
            if (columnRight <= pixelLeft || columnLeft >= pixelRight)
                continue;
            if ((bits & (1u << (4 - glyphColumn))) != 0u)
                return true;
        }
    }
    return false;
}

float GetDirectionalPosition(
    LedDirection direction,
    float x,
    float y,
    float customAngle
) {
    switch (direction) {
    case LedDirection::LeftToRight:
        return x;

    case LedDirection::RightToLeft:
        return 1.0f - x;

    case LedDirection::TopToBottom:
        return y;

    case LedDirection::BottomToTop:
        return 1.0f - y;

    case LedDirection::CustomAngle:
    default:
        break;
    }

    const float radians = customAngle * PI / 180.0f;
    const float dx = std::cos(radians);
    const float dy = std::sin(radians);

    const float p00 = 0.0f;
    const float p10 = dx;
    const float p01 = dy;
    const float p11 = dx + dy;

    float minimum = p00;
    float maximum = p00;

    if (p10 < minimum) minimum = p10;
    if (p01 < minimum) minimum = p01;
    if (p11 < minimum) minimum = p11;

    if (p10 > maximum) maximum = p10;
    if (p01 > maximum) maximum = p01;
    if (p11 > maximum) maximum = p11;

    const float range = maximum - minimum;
    if (range <= 0.0001f)
        return x;

    const float projected = x * dx + y * dy;
    return Clamp01((projected - minimum) / range);
}

} // namespace

void MatrixAnimationEngine::InvalidateCustomTextureCache() {
    for (size_t i = 0; i < 2; ++i) {
        g_eyeTextureCache[i] = TextureCacheEntry();
    }
    g_nextEyeTextureSlot = 0;
    g_eyeFrameStateCache.valid = false;
    g_eyeFrameStateCache.effect = nullptr;
}

void MatrixAnimationEngine::PrepareEffect(
    const LedEffectConfig& effect,
    uint32_t timeMs
) {
    if (effect.type != LedEffectType::StroboEyes)
        return;
    if (!effect.customEyeTextureEnabled) return;
    const EyeTextureDesign* design = ResolveEyeTextureDesign(effect, timeMs);
    const std::string& textureName = design != nullptr
        ? design->textureName : effect.textureName;
    if (!textureName.empty())
        GetOrLoadCustomTexture(textureName, timeMs, design != nullptr);
    const EyeTextureTransition transition =
        ResolveEyeTextureTransition(effect, timeMs);
    if (transition.previous != nullptr &&
        !transition.previous->textureName.empty())
        GetOrLoadCustomTexture(transition.previous->textureName, timeMs, transition.previous != nullptr);
}

bool MatrixAnimationEngine::GetEyeOverlayState(
    const LedEffectConfig& effect,
    uint32_t timeMs,
    EyeOverlayState& state
) {
    state = EyeOverlayState();
    g_eyeFrameStateCache.valid = false;
    g_eyeFrameStateCache.effect = nullptr;
    if (effect.type != LedEffectType::StroboEyes || !effect.enabled)
        return false;

    const EyeTextureDesign* design = effect.customEyeTextureEnabled
        ? ResolveEyeTextureDesign(effect, timeMs) : nullptr;
    const EyeTextureTransition textureTransition =
        effect.customEyeTextureEnabled
            ? ResolveEyeTextureTransition(effect, timeMs)
            : EyeTextureTransition();
    state.textureName = !effect.customEyeTextureEnabled
        ? std::string() : (design != nullptr ? design->textureName : effect.textureName);

    state.eyeShape = effect.eyeShape;
    state.motion = ResolveEyeMotion(effect, timeMs);
    ResolveEyeGaze(effect, timeMs, effect.speed, state.motion,
        state.gazeX, state.gazeY);

    const uint32_t blinkInterval = std::max<uint32_t>(500u,
        effect.eyeBlinkIntervalMs);
    const float blinkPhase = std::fmod(
        static_cast<float>(timeMs) * std::max(0.05f, effect.speed),
        static_cast<float>(blinkInterval));
    const auto blinkEnvelope = [](float elapsed, float duration) {
        const float p = Clamp01(elapsed / duration);
        const float triangle = 1.0f - std::fabs(2.0f * p - 1.0f);
        return triangle * triangle * (3.0f - 2.0f * triangle);
    };
    if (blinkPhase < 150.0f)
        state.blinkAmount = blinkEnvelope(blinkPhase, 150.0f);
    const float secondBlinkStart = static_cast<float>(blinkInterval) * 0.72f;
    if (blinkPhase >= secondBlinkStart &&
        blinkPhase < secondBlinkStart + 130.0f) {
        state.blinkAmount = std::max(state.blinkAmount,
            blinkEnvelope(blinkPhase - secondBlinkStart, 130.0f));
    }

    const float irisCenterX = design != nullptr && design->mappingConfigured
        ? design->irisCenterX : effect.eyeTextureIrisCenterX;
    const float irisCenterY = design != nullptr && design->mappingConfigured
        ? design->irisCenterY : effect.eyeTextureIrisCenterY;
    const float irisRadiusX = design != nullptr && design->mappingConfigured
        ? design->irisRadiusX : effect.eyeTextureIrisRadiusX;
    const float irisRadiusY = design != nullptr && design->mappingConfigured
        ? design->irisRadiusY : effect.eyeTextureIrisRadiusY;
    const float pupilCenterX = design != nullptr && design->mappingConfigured
        ? design->pupilCenterX : effect.eyeTexturePupilCenterX;
    const float pupilCenterY = design != nullptr && design->mappingConfigured
        ? design->pupilCenterY : effect.eyeTexturePupilCenterY;
    const float pupilRadiusX = design != nullptr && design->mappingConfigured
        ? design->pupilRadiusX : effect.eyeTexturePupilRadiusX;
    const float pupilRadiusY = design != nullptr && design->mappingConfigured
        ? design->pupilRadiusY : effect.eyeTexturePupilRadiusY;

    state.irisScaleX = std::max(0.08f, std::min(2.0f, irisRadiusX / 0.25f));
    state.irisScaleY = std::max(0.08f, std::min(2.0f, irisRadiusY / 0.30f));
    state.pupilScaleX = std::max(0.08f, std::min(2.5f, pupilRadiusX / 0.10f));
    state.pupilScaleY = std::max(0.08f, std::min(2.5f, pupilRadiusY / 0.14f));
    state.irisRotationOppositeEyes = effect.eyeIrisRotationOppositeEyes;
    if (effect.eyeIrisRotationEnabled &&
        std::isfinite(effect.eyeIrisRotationSpeed)) {
        const float direction = effect.eyeIrisRotationClockwise ? 1.0f : -1.0f;
        const float angle = std::fmod(
            static_cast<float>(timeMs) * effect.eyeIrisRotationSpeed *
                direction * 0.001f * 0.01745329251994329577f,
            6.28318530717958647692f);
        state.irisRotationRadians = angle;
    }
    state.irisOffsetX = (irisCenterX - 0.5f) * 2.0f;
    state.irisOffsetY = (irisCenterY - 0.5f) * 2.0f;
    state.pupilOffsetX = (pupilCenterX - 0.5f) * 2.0f * 0.34f;
    state.pupilOffsetY = (pupilCenterY - 0.5f) * 2.0f * 0.34f;
    state.valid = true;
    g_eyeFrameStateCache.effect = &effect;
    g_eyeFrameStateCache.timeMs = timeMs;
    g_eyeFrameStateCache.state = state;
    g_eyeFrameStateCache.textureDesign = design;
    g_eyeFrameStateCache.previousTextureDesign = textureTransition.previous;
    g_eyeFrameStateCache.textureTransitionProgress = textureTransition.progress;
    g_eyeFrameStateCache.valid = true;
    return !state.textureName.empty();
}

bool MatrixAnimationEngine::EvaluatePixel(
    const LedEffectConfig& effect,
    uint16_t column,
    uint16_t row,
    uint32_t timeMs,
    MatrixPixelOutput& output,
    MotionPlaybackMode playback,
    uint32_t motionIntervalMs,
    const MotionFrameState* motionFrame,
    bool highResolutionEyeOverlay
) {
    output = MatrixPixelOutput{};

    const LedMatrixConfig& matrix = effect.matrix;

    if (!matrix.enabled ||
        matrix.columns == 0 ||
        matrix.rows == 0 ||
        column >= matrix.columns ||
        row >= matrix.rows)
        return false;

    const uint32_t pixelCount =
        static_cast<uint32_t>(matrix.columns) * matrix.rows;

    if (pixelCount > 4096)
        return false;

    const uint32_t pixelIndex =
        static_cast<uint32_t>(row) * matrix.columns + column;

    LedMatrixPixel defaultPixel;
    defaultPixel.red = effect.red;
    defaultPixel.green = effect.green;
    defaultPixel.blue = effect.blue;
    const LedMatrixPixel* pixel = &defaultPixel;

    if (!matrix.pixels.empty()) {
        if (matrix.pixels.size() != pixelCount ||
            pixelIndex >= matrix.pixels.size())
            return false;

        pixel = &matrix.pixels[pixelIndex];
    }

    if (!pixel->enabled)
        return true;

    // Capture authored matrix-cell transparency before motion/color animation
    // changes the output color. This masks only black source cells; dark
    // colored cells remain valid lit pixels.
    const bool transparentSourcePixel =
        effect.transparentMatrixBackground &&
        effect.type != LedEffectType::RGB &&
        effect.type != LedEffectType::RunningText &&
        effect.type != LedEffectType::StroboEyes &&
        pixel->red <= 6u && pixel->green <= 6u && pixel->blue <= 6u;

    if (!std::isfinite(effect.speed) ||
        !std::isfinite(effect.brightness) ||
        !std::isfinite(pixel->speed) ||
        !std::isfinite(pixel->brightness) ||
        !std::isfinite(pixel->customAngle))
        return false;

    // Map this physical region into a shared logical canvas. Adjacent or
    // separated placements with the same canvas dimensions now sample one
    // continuous motion field instead of restarting the shape per layer.
    const uint16_t canvasColumns = matrix.canvasEnabled
        ? matrix.canvasColumns : matrix.columns;
    const uint16_t canvasRows = matrix.canvasEnabled
        ? matrix.canvasRows : matrix.rows;
    const uint32_t canvasColumn = matrix.canvasEnabled
        ? static_cast<uint32_t>(matrix.canvasOffsetColumn) + column : column;
    const uint32_t canvasRow = matrix.canvasEnabled
        ? static_cast<uint32_t>(matrix.canvasOffsetRow) + row : row;
    const float x =
        (static_cast<float>(canvasColumn) + 0.5f) /
        static_cast<float>(canvasColumns);

    const float y =
        (static_cast<float>(canvasRow) + 0.5f) /
        static_cast<float>(canvasRows);

    const float directionPosition = GetDirectionalPosition(
        pixel->direction,
        x,
        y,
        pixel->customAngle
    );

    const float speed = effect.speed * pixel->speed;
    const bool hasCachedEyeFrame =
        effect.type == LedEffectType::StroboEyes &&
        g_eyeFrameStateCache.valid &&
        g_eyeFrameStateCache.effect == &effect &&
        g_eyeFrameStateCache.timeMs == timeMs;
    const EyeOverlayState* cachedEyeFrameState =
        hasCachedEyeFrame && effect.speed >= 0.05f &&
        std::fabs(pixel->speed - 1.0f) < 0.0001f
            ? &g_eyeFrameStateCache.state : nullptr;
    const MotionFrameState localMotionFrame = motionFrame != nullptr
        ? *motionFrame
        : BuildMotionFrameState(effect, timeMs, playback, motionIntervalMs);
    const float colorPosition = GetColorPosition(
        ResolveLedColorDirection(effect, localMotionFrame.timeMs), x, y, effect.colorSpread
    );
    // Color and brightness sample the same placement-level phase.
    // Per-pixel speed must not create a second clock that drifts from the
    // shared pattern/background field.
    const float colorPhase = localMotionFrame.phase;
    const LedColorMode activeColorMode = ResolveLedColorMode(effect, timeMs);

    // Motion is evaluated once below from the selected LedMotionPattern.
    // Do not retain the legacy per-effect directional sweep here.
    float intensity = 1.0f;
    float eyeBlinkAmount = 0.0f;
    EyeMotion activeEyeMotion = cachedEyeFrameState != nullptr
        ? cachedEyeFrameState->motion : effect.eyeMotion;
    const EyeTextureDesign* activeEyeTexture =
        hasCachedEyeFrame
            ? g_eyeFrameStateCache.textureDesign
            : (effect.type == LedEffectType::StroboEyes &&
               effect.customEyeTextureEnabled
                ? ResolveEyeTextureDesign(effect, timeMs) : nullptr);
    static const std::string noEyeTexture;
    const std::string& activeEyeTextureName = !effect.customEyeTextureEnabled
        ? noEyeTexture : (activeEyeTexture != nullptr
            ? activeEyeTexture->textureName : effect.textureName);
    const EyeTextureTransition eyeTextureTransition =
        hasCachedEyeFrame
            ? EyeTextureTransition{
                g_eyeFrameStateCache.previousTextureDesign,
                g_eyeFrameStateCache.textureTransitionProgress
              }
            : (effect.type == LedEffectType::StroboEyes &&
               effect.customEyeTextureEnabled
                ? ResolveEyeTextureTransition(effect, timeMs)
                : EyeTextureTransition());
    const EyeTextureDesign* previousEyeTexture =
        eyeTextureTransition.previous;
    const std::string& previousEyeTextureName =
        previousEyeTexture != nullptr
            ? previousEyeTexture->textureName : effect.textureName;
    // A configured but missing/invalid image must not disable procedural
    // iris, pupil and lid rendering. Once decoded, the custom art takes over.
    const bool hasCustomEyeTexture = highResolutionEyeOverlay ||
        IsCustomTextureReady(activeEyeTextureName, activeEyeTexture != nullptr);

    uint8_t red = pixel->red;
    uint8_t green = pixel->green;
    uint8_t blue = pixel->blue;
    bool preserveEyeDetailColor = false;

    switch (effect.type) {
    case LedEffectType::RunningLED:
        // Spatial sweep comes exclusively from effect.motionPattern.
        intensity = 1.0f;
        break;

    case LedEffectType::StroboWave:
        // Panel timing is evaluated independently below. Legacy one-panel
        // profiles retain their previous master flash cadence there.
        intensity = 1.0f;
        break;

    case LedEffectType::StroboEyes: {
        // Procedural mode builds the eye from the selected shape and palettes.
        // Custom mode uses the same mask plus a bounded UV gaze/blink transform.
        if (matrix.rows >= 7 && matrix.columns >= 14) {
            const bool leftEye = column < matrix.columns / 2;
            const float eyeCenterX = leftEye
                ? static_cast<float>(matrix.columns) * 0.25f
                : static_cast<float>(matrix.columns) * 0.75f;
            const float eyeCenterY = static_cast<float>(matrix.rows - 1) * 0.5f;
            const float radiusX = static_cast<float>(matrix.columns) * 0.22f;
            const float radiusY = static_cast<float>(matrix.rows) * 0.43f;
            const float dx = (static_cast<float>(column) - eyeCenterX) / radiusX;
            const float dy = (static_cast<float>(row) - eyeCenterY) / radiusY;
            const float absX = std::fabs(dx);
            const EyeMotion activeMotion = cachedEyeFrameState != nullptr
                ? cachedEyeFrameState->motion : ResolveEyeMotion(effect, timeMs);
            activeEyeMotion = activeMotion;
            float gazeX = cachedEyeFrameState != nullptr
                ? cachedEyeFrameState->gazeX : 0.0f;
            float gazeY = cachedEyeFrameState != nullptr
                ? cachedEyeFrameState->gazeY : 0.0f;
            if (cachedEyeFrameState == nullptr)
                ResolveEyeGaze(effect, timeMs, speed, activeMotion, gazeX, gazeY);

            bool insideEye = false;
            switch (effect.eyeShape) {
            case EyeShape::Round:
                insideEye = dx * dx + dy * dy <= 1.0f;
                break;
            case EyeShape::Sleepy:
                insideEye = dx * dx + dy * dy <= 1.0f &&
                    dy >= (-0.18f + 0.30f * absX);
                break;
            case EyeShape::Angry:
                insideEye = dx * dx + dy * dy <= 1.0f &&
                    dy >= (-0.88f + 0.48f * absX) &&
                    dy <= (0.98f - 0.12f * absX);
                break;
            case EyeShape::HalfCircle:
                insideEye = dx * dx + dy * dy <= 1.0f && dy >= -0.02f;
                break;
            case EyeShape::Original:
            default:
                insideEye = dx * dx + dy * dy <= 1.0f &&
                    std::fabs(dy) <= (1.04f - 0.12f * absX);
                break;
            }

            const auto blinkEnvelope = [](float elapsed, float duration) {
                const float p = Clamp01(elapsed / duration);
                const float triangle = 1.0f - std::fabs(2.0f * p - 1.0f);
                return triangle * triangle * (3.0f - 2.0f * triangle);
            };
            float blinkAmount = cachedEyeFrameState != nullptr
                ? cachedEyeFrameState->blinkAmount : 0.0f;
            if (cachedEyeFrameState == nullptr) {
                const uint32_t blinkInterval = effect.eyeBlinkIntervalMs < 500
                    ? 500 : effect.eyeBlinkIntervalMs;
                const float blinkPhase = std::fmod(
                    static_cast<float>(timeMs) * speed,
                    static_cast<float>(blinkInterval)
                );
                if (blinkPhase < 150.0f)
                    blinkAmount = blinkEnvelope(blinkPhase, 150.0f);
                const float secondBlinkStart =
                    static_cast<float>(blinkInterval) * 0.72f;
                if (blinkPhase >= secondBlinkStart &&
                    blinkPhase < secondBlinkStart + 130.0f) {
                    blinkAmount = std::max(
                        blinkAmount,
                        blinkEnvelope(blinkPhase - secondBlinkStart, 130.0f)
                    );
                }
            }

            if (activeMotion == EyeMotion::Wink) {
                // Alternate left/right winks continuously. Each eye gets a
                // 420ms smooth close-open envelope on the speed-scaled clock.
                const float winkPhase = std::fmod(
                    static_cast<float>(timeMs) * speed, 840.0f
                );
                float winkAmount = 0.0f;
                if (leftEye && winkPhase < 420.0f) {
                    winkAmount = blinkEnvelope(winkPhase, 420.0f);
                } else if (!leftEye && winkPhase >= 420.0f) {
                    winkAmount = blinkEnvelope(
                        winkPhase - 420.0f, 420.0f
                    );
                }
                // Fade each wink smoothly instead of snapping the lid shut.
                blinkAmount = std::max(blinkAmount, winkAmount);
            }
            eyeBlinkAmount = blinkAmount;

            if (insideEye) {
                if (blinkAmount > 0.01f) {
                    // As soon as a blink starts, use the configured closed-eye
                    // color for the eye surface. Do not blend the old eyeball
                    // tint through the lid: that leaves a pale-blue cast during
                    // the closing animation, even when the lid color is black.
                    red = effect.eyeClosedRed;
                    green = effect.eyeClosedGreen;
                    blue = effect.eyeClosedBlue;
                    preserveEyeDetailColor = true;
                    intensity = 1.0f;
                } else if (!hasCustomEyeTexture) {
                    // Solid Color is the master color for the complete
                    // procedural eyeball, including iris and pupil. Keep the
                    // separate iris/pupil tints for the other color styles.
                    if (effect.colorMode == LedColorMode::Solid) {
                        red = effect.red;
                        green = effect.green;
                        blue = effect.blue;
                        preserveEyeDetailColor = true;
                    } else {
                    // The same adjustment values used by custom PNGs also
                    // control the procedural/default iris and pupil. Defaults
                    // (0.25/0.30 and 0.10/0.14) preserve the original geometry.
                    const float irisScaleX = std::max(0.08f,
                        std::min(2.0f, effect.eyeTextureIrisRadiusX / 0.25f));
                    const float irisScaleY = std::max(0.08f,
                        std::min(2.0f, effect.eyeTextureIrisRadiusY / 0.30f));
                    const float pupilScaleX = std::max(0.08f,
                        std::min(2.5f, effect.eyeTexturePupilRadiusX / 0.10f));
                    const float pupilScaleY = std::max(0.08f,
                        std::min(2.5f, effect.eyeTexturePupilRadiusY / 0.14f));

                    // Position sliders are normalized 0..1 with 0.5 as center.
                    // Iris position moves the whole iris; pupil position is
                    // relative to the iris and remains clipped inside it.
                    const float irisOffsetX =
                        (effect.eyeTextureIrisCenterX - 0.5f) * 2.0f;
                    const float irisOffsetY =
                        (effect.eyeTextureIrisCenterY - 0.5f) * 2.0f;
                    const float pupilOffsetX =
                        (effect.eyeTexturePupilCenterX - 0.5f) * 2.0f * 0.34f;
                    const float pupilOffsetY =
                        (effect.eyeTexturePupilCenterY - 0.5f) * 2.0f * 0.34f;

                    const float irisX = dx - gazeX - irisOffsetX;
                    const float irisY = dy - gazeY - irisOffsetY;
                    const float irisNormX = irisX / (0.34f * irisScaleX);
                    const float irisNormY = irisY / (0.34f * irisScaleY);
                    const float irisDistance = irisNormX * irisNormX +
                        irisNormY * irisNormY;

                    const float pupilX = irisX - pupilOffsetX;
                    const float pupilY = irisY - pupilOffsetY;
                    const float pupilNormX = pupilX / (0.115f * pupilScaleX);
                    const float pupilNormY = pupilY / (0.115f * pupilScaleY);
                    const float pupilDistance = pupilNormX * pupilNormX +
                        pupilNormY * pupilNormY;

                    if (irisDistance < 1.0f && pupilDistance < 1.0f) {
                        preserveEyeDetailColor = true;
                        red = effect.eyePupilRed;
                        green = effect.eyePupilGreen;
                        blue = effect.eyePupilBlue;
                    } else if (irisDistance < 1.0f) {
                        preserveEyeDetailColor = true;
                        red = effect.eyeIrisRed;
                        green = effect.eyeIrisGreen;
                        blue = effect.eyeIrisBlue;
                        // A restrained outer iris ring follows the adjusted ellipse.
                        if (irisDistance > 0.72f) {
                            red = static_cast<uint8_t>((static_cast<unsigned int>(red) * 3u) / 4u);
                            green = static_cast<uint8_t>((static_cast<unsigned int>(green) * 3u) / 4u);
                            blue = static_cast<uint8_t>((static_cast<unsigned int>(blue) * 3u) / 4u);
                        }
                    } else {
                        red = effect.red;
                        green = effect.green;
                        blue = effect.blue;
                    }
                    }
                    intensity = 1.0f;
                } else {
                    // Custom artwork keeps its authored colors; its UV transform
                    // is applied after the procedural mask and blink state are resolved.
                    intensity = 1.0f;
                }
            } else {
                intensity = 0.0f;
            }
        } else {
            // Never fall back to a full rectangular LED field when the matrix
            // is too small to form two recognizable eyes. That old fallback
            // looked like a static panel behind the eye effect.
            intensity = 0.0f;
        }
        if (!preserveEyeDetailColor) {
            red = effect.red;
            green = effect.green;
            blue = effect.blue;
        }
        break;
    }

    case LedEffectType::RunningText: {
        const std::string* displayText = &effect.text;
        if (!effect.textPlaylist.empty()) {
            const uint32_t interval = std::max<uint32_t>(500u,
                effect.textSequenceIntervalMs);
            const uint32_t step = timeMs / interval;
            size_t selected = effect.textPlaylistIndex % effect.textPlaylist.size();
            if (effect.textPlayback == RunningTextPlaybackMode::Sequence) {
                selected = step % effect.textPlaylist.size();
            } else if (effect.textPlayback == RunningTextPlaybackMode::Automatic) {
                uint32_t hash = step ^ 0x9e3779b9u;
                hash ^= hash >> 16; hash *= 0x7feb352du; hash ^= hash >> 15;
                selected = hash % effect.textPlaylist.size();
            }
            displayText = &effect.textPlaylist[selected];
        }
        if (displayText->empty()) return true;

        const float spacing = effect.textSpacing < 0.25f ? 0.25f : effect.textSpacing;
        const float textScale = effect.textScale < 0.05f ? 0.05f :
            (effect.textScale > 3.0f ? 3.0f : effect.textScale);
        const float glyphStep = spacing * textScale;
        const bool trueTypeFont = effect.fontName.size() > 4 &&
            effect.fontName.compare(0, 4, "ttf_") == 0;
        const float glyphColumns = trueTypeFont ? 10.0f : 5.0f;
        const float glyphRows = trueTypeFont ? 14.0f : 7.0f;
        const bool vertical =
            effect.textMotion == RunningTextMotion::ScrollUp ||
            effect.textMotion == RunningTextMotion::ScrollDown ||
            effect.textMotion == RunningTextMotion::BounceVertical;
        const float charWidth = (glyphColumns + 1.0f) * glyphStep;
        const float textWidth = charWidth * static_cast<float>(displayText->size());
        const float textHeight = glyphRows * glyphStep;
        if (textWidth <= 0.0f || textHeight <= 0.0f)
            return true;

        const float elapsed = static_cast<float>(timeMs) * speed / 180.0f;
        const float axisLength = vertical
            ? static_cast<float>(matrix.rows)
            : static_cast<float>(matrix.columns);
        const float movingExtent = vertical ? textHeight : textWidth;
        const float travel = movingExtent + axisLength;
        float textOrigin = 0.0f;

        switch (effect.textMotion) {
        case RunningTextMotion::ScrollRight:
            textOrigin = -textWidth + std::fmod(elapsed, travel);
            break;
        case RunningTextMotion::ScrollDown:
            // Move the complete horizontal message as one line. Glyphs keep
            // their left-to-right layout; no character gets its own motion.
            textOrigin = -textHeight + std::fmod(elapsed, travel);
            break;
        case RunningTextMotion::BounceHorizontal:
        case RunningTextMotion::BounceVertical: {
            const float cycle = std::fmod(elapsed, travel * 2.0f);
            textOrigin = cycle < travel
                ? axisLength - cycle
                : -movingExtent + (cycle - travel);
            break;
        }
        case RunningTextMotion::Static:
            textOrigin = (axisLength - movingExtent) * 0.5f;
            break;
        case RunningTextMotion::ScrollLeft:
        case RunningTextMotion::ScrollUp:
        default:
            textOrigin = axisLength - std::fmod(elapsed, travel);
            break;
        }

        if (!vertical) {
            // Horizontal text is centered vertically and scaled on both axes.
            // Each output LED samples the source glyph area it actually covers,
            // preventing thin strokes/colors from vanishing below 1x scale.
            const float localX = static_cast<float>(column) - textOrigin;
            const float verticalOrigin =
                (static_cast<float>(matrix.rows) - textHeight) * 0.5f;
            const float localY = static_cast<float>(row) - verticalOrigin;
            if (localX >= 0.0f && localX < textWidth &&
                localY >= 0.0f && localY < textHeight) {
                const size_t charIndex =
                    static_cast<size_t>(localX / charWidth);
                const float withinX = localX -
                    static_cast<float>(charIndex) * charWidth;
                if (charIndex < displayText->size() && withinX < glyphColumns * glyphStep) {
                    intensity = IsGlyphPixelCovered(
                        (*displayText)[charIndex], withinX, localY,
                        glyphStep, effect.fontName
                    ) ? 1.0f : 0.0f;
                } else {
                    intensity = 0.0f;
                }
            } else {
                intensity = 0.0f;
            }
        } else {
            // Vertical scrolling moves one complete horizontal text line.
            // Its X layout is fixed and centered; only the whole row block
            // moves on Y, so letters never travel independently.
            const float horizontalOrigin =
                (static_cast<float>(matrix.columns) - textWidth) * 0.5f;
            const float localX =
                static_cast<float>(column) - horizontalOrigin;
            const float localY =
                static_cast<float>(row) - textOrigin;
            if (localX >= 0.0f && localX < textWidth &&
                localY >= 0.0f && localY < textHeight) {
                const size_t charIndex =
                    static_cast<size_t>(localX / charWidth);
                const float withinX =
                    localX - static_cast<float>(charIndex) * charWidth;
                if (charIndex < displayText->size() && withinX < 5.0f * glyphStep) {
                    intensity = IsGlyphPixelCovered(
                        (*displayText)[charIndex], withinX, localY,
                        glyphStep, effect.fontName
                    ) ? 1.0f : 0.0f;
                } else {
                    intensity = 0.0f;
                }
            } else {
                intensity = 0.0f;
            }
        }
        red = effect.red;
        green = effect.green;
        blue = effect.blue;
        break;
    }

    case LedEffectType::RGB: {
        const float hue =
            colorPhase * 360.0f +
            colorPosition * effect.colorSpread * 360.0f;

        HSVtoRGB(hue, red, green, blue);
        break;
    }

    default:
        // CustomAnimation requires user-supplied animation frames.
        return false;
    }

    // General LED effects use the shared motion field. Running Text keeps
    // its own scrolling engine, but can optionally receive a laser write/weld pass.
    const LedMotionPattern activePattern =
        effect.type == LedEffectType::RunningText
            ? effect.motionPattern
            : localMotionFrame.pattern;
    const uint32_t panelStride = static_cast<uint32_t>(effect.stroboPanelRows) +
        effect.stroboPanelGapRows;
    const uint32_t requiredPanelRows =
        static_cast<uint32_t>(effect.stroboPanelCount) * effect.stroboPanelRows +
        static_cast<uint32_t>(effect.stroboPanelCount - 1u) * effect.stroboPanelGapRows;
    // Strobo Wave may be split over several physical placements. Resolve its
    // panel index from the shared-canvas row, not the local row of each piece.
    const uint32_t panelCanvasRows = matrix.canvasEnabled ? canvasRows : matrix.rows;
    const uint32_t panelCanvasColumns = matrix.canvasEnabled ? canvasColumns : matrix.columns;
    const uint32_t panelCanvasColumn = matrix.canvasEnabled ? canvasColumn : column;
    const uint32_t panelCanvasRow = matrix.canvasEnabled ? canvasRow : row;
    const bool hasConfiguredPanelStack =
        effect.type == LedEffectType::StroboWave &&
        effect.stroboPanelStackEnabled &&
        effect.stroboPanelCount >= 3 && effect.stroboPanelCount <= 7 &&
        panelCanvasColumns >= effect.stroboPanelColumns &&
        panelCanvasRows >= requiredPanelRows;

    if (hasConfiguredPanelStack) {
        const uint32_t stride = panelStride;
        const uint32_t panelIndex = stride == 0 ? 99u : panelCanvasRow / stride;
        const uint32_t localRow = stride == 0 ? 0u : panelCanvasRow % stride;
        if (panelIndex >= effect.stroboPanelCount ||
            panelIndex >= effect.stroboPanels.size() ||
            localRow >= effect.stroboPanelRows ||
            panelCanvasColumn >= effect.stroboPanelColumns ||
            !effect.stroboPanels[panelIndex].enabled) {
            intensity = 0.0f;
        } else {
            const StroboWavePanelConfig& panel = effect.stroboPanels[panelIndex];
            float flash = 1.0f;
            if (effect.stroboFlashEnabled) {
                const uint32_t period = std::max<uint32_t>(100u,
                    std::min<uint32_t>(5000u, effect.stroboFlashPeriodMs));
                const int64_t shifted = static_cast<int64_t>(timeMs) +
                    static_cast<int64_t>(panel.phaseOffset * static_cast<float>(period));
                const uint32_t phaseMs = static_cast<uint32_t>(
                    (shifted % static_cast<int64_t>(period) + period) % period);
                flash = phaseMs < period / 2u ? 1.0f : 0.0f;
            }
            intensity *= flash * EvaluatePanelMotion(
                effect, panel, static_cast<uint16_t>(panelCanvasColumn), static_cast<uint16_t>(panelIndex),
                static_cast<uint16_t>(localRow), localMotionFrame
            );
        }
    } else if (effect.type != LedEffectType::StroboEyes &&
        (effect.type != LedEffectType::RunningText ||
         activePattern == LedMotionPattern::LaserWrite ||
         activePattern == LedMotionPattern::LaserWeld)) {
        if (effect.type == LedEffectType::StroboWave &&
            effect.stroboFlashEnabled)
            intensity *= localMotionFrame.phase < 0.5f ? 1.0f : 0.0f;
        const float phase = localMotionFrame.phase;
        const bool verticalText =
            effect.textMotion == RunningTextMotion::ScrollUp ||
            effect.textMotion == RunningTextMotion::ScrollDown ||
            effect.textMotion == RunningTextMotion::BounceVertical;
        const float motionX = effect.type == LedEffectType::RunningText && verticalText ? y : x;
        const float motionY = effect.type == LedEffectType::RunningText && verticalText ? x : y;
        const uint16_t sampleColumn = matrix.canvasEnabled
            ? static_cast<uint16_t>(canvasColumn) : column;
        const uint16_t sampleRow = matrix.canvasEnabled
            ? static_cast<uint16_t>(canvasRow) : row;
        const float elapsedCycles = localMotionFrame.elapsedCycles;
        const float nextIntensity = EvaluateMotionIntensity(
            activePattern, motionX, motionY, phase,
            sampleColumn, sampleRow, canvasColumns, canvasRows,
            1.0f, 1.0f, elapsedCycles, 0u, 0u, 0u,
            static_cast<uint8_t>(effect.spermatozoaMode),
            effect.spermatozoaLaneCount
        );
        if (effect.type != LedEffectType::RunningText &&
            localMotionFrame.transitionProgress < 0.9999f) {
            const float previousIntensity = EvaluateMotionIntensity(
                localMotionFrame.previousPattern, motionX, motionY, phase,
                sampleColumn, sampleRow, canvasColumns, canvasRows,
                1.0f, 1.0f, elapsedCycles, 0u, 0u, 0u,
                static_cast<uint8_t>(effect.spermatozoaMode),
                effect.spermatozoaLaneCount
            );
            // Apply the shared spatial transition engine to every automatic,
            // sequential and random motion-pattern change. The transition is
            // evaluated in the same logical canvas coordinates as the motion,
            // so split/shared matrices reveal as one continuous field.
            const float transitionCoverage = TransitionEngine::EvaluateIncoming(
                EffectTransitionMode::Wipe,
                EffectTransitionDirection::LeftToRight,
                localMotionFrame.transitionProgress,
                motionX, motionY,
                sampleColumn, sampleRow,
                canvasColumns, canvasRows,
                (static_cast<uint32_t>(canvasColumns) << 16) |
                    static_cast<uint32_t>(canvasRows)
            );
            intensity *= previousIntensity * (1.0f - transitionCoverage) +
                nextIntensity * transitionCoverage;
        } else {
            intensity *= nextIntensity;
        }
    }

    const float brightness =
        Clamp01(effect.brightness) *
        Clamp01(pixel->brightness);

    if (effect.type != LedEffectType::RGB && !preserveEyeDetailColor) {
        const float spread = effect.colorSpread < 0.1f ? 0.1f : effect.colorSpread;
        const float rawPosition = colorPosition * spread;
        const float blend = rawPosition - std::floor(rawPosition);
        switch (activeColorMode) {
        case LedColorMode::Gradient:
            red = ClampColor(static_cast<float>(red) * (1.0f - blend) + effect.secondaryRed * blend);
            green = ClampColor(static_cast<float>(green) * (1.0f - blend) + effect.secondaryGreen * blend);
            blue = ClampColor(static_cast<float>(blue) * (1.0f - blend) + effect.secondaryBlue * blend);
            break;
        case LedColorMode::ThreeColorGradient: {
            const float localBlend = blend < 0.5f ? blend * 2.0f : (blend - 0.5f) * 2.0f;
            const float startR = blend < 0.5f ? effect.red : effect.secondaryRed;
            const float startG = blend < 0.5f ? effect.green : effect.secondaryGreen;
            const float startB = blend < 0.5f ? effect.blue : effect.secondaryBlue;
            const float endR = blend < 0.5f ? effect.secondaryRed : effect.tertiaryRed;
            const float endG = blend < 0.5f ? effect.secondaryGreen : effect.tertiaryGreen;
            const float endB = blend < 0.5f ? effect.secondaryBlue : effect.tertiaryBlue;
            red = ClampColor(startR * (1.0f - localBlend) + endR * localBlend);
            green = ClampColor(startG * (1.0f - localBlend) + endG * localBlend);
            blue = ClampColor(startB * (1.0f - localBlend) + endB * localBlend);
            break;
        }
        case LedColorMode::Rainbow: {
            const float hue = colorPhase * 360.0f + blend * 360.0f;
            HSVtoRGB(hue, red, green, blue);
            break;
        }
        case LedColorMode::ColorCycle:
            HSVtoRGB(colorPhase * 360.0f, red, green, blue);
            break;
        case LedColorMode::ColorWave: {
            const float wave = 0.5f + 0.5f * std::sin(
                blend * TWO_PI * 2.0f - colorPhase * TWO_PI
            );
            HSVtoRGB(wave * 360.0f + colorPhase * 360.0f, red, green, blue);
            break;
        }
        case LedColorMode::ColorPulse: {
            const float pulse = 0.5f + 0.5f * std::sin(colorPhase * TWO_PI);
            red = ClampColor(static_cast<float>(red) * (1.0f - pulse) + effect.secondaryRed * pulse);
            green = ClampColor(static_cast<float>(green) * (1.0f - pulse) + effect.secondaryGreen * pulse);
            blue = ClampColor(static_cast<float>(blue) * (1.0f - pulse) + effect.secondaryBlue * pulse);
            break;
        }
        case LedColorMode::Alternating: {
            const uint32_t band = static_cast<uint32_t>(
                std::floor(blend * 8.0f + colorPhase * 8.0f)
            );
            if ((band & 1u) != 0u) {
                red = effect.secondaryRed; green = effect.secondaryGreen; blue = effect.secondaryBlue;
            }
            break;
        }
        case LedColorMode::Solid:
        default:
            break;
        }
    }

    output.red = red;
    output.green = green;
    output.blue = blue;
    output.intensity = Clamp01(intensity) * brightness;
    output.alpha = static_cast<uint8_t>(Clamp01(effect.opacity) * 255.0f);
    // Transparent matrix mode treats the low-level ambient floor used by
    // legacy motion patterns as empty space. A 10% cutoff removes the visible
    // dark rectangular cell field while retaining the bright moving fronts
    // and their useful trails.
    if (effect.transparentMatrixBackground && intensity <= 0.10f)
        output.alpha = 0;
    output.visible = output.intensity > 0.001f && output.alpha > 0;
    const bool canBlendEyeTextures =
        effect.type == LedEffectType::StroboEyes &&
        previousEyeTexture != nullptr &&
        previousEyeTextureName != activeEyeTextureName &&
        eyeTextureTransition.progress < 1.0f &&
        IsCustomTextureReady(previousEyeTextureName, previousEyeTexture != nullptr) &&
        hasCustomEyeTexture;
    if (canBlendEyeTextures) {
        MatrixPixelOutput currentOutput = output;
        MatrixPixelOutput previousOutput = output;
        ApplyCustomTexture(effect, activeEyeTextureName, activeEyeTexture,
                           matrix, column, row, timeMs, speed,
                           activeEyeMotion, eyeBlinkAmount, currentOutput);
        ApplyCustomTexture(effect, previousEyeTextureName, previousEyeTexture,
                           matrix, column, row, timeMs, speed,
                           activeEyeMotion, eyeBlinkAmount, previousOutput);
        const float t = eyeTextureTransition.progress;
        const float oldWeight = 1.0f - t;
        currentOutput.red = ClampColor(
            previousOutput.red * oldWeight + currentOutput.red * t);
        currentOutput.green = ClampColor(
            previousOutput.green * oldWeight + currentOutput.green * t);
        currentOutput.blue = ClampColor(
            previousOutput.blue * oldWeight + currentOutput.blue * t);
        currentOutput.alpha = static_cast<uint8_t>(
            previousOutput.alpha * oldWeight + currentOutput.alpha * t);
        currentOutput.visible =
            (previousOutput.visible || currentOutput.visible) &&
            currentOutput.alpha > 0;
        output = currentOutput;
    } else {
        if (!highResolutionEyeOverlay) {
            ApplyCustomTexture(effect, activeEyeTextureName, activeEyeTexture,
                               matrix, column, row, timeMs, speed,
                               activeEyeMotion, eyeBlinkAmount, output);
        }
    }

    // Transparent matrix backgrounds must also discard authored black
    // cells, even when a motion pattern uses a non-zero ambient floor above
    // the legacy intensity threshold. Keep near-black colored pixels from
    // becoming opaque rectangular matrix backgrounds.
    if (effect.transparentMatrixBackground &&
        (transparentSourcePixel ||
         (output.red <= 6u && output.green <= 6u && output.blue <= 6u))) {
        output.alpha = 0u;
        output.visible = false;
    }

    return true;
}

} // namespace VLS
