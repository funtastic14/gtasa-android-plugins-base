
#pragma once

#include <string>
#include <cstdint>
#include <vector>

namespace VLS {
namespace ProfileStorage {

bool Init();

const char* GetProfilesDirectory();
const char* GetDiagnosticsDirectory();
const char* GetNativeRgbDirectory();
const char* GetNativeRgbTexturesDirectory();
bool LoadNativeRgbVariantConfig(std::string& config, std::string& diagnostic);

enum class ProfileFileState {
    Missing,
    Present,
    Unavailable
};

ProfileFileState InspectProfileFile(int modelId);
bool SaveProfileJson(int modelId, const std::string& json);
bool LoadProfileJson(int modelId, std::string& json);
bool LoadFontBitmap(const std::string& fontName, std::string& bitmap);
bool LoadFontTrueType(const std::string& fontName, std::string& fontData);
bool ListFontTrueType(std::vector<std::string>& fontNames);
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
bool AppendDiagnosticText(
    const std::string& fileName,
    const std::string& text
);

}
}
