#pragma once

#include "vehicle_profile.h"

struct CVehicle;

namespace VLS {
class VehicleLightEngine {
public:
    static void AddHighBeam(CVehicle* vehicle, const VehicleProfile& profile);
    static void AddHighBeamGroundProjection(CVehicle* vehicle, const VehicleProfile& profile);
    static void ResetHighBeamGroundProjectionTexture();
    // Adds tightly bounded panel world-light sources from dedicated profile config.
    // Disabled by default; no per-DFF or NPC scanning.
    static void AddPanelLightWorld(CVehicle* vehicle, const VehicleProfile& profile);
};
}
