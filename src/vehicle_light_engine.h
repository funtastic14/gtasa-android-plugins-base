#pragma once

#include "vehicle_profile.h"

struct CVehicle;

namespace VLS {
class VehicleLightEngine {
public:
    static void AddHighBeam(CVehicle* vehicle, const VehicleProfile& profile);
    // Adds a tightly bounded world-light source for each eligible LED panel.
    // Uses existing per-effect spread controls; legacy profiles stay disabled.
    static void AddPanelLightWorld(CVehicle* vehicle, const VehicleProfile& profile);
};
}
