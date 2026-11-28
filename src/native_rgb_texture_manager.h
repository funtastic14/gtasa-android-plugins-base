#pragma once

struct CVehicle;

namespace VLS {
namespace NativeRgbTextureManager {

// Applies the configured OFF/ON lamp atlas pair to the active vehicle model.
// Only native GTA lamp-atlas material names are eligible for replacement.
bool Update(CVehicle* vehicle, int modelId);

// Clears the active-clump de-duplication state without changing materials.
void ResetActiveSelection();

// Releases VLS-owned texture references before RenderWare shutdown.
void Shutdown();

} // namespace NativeRgbTextureManager
} // namespace VLS
