#include "vehicle_light_engine.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include <plugin-sdk/game_sa/base/Matrix.h>
#include <plugin-sdk/game_sa/engine/PointLights.h>
#include <plugin-sdk/game_sa/other/Coronas.h>
#include <plugin-sdk/game_sa/entity/Vehicle.h>

namespace VLS {

namespace {

// GTA SA's CPointLights pool is a fixed 32-entry array. Light World runs
// first and may use up to three entries; High Beam then uses up to six more.
// The remaining entries stay available to the game's other lighting systems.
constexpr uint32_t kGamePointLightCapacity = 32;
constexpr uint32_t kHighBeamPointLightBudget = 6;
constexpr uint32_t kLightWorldPointLightBudget = 3;


} // namespace

void VehicleLightEngine::AddHighBeam(
    CVehicle* vehicle,
    const VehicleProfile& profile
) {
    if (vehicle == nullptr || !profile.enabled ||
        !profile.nativeLights.highBeamEnabled) {
        return;
    }

    CMatrix* matrix = vehicle->GetMatrix();
    if (matrix == nullptr)
        return;

    const float range = std::max(
        10.0f,
        std::min(500.0f, profile.nativeLights.highBeamRange)
    );
    const float intensity = std::max(
        0.1f,
        std::min(4.0f, profile.nativeLights.highBeamIntensity)
    );

    // GTA vehicle matrix basis: right = lateral, up = vertical, at = forward.
    // The previous implementation used 'up' as forward, aiming the spotlights
    // toward the sky instead of along the road.
    const CVector forward = matrix->at;
    const CVector right = matrix->right;
    const CVector vertical = matrix->up;
    const CVector base = matrix->pos + forward * 1.8f + vertical * 0.45f;

    const float widthDegrees = std::max(
        5.0f, std::min(45.0f, profile.nativeLights.highBeamWidthDegrees));
    const float halfSpread = std::tan(widthDegrees * 0.00872664625997f);
    // Three rays per lamp make width changes visible while retaining a
    // center beam. Six lights are still a bounded, allocation-free update.
    const float rayOffsets[3] = {-halfSpread, 0.0f, halfSpread};
    const float rayEnergy = intensity * 0.65f;
    // Light World is registered first and reserves up to three entries.
    // High Beam may then use at most six more, leaving the rest to game systems.
    const uint32_t highBeamLimit =
        kGamePointLightCapacity - kLightWorldPointLightBudget;
    if (CPointLights::NumLights >= highBeamLimit)
        return;
    for (int side = -1; side <= 1; side += 2) {
        const CVector position = base + right * (0.55f * side);
        for (int ray = 0; ray < 3; ++ray) {
            if (CPointLights::NumLights >= highBeamLimit)
                return;
            CVector direction = forward + right * rayOffsets[ray];
            direction.NormaliseAndMag();
            CPointLights::AddLight(
                PLTYPE_SPOTLIGHT,
                position,
                direction,
                range,
                rayEnergy,
                rayEnergy,
                rayEnergy,
                FOGEFF_ON,
                false,
                vehicle
            );
        }
    }
}


namespace {

static const LedEffectConfig* FindLightWorldEffect(const LedPlacement& placement) {
    if (placement.activeEffectIndex < placement.effects.size()) {
        const LedEffectConfig& active = placement.effects[placement.activeEffectIndex];
        if (active.enabled && std::isfinite(active.brightness) &&
            active.brightness > 0.01f)
            return &active;
    }
    for (const LedEffectConfig& effect : placement.effects) {
        if (effect.enabled && std::isfinite(effect.brightness) &&
            effect.brightness > 0.01f)
            return &effect;
    }
    return nullptr;
}

static bool IsLightWorldPlacementEligible(
    const LedPlacement& placement,
    const LightWorldConfig& config
) {
    if (!placement.enabled)
        return false;

    const uint32_t zoneIndex = static_cast<uint32_t>(placement.zone);
    if (zoneIndex > static_cast<uint32_t>(LedZone::Roof) ||
        (config.zoneMask & (1u << zoneIndex)) == 0 ||
        FindLightWorldEffect(placement) == nullptr)
        return false;

    const LedTransform& t = placement.transform;
    return std::isfinite(t.x) && std::isfinite(t.y) &&
        std::isfinite(t.z) && std::isfinite(t.width) &&
        std::isfinite(t.height) && std::isfinite(t.stretchX) &&
        std::isfinite(t.stretchY) && std::isfinite(t.rotationX) &&
        std::isfinite(t.rotationY) && std::isfinite(t.rotationZ) &&
        std::isfinite(t.facingPitch) && std::isfinite(t.facingYaw) &&
        std::fabs(t.x) <= 1000.0f && std::fabs(t.y) <= 1000.0f &&
        std::fabs(t.z) <= 1000.0f && t.width > 0.0f &&
        t.height > 0.0f && t.stretchX > 0.0f && t.stretchY > 0.0f;
}

static uintptr_t MakeLightWorldCoronaId(
    const CVehicle* vehicle,
    uint32_t placementIndex
) {
    // Stable per vehicle and placement, using a VLS-specific ID namespace.
    // Keep placement indices in four-byte steps: forcing the low bit with
    // '| 1' after XOR would make adjacent even/odd indices collide.
    const uintptr_t vehicleKey = reinterpret_cast<uintptr_t>(vehicle);
    const uintptr_t placementKey =
        static_cast<uintptr_t>(0x564C5301u) +
        static_cast<uintptr_t>(placementIndex) * static_cast<uintptr_t>(4u);
    return vehicleKey ^ placementKey;
}

// Match TransformPlacementLocalPoint() at the panel center, including its
// curvature offset and rotation. Move the emitter a small distance along the
// transformed panel normal so the source is not buried in the vehicle surface.
static CVector TransformLightWorldPanelCenter(
    const LedTransform& t,
    CMatrix* matrix
) {
    float x = 0.0f;
    float y = std::isfinite(t.curvature) ? t.curvature : 0.0f;
    float z = 0.0f;
    float normalX = 0.0f;
    float normalY = 0.0f;
    float normalZ = 1.0f;
    constexpr float degreesToRadians = 0.01745329251994329577f;
    constexpr float surfaceOffset = 0.15f;
    const float rx = (t.rotationX + t.facingPitch) * degreesToRadians;
    const float ry = (t.rotationY + t.facingYaw) * degreesToRadians;
    const float rz = t.rotationZ * degreesToRadians;

    float cosine = std::cos(rx);
    float sine = std::sin(rx);
    float rotated = y * cosine - z * sine;
    z = y * sine + z * cosine;
    y = rotated;
    rotated = normalY * cosine - normalZ * sine;
    normalZ = normalY * sine + normalZ * cosine;
    normalY = rotated;

    cosine = std::cos(ry);
    sine = std::sin(ry);
    rotated = x * cosine + z * sine;
    z = -x * sine + z * cosine;
    x = rotated;
    rotated = normalX * cosine + normalZ * sine;
    normalZ = -normalX * sine + normalZ * cosine;
    normalX = rotated;

    cosine = std::cos(rz);
    sine = std::sin(rz);
    rotated = x * cosine - y * sine;
    y = x * sine + y * cosine;
    x = rotated;
    rotated = normalX * cosine - normalY * sine;
    normalY = normalX * sine + normalY * cosine;
    normalX = rotated;

    CVector panelCenterLocal(t.x + x, t.y + y, t.z + z);
    CVector panelNormalLocal(t.x + x + normalX, t.y + y + normalY,
                             t.z + z + normalZ);
    const CVector panelCenter = matrix->TransformPoint(panelCenterLocal);
    const CVector panelNormalPoint = matrix->TransformPoint(panelNormalLocal);
    return panelCenter + (panelNormalPoint - panelCenter) * surfaceOffset;
}

} // namespace

void VehicleLightEngine::AddPanelLightWorld(
    CVehicle* vehicle,
    const VehicleProfile& profile
) {
    const LightWorldConfig& config = profile.lightWorld;
    if (vehicle == nullptr || !profile.enabled || !config.enabled ||
        !std::isfinite(config.intensity) || config.intensity <= 0.01f ||
        config.maxEmitters == 0 || config.zoneMask == 0)
        return;

    CMatrix* matrix = vehicle->GetMatrix();
    if (matrix == nullptr)
        return;

    const float lightRadius = std::max(4.0f, std::min(40.0f,
        std::isfinite(config.radius) ? config.radius : 12.0f));
    const float worldIntensity = std::max(0.0f, std::min(1.0f,
        config.intensity));

    // First count eligible placements. The fixed vehicle light budget is then
    // spread across the complete eligible list instead of always favoring the
    // first placements in profile order. This is allocation-free and bounded
    // by the profile's existing placement list.
    uint32_t eligibleCount = 0;
    for (const LedPlacement& placement : profile.placements) {
        if (IsLightWorldPlacementEligible(placement, config))
            ++eligibleCount;
    }
    if (eligibleCount == 0)
        return;

    const uint32_t emitterLimit = std::min<uint32_t>(
        std::min<uint32_t>(kLightWorldPointLightBudget, config.maxEmitters), eligibleCount);
    uint32_t selectedCount = 0;
    uint32_t eligibleIndex = 0;
    uint32_t placementIndex = 0;
    uint32_t nextTargetIndex = eligibleCount / (2u * emitterLimit);

    for (const LedPlacement& placement : profile.placements) {
        const uint32_t currentPlacementIndex = placementIndex++;
        if (!IsLightWorldPlacementEligible(placement, config))
            continue;

        if (eligibleIndex++ != nextTargetIndex)
            continue;

        ++selectedCount;
        const bool lastSelected = selectedCount >= emitterLimit;
        if (!lastSelected) {
            // Pick the center of the next equal-sized bucket in the eligible
            // placement list. Advance before validation so a malformed panel
            // cannot stall selection of the remaining emitters.
            nextTargetIndex = static_cast<uint32_t>(
                (static_cast<uint64_t>(selectedCount * 2u + 1u) * eligibleCount) /
                (2u * emitterLimit)
            );
        }

        const LedEffectConfig* selected = FindLightWorldEffect(placement);
        if (selected == nullptr) {
            if (lastSelected) break;
            continue;
        }

        const LedTransform& t = placement.transform;
        const CVector position = TransformLightWorldPanelCenter(t, matrix);
        if (!std::isfinite(position.x) || !std::isfinite(position.y) ||
            !std::isfinite(position.z)) {
            if (lastSelected) break;
            continue;
        }

        const float panelWidth = std::min(80.0f, t.width * t.stretchX);
        const float panelHeight = std::min(80.0f, t.height * t.stretchY);
        const float panelHalfDiagonal =
            0.5f * std::sqrt(panelWidth * panelWidth +
                             panelHeight * panelHeight);
        const float panelCoverageRadius = std::min(40.0f,
            std::max(lightRadius, panelHalfDiagonal + 2.0f));
        const float power = std::max(0.0f, std::min(1.0f,
            worldIntensity * selected->brightness));
        if (power > 0.01f &&
            CPointLights::NumLights <
                kGamePointLightCapacity - kHighBeamPointLightBudget) {
            CPointLights::AddLight(
                PLTYPE_POINTLIGHT,
                position,
                CVector(0.0f, 0.0f, 0.0f),
                panelCoverageRadius,
                (static_cast<float>(selected->red) / 255.0f) * power,
                (static_cast<float>(selected->green) / 255.0f) * power,
                (static_cast<float>(selected->blue) / 255.0f) * power,
                FOGEFF_ON,
                false,
                vehicle
            );
        }

        // A small additive corona supplies the visible glow; the point light
        // above remains responsible for affecting nearby world geometry.
        // Keep the corona count bounded by the same per-vehicle emitter limit.
        if (power > 0.01f) {
            const uint8_t coronaIntensity = static_cast<uint8_t>(
                std::max(0.0f, std::min(200.0f, power * 200.0f)) + 0.5f);
            if (coronaIntensity > 0) {
                const float coronaSize = std::max(0.18f, std::min(
                    0.75f, panelHalfDiagonal * 0.12f));
                const float coronaRange = std::max(30.0f, std::min(
                    120.0f, panelCoverageRadius * 3.0f));
                CCoronas::RegisterCorona(
                    MakeLightWorldCoronaId(vehicle, currentPlacementIndex),
                    nullptr,
                    selected->red,
                    selected->green,
                    selected->blue,
                    coronaIntensity,
                    position,
                    coronaSize,
                    coronaRange,
                    CORONATYPE_CIRCLE,
                    FLARETYPE_NONE,
                    0,
                    0,
                    0,
                    0.0f,
                    false,
                    0.0f,
                    false,
                    100.0f,
                    false,
                    false
                );
            }
        }

        if (lastSelected)
            break;
    }
}

} // namespace VLS
