
#pragma once

#include <string>
#include <cstdint>

namespace VLS {
namespace ProfileStorage {

bool Init();

const char* GetProfilesDirectory();
const char* GetDiagnosticsDirectory();
const char* GetNativeRgbDirectory();
const char* GetNativeRgbTexturesDirectory();
bool LoadNativeRgbVariantConfig(std::string& config, std::string& diagnostic);

bool SaveProfileJson(int modelId, const std::string& json);
bool LoadProfileJson(int modelId, std::string& json);
bool LoadFontBitmap(const std::string& fontName, std::string& bitmap);
bool LoadFontTrueType(const std::string& fontName, std::string& fontData);
// Copies a user-selected .ttf file into VehicleLEDSystem/fonts/ after size and extension checks.
bool ImportFontTrueType(const std::string& sourcePath, const std::string& fontName);
bool LoadTexturePpm(const std::string& textureName, std::string& ppm);
bool LoadTexturePng(const std::string& textureName, std::string& png);
// Loads one numbered custom iris/pupil PNG from textures/strobo_eyes/custom/.
bool LoadEyePairPng(uint8_t pairIndex, bool pupil, std::string& png);
// Loads one transparent PNG containing the left and right eyebrows.
bool LoadEyeBrowsPng(std::string& png);

bool SaveDiagnosticText(
    const std::string& fileName,
    const std::string& text
);

}
}
