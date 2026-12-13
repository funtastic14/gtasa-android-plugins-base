
#pragma once

namespace VLS {
struct VehicleProfile;
}

namespace Logic {

void Init();
void OnRenderWareShutdown();
void OnRenderWareInit();

const VLS::VehicleProfile* GetCurrentProfile();

// Opens the VLS editor and selects or creates a Strobo Eyes effect for the current vehicle.
void OpenStroboEyesEditor();

}
