
#pragma once

#include <string>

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
bool LoadTexturePpm(const std::string& textureName, std::string& ppm);
bool LoadTexturePng(const std::string& textureName, std::string& png);
// Loads one PNG from textures/eye_designs/<design>/<layer>.png.
bool LoadEyeLayerPng(const std::string& designName, const std::string& layerName, std::string& png);

bool SaveDiagnosticText(
    const std::string& fileName,
    const std::string& text
);

}
}
