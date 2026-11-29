#pragma once
struct CVehicle;
namespace VLS { namespace NativeRgbTextureManager {
// Redirects only the selected player vehicle through GTA's native OFF/ON lamp-atlas render path.
bool Update(CVehicle* vehicle, int modelId);
void ResetActiveSelection();
void Shutdown();
} }
