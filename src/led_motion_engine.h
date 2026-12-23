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
        case LedMotionPattern::LadderSweepPulse:
        case LedMotionPattern::LadderSweep:
    case LedMotionPattern::LadderSweepReverse:
    case LedMotionPattern::LadderSweepCenterOut:
    case LedMotionPattern::LadderSweepCenterIn:
    case LedMotionPattern::LadderSweepDoubleRunner:
    case LedMotionPattern::LadderSweepDiagonal:
    case LedMotionPattern::LadderSweepVertical:
    case LedMotionPattern::LadderSweepAlternating: {
        // Smooth shared-canvas ladder transit. A cosine ping-pong runner
        // gives zero-speed turnarounds and a seamless full cycle; rung phases
        // are offset without wrapping geometry or switching rails abruptly.
        const bool vertical = pattern == LedMotionPattern::LadderSweepVertical;
        const uint16_t rungCount = std::max<uint16_t>(2u,
            std::min<uint16_t>(7u, vertical ? columns : rows));
        const float rungCoord = vertical ? x : y;
        const float along = vertical ? y : x;
        const float rungIndexF = std::min<float>(rungCount - 1u,
            std::floor(clamp01(rungCoord) * rungCount));
        const uint16_t rung = static_cast<uint16_t>(rungIndexF);
        const float rungCenter = (rungIndexF + 0.5f) / rungCount;
        const float rungLine = clamp01(1.0f -
            std::fabs(rungCoord - rungCenter) * rungCount * 2.15f);
        const float offset = rungIndexF * 0.24f;
        float travel = 0.5f - 0.5f * std::cos((phase + offset) * PI2);
        if (pattern == LedMotionPattern::LadderSweepReverse ||
            (pattern == LedMotionPattern::LadderSweepAlternating && (rung & 1u)))
            travel = 1.0f - travel;
        float headA = 0.07f + travel * 0.86f;
        float headB = 0.93f - travel * 0.86f;
        if (pattern == LedMotionPattern::LadderSweepCenterOut) {
            headA = 0.50f + travel * 0.43f;
            headB = 0.50f - travel * 0.43f;
        } else if (pattern == LedMotionPattern::LadderSweepCenterIn) {
            headA = 0.07f + travel * 0.43f;
            headB = 0.93f - travel * 0.43f;
        }
        const float diagonalCoord = rungCoord + along * 0.28f;
        const float diagonalDistance = std::fabs(diagonalCoord -
            (std::floor(diagonalCoord * rungCount) + 0.5f) / rungCount);
        const float diagonalRung = clamp01(1.0f - diagonalDistance * rungCount * 2.0f);
        const float beamWidth = std::max<float>(7.0f,
            (vertical ? rows : columns) * 0.88f);
        const float beamA = clamp01(1.0f - std::fabs(along - headA) * beamWidth);
        const float beamB = clamp01(1.0f - std::fabs(along - headB) * beamWidth);
        float runners = beamA;
        if (pattern == LedMotionPattern::LadderSweepCenterOut ||
            pattern == LedMotionPattern::LadderSweepCenterIn ||
            pattern == LedMotionPattern::LadderSweepDoubleRunner)
            runners = std::max(beamA, beamB);
        if (pattern == LedMotionPattern::LadderSweepDiagonal)
            runners = std::max(runners, diagonalRung *
                std::max(motionBand(along - headA, 0.065f),
                         motionBand(along - headB, 0.065f)));
        const float railCoord = vertical ? y : x;
        const float railA = clamp01(1.0f - std::fabs(railCoord - 0.08f) *
            std::max<float>(8.0f, vertical ? rows : columns));
        const float railB = clamp01(1.0f - std::fabs(railCoord - 0.92f) *
            std::max<float>(8.0f, vertical ? rows : columns));
        const float railPulse = 0.5f + 0.5f * std::sin((phase + offset) * PI2);
        const float railSwitch = std::max(railA * (0.35f + 0.65f * railPulse),
            railB * (0.35f + 0.65f * (1.0f - railPulse)));
        const float rungGlow = rungLine * (0.24f + 0.24f * railPulse + 0.52f * runners);
        return std::max(rungGlow, railSwitch * 0.48f);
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
