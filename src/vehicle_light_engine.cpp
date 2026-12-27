#include "vehicle_light_engine.h"

#include <algorithm>
#include <cmath>

#include <plugin-sdk/game_sa/base/Matrix.h>
#include <plugin-sdk/game_sa/engine/PointLights.h>
#include <plugin-sdk/game_sa/entity/Vehicle.h>

namespace VLS {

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
    // GTA SA keeps a small fixed point-light pool. Avoid overrunning it when
    // several profile-enabled vehicles request high beams in the same frame.
    if (CPointLights::NumLights >= 26)
        return;
    for (int side = -1; side <= 1; side += 2) {
        const CVector position = base + right * (0.55f * side);
        for (int ray = 0; ray < 3; ++ray) {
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
    if (matrix == nullptr || CPointLights::NumLights >= 23)
        return;

    uint32_t emitted = 0;
    const uint32_t emitterLimit = std::min<uint32_t>(3, config.maxEmitters);
    const float lightRadius = std::max(4.0f, std::min(40.0f,
        std::isfinite(config.radius) ? config.radius : 12.0f));
    const float worldIntensity = std::max(0.0f, std::min(1.0f,
        config.intensity));
    for (const LedPlacement& placement : profile.placements) {
        if (!placement.enabled)
            continue;

        // Profiles can be edited externally; reject invalid enum values before
        // shifting so malformed JSON cannot trigger undefined behavior.
        const uint32_t zoneIndex = static_cast<uint32_t>(placement.zone);
        if (zoneIndex > static_cast<uint32_t>(LedZone::Roof))
            continue;
        const uint32_t zoneBit = 1u << zoneIndex;
        if ((config.zoneMask & zoneBit) == 0)
            continue;

        const LedEffectConfig* selected = nullptr;
        if (placement.activeEffectIndex < placement.effects.size()) {
            const LedEffectConfig& active =
                placement.effects[placement.activeEffectIndex];
            if (active.enabled)
                selected = &active;
        }
        if (selected == nullptr) {
            for (const LedEffectConfig& effect : placement.effects) {
                if (effect.enabled) {
                    selected = &effect;
                    break;
                }
            }
        }
        if (selected == nullptr)
            continue;

        const LedTransform& t = placement.transform;
        // Reject corrupted profile coordinates and dimensions before passing
        // them to the game light pool; NaN/Inf can poison downstream rendering.
        if (!std::isfinite(t.x) || !std::isfinite(t.y) ||
            !std::isfinite(t.z) || !std::isfinite(t.width) ||
            !std::isfinite(t.height) || !std::isfinite(t.stretchX) ||
            !std::isfinite(t.stretchY) ||
            !std::isfinite(selected->brightness) ||
            std::fabs(t.x) > 1000.0f || std::fabs(t.y) > 1000.0f ||
            std::fabs(t.z) > 1000.0f || t.width <= 0.0f ||
            t.height <= 0.0f || t.stretchX <= 0.0f || t.stretchY <= 0.0f)
            continue;
        // Match the exact vehicle-local transform used by the LED panel
        // renderer. The source stays at the panel center; panel dimensions
        // below expand its coverage without adding per-pixel/per-DFF lights.
        CVector localPosition(t.x, t.y, t.z);
        const CVector position = matrix->TransformPoint(localPosition);
        if (!std::isfinite(position.x) || !std::isfinite(position.y) ||
            !std::isfinite(position.z))
            continue;

        const float panelWidth = std::min(80.0f, t.width * t.stretchX);
        const float panelHeight = std::min(80.0f, t.height * t.stretchY);
        const float panelHalfDiagonal =
            0.5f * std::sqrt(panelWidth * panelWidth +
                             panelHeight * panelHeight);
        const float panelCoverageRadius = std::min(40.0f,
            std::max(lightRadius, panelHalfDiagonal + 2.0f));
        const float power = std::max(0.0f, std::min(1.0f,
            worldIntensity * selected->brightness));
        if (power <= 0.01f)
            continue;

        // Treat each eligible placement as one panel source. Distributing
        // the bounded vehicle budget across placements covers multiple
        // selected zones instead of spending all sources on the first panel.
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

        if (++emitted >= emitterLimit || CPointLights::NumLights >= 26)
            break;
    }
}

} // namespace VLS
