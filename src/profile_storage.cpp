
#include "profile_storage.h"

#include <mod/amlmod.h>

#include <cstdio>
#include <vector>
#include <string>
#include <algorithm>
#include <cctype>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>
#include <cerrno>
#include <mutex>

extern IAML* aml;

namespace VLS {
namespace ProfileStorage {

namespace {

static std::string g_profilesDirectory;
static std::string g_diagnosticsDirectory;
static std::string g_fontsDirectory;
static std::string g_texturesDirectory;
static std::string g_nativeRgbDirectory;
static std::string g_nativeRgbTexturesDirectory;
static bool g_initialized = false;

// Complex per-vehicle LED matrices can serialize beyond 1 MiB. Keep a
// bounded but more realistic limit so large active profiles remain loadable.
static const size_t MAX_PROFILE_SIZE = 8 * 1024 * 1024;
static const size_t MAX_DIAGNOSTIC_SIZE = 256 * 1024;
static const size_t MAX_FONT_SIZE = 4096;
static const size_t MAX_TTF_FONT_SIZE = 2 * 1024 * 1024;
// Encoded image ceiling; decoded RGBA is separately bounded to 1024x1024.
static const size_t MAX_TEXTURE_SIZE = 4 * 1024 * 1024;
static const size_t MAX_NATIVE_RGB_CONFIG_SIZE = 64 * 1024;

static bool BuildProfilePath(
    int modelId,
    char* output,
    size_t outputSize
) {
    if (g_profilesDirectory.empty() ||
        output == nullptr ||
        outputSize == 0) {
        return false;
    }

    char fileName[32];

    if (modelId < 0) {
        std::snprintf(
            fileName,
            sizeof(fileName),
            "default.json"
        );
    } else {
        std::snprintf(
            fileName,
            sizeof(fileName),
            "%d.json",
            modelId
        );
    }

    const int result = std::snprintf(
        output,
        outputSize,
        "%s/%s",
        g_profilesDirectory.c_str(),
        fileName
    );

    return result > 0 &&
        static_cast<size_t>(result) < outputSize;
}

static bool IsSafeDiagnosticFileName(
    const std::string& fileName
) {
    if (fileName.empty() || fileName.size() > 64)
        return false;

    for (size_t i = 0; i < fileName.size(); ++i) {
        const char c = fileName[i];

        const bool valid =
            (c >= 'a' && c <= 'z') ||
            (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') ||
            c == '_' ||
            c == '-' ||
            c == '.';

        if (!valid)
            return false;
    }

    if (fileName == "." || fileName == "..")
        return false;

    return true;
}

static bool BuildDiagnosticPath(
    const std::string& fileName,
    char* output,
    size_t outputSize
) {
    if (g_diagnosticsDirectory.empty() ||
        output == nullptr ||
        outputSize == 0 ||
        !IsSafeDiagnosticFileName(fileName)) {
        return false;
    }

    const int result = std::snprintf(
        output,
        outputSize,
        "%s/%s",
        g_diagnosticsDirectory.c_str(),
        fileName.c_str()
    );

    return result > 0 &&
        static_cast<size_t>(result) < outputSize;
}

}

bool Init() {
    if (g_initialized)
        return true;

    if (aml == nullptr)
        return false;

    const char* basePath = aml->GetInternalModsPath();

    if (basePath == nullptr || basePath[0] == '\0')
        return false;

    std::string rootDirectory(basePath);

    if (rootDirectory.back() != '/')
        rootDirectory += '/';

    rootDirectory += "VehicleLEDSystem";

    if (!aml->IsDirectory(rootDirectory.c_str())) {
        if (!aml->CreateDirRecursive(rootDirectory.c_str()))
            return false;
    }

    g_profilesDirectory = rootDirectory + "/profiles";

    if (!aml->IsDirectory(g_profilesDirectory.c_str())) {
        if (!aml->CreateDirRecursive(g_profilesDirectory.c_str())) {
            g_profilesDirectory.clear();
            return false;
        }
    }

    g_diagnosticsDirectory = rootDirectory + "/diagnostics";

    if (!aml->IsDirectory(g_diagnosticsDirectory.c_str())) {
        if (!aml->CreateDirRecursive(g_diagnosticsDirectory.c_str())) {
            g_diagnosticsDirectory.clear();
            return false;
        }
    }

    g_fontsDirectory = rootDirectory + "/fonts";
    if (!aml->IsDirectory(g_fontsDirectory.c_str())) {
        if (!aml->CreateDirRecursive(g_fontsDirectory.c_str())) {
            g_fontsDirectory.clear();
            return false;
        }
    }

    g_texturesDirectory = rootDirectory + "/textures";
    if (!aml->IsDirectory(g_texturesDirectory.c_str())) {
        if (!aml->CreateDirRecursive(g_texturesDirectory.c_str())) {
            g_texturesDirectory.clear();
            return false;
        }
    }

    const std::string eyeTexturesDirectory = g_texturesDirectory + "/strobo_eyes/custom";
    if (!aml->IsDirectory(eyeTexturesDirectory.c_str()) &&
        !aml->CreateDirRecursive(eyeTexturesDirectory.c_str())) {
        g_texturesDirectory.clear();
        return false;
    }

    g_nativeRgbDirectory = rootDirectory + "/native_rgb";
    if (!aml->IsDirectory(g_nativeRgbDirectory.c_str()) &&
        !aml->CreateDirRecursive(g_nativeRgbDirectory.c_str())) {
        g_nativeRgbDirectory.clear();
        return false;
    }

    g_nativeRgbTexturesDirectory = g_texturesDirectory + "/native_rgb";
    if (!aml->IsDirectory(g_nativeRgbTexturesDirectory.c_str()) &&
        !aml->CreateDirRecursive(g_nativeRgbTexturesDirectory.c_str())) {
        g_nativeRgbTexturesDirectory.clear();
        return false;
    }

    g_initialized = true;

    return true;
}

const char* GetProfilesDirectory() {
    if (!g_initialized)
        return nullptr;

    return g_profilesDirectory.c_str();
}

const char* GetDiagnosticsDirectory() {
    if (!g_initialized)
        return nullptr;

    return g_diagnosticsDirectory.c_str();
}

const char* GetNativeRgbDirectory() {
    if (!g_initialized || g_nativeRgbDirectory.empty())
        return nullptr;
    return g_nativeRgbDirectory.c_str();
}

const char* GetNativeRgbTexturesDirectory() {
    if (!g_initialized || g_nativeRgbTexturesDirectory.empty())
        return nullptr;
    return g_nativeRgbTexturesDirectory.c_str();
}

bool LoadNativeRgbVariantConfig(std::string& config, std::string& diagnostic) {
    config.clear();
    diagnostic.clear();
    if (!g_initialized) {
        diagnostic = "ProfileStorage not initialized";
        return false;
    }
    if (aml == nullptr) {
        diagnostic = "AML interface unavailable";
        return false;
    }
    if (g_nativeRgbDirectory.empty()) {
        diagnostic = "Native RGB directory path is empty";
        return false;
    }
    const std::string path = g_nativeRgbDirectory + "/vehicles.ini";
    if (!aml->FileExists(path.c_str())) {
        diagnostic = "vehicles.ini not found: " + path;
        return false;
    }
    const size_t size = aml->FileSize(path.c_str());
    if (size == 0) {
        diagnostic = "vehicles.ini is empty: " + path;
        return false;
    }
    if (size > MAX_NATIVE_RGB_CONFIG_SIZE) {
        diagnostic = "vehicles.ini exceeds 64 KB: " + path;
        return false;
    }
    std::vector<char> buffer(size + 1, 0);
    const int read = aml->ReadFileToBuffer(path.c_str(), buffer.data(), size + 1);
    if (read <= 0 || static_cast<size_t>(read) > size) {
        char detail[96];
        std::snprintf(detail, sizeof(detail), "vehicles.ini read failed (size=%u read=%d): ",
            static_cast<unsigned int>(size), read);
        diagnostic = std::string(detail) + path;
        return false;
    }
    config.assign(buffer.data(), static_cast<size_t>(read));
    char detail[96];
    std::snprintf(detail, sizeof(detail), "vehicles.ini read OK (%d bytes): ", read);
    diagnostic = std::string(detail) + path;
    return true;
}

ProfileFileState InspectProfileFile(int modelId) {
    if (!g_initialized || aml == nullptr)
        return ProfileFileState::Unavailable;

    char filePath[512];
    if (!BuildProfilePath(modelId, filePath, sizeof(filePath)))
        return ProfileFileState::Unavailable;

    struct stat fileInfo {};
    if (::stat(filePath, &fileInfo) == 0)
        return S_ISREG(fileInfo.st_mode)
            ? ProfileFileState::Present
            : ProfileFileState::Unavailable;

    // Only a definite "not found" means a new profile may be created.
    // Permission errors, I/O errors, and other failures must fail closed.
    return errno == ENOENT
        ? ProfileFileState::Missing
        : ProfileFileState::Unavailable;
}

bool SaveProfileJson(
    int modelId,
    const std::string& json
) {
    if (!g_initialized ||
        aml == nullptr ||
        json.empty()) {
        return false;
    }

    if (json.size() > MAX_PROFILE_SIZE)
        return false;

    char filePath[512];

    if (!BuildProfilePath(
        modelId,
        filePath,
        sizeof(filePath)
    )) {
        return false;
    }

    // Commit via a sibling temporary file so an interrupted write cannot
    // truncate the last valid profile.
    char temporaryPath[544];
    const int temporaryLength = std::snprintf(
        temporaryPath, sizeof(temporaryPath), "%s.tmp", filePath
    );
    if (temporaryLength <= 0 ||
        static_cast<size_t>(temporaryLength) >= sizeof(temporaryPath))
        return false;

    std::FILE* output = std::fopen(temporaryPath, "wb");
    if (output == nullptr)
        return false;

    const size_t bytesWritten = std::fwrite(json.data(), 1, json.size(), output);
    const bool flushed = std::fflush(output) == 0;
    const bool synced = flushed && ::fsync(::fileno(output)) == 0;
    const bool closed = std::fclose(output) == 0;

    if (bytesWritten != json.size() || !flushed || !synced || !closed) {
        std::remove(temporaryPath);
        return false;
    }

    if (std::rename(temporaryPath, filePath) != 0) {
        std::remove(temporaryPath);
        return false;
    }

    // Verify that the final destination contains the exact serialized data.
    std::string verification;
    if (!LoadProfileJson(modelId, verification) || verification != json)
        return false;

    return true;
}

bool LoadProfileJson(
    int modelId,
    std::string& json
) {
    json.clear();

    if (!g_initialized || aml == nullptr)
        return false;

    char filePath[512];

    if (!BuildProfilePath(
        modelId,
        filePath,
        sizeof(filePath)
    )) {
        return false;
    }

    if (!aml->FileExists(filePath))
        return false;

    const size_t fileSize = aml->FileSize(filePath);

    if (fileSize == 0 || fileSize > MAX_PROFILE_SIZE)
        return false;

    std::vector<char> buffer(fileSize + 1, '\0');

    const int bytesRead = aml->ReadFileToBuffer(
        filePath,
        buffer.data(),
        fileSize + 1
    );

    if (bytesRead <= 0 ||
        static_cast<size_t>(bytesRead) > fileSize) {
        return false;
    }

    buffer[bytesRead] = '\0';

    json.assign(
        buffer.data(),
        static_cast<size_t>(bytesRead)
    );

    return true;
}

bool LoadFontBitmap(const std::string& fontName, std::string& bitmap) {
    bitmap.clear();
    if (!g_initialized || aml == nullptr || fontName.empty() || fontName.size() > 32)
        return false;
    for (char c : fontName) {
        const bool valid = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                           (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!valid) return false;
    }
    char path[512];
    const int length = std::snprintf(path, sizeof(path), "%s/%s.vlsfont",
        g_fontsDirectory.c_str(), fontName.c_str());
    if (length <= 0 || static_cast<size_t>(length) >= sizeof(path) || !aml->FileExists(path))
        return false;
    const size_t size = aml->FileSize(path);
    if (size == 0 || size > MAX_FONT_SIZE)
        return false;
    std::vector<char> buffer(size + 1, 0);
    const int read = aml->ReadFileToBuffer(path, buffer.data(), size + 1);
    if (read <= 0 || static_cast<size_t>(read) > size)
        return false;
    bitmap.assign(buffer.data(), static_cast<size_t>(read));
    return true;
}

bool LoadFontTrueType(const std::string& fontName, std::string& fontData) {
    fontData.clear();
    if (!g_initialized || aml == nullptr || fontName.empty() || fontName.size() > 28)
        return false;
    for (char c : fontName) {
        const bool valid = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                           (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!valid) return false;
    }
    char path[512];
    const int length = std::snprintf(path, sizeof(path), "%s/%s.ttf",
        g_fontsDirectory.c_str(), fontName.c_str());
    if (length <= 0 || static_cast<size_t>(length) >= sizeof(path) || !aml->FileExists(path))
        return false;
    const size_t size = aml->FileSize(path);
    if (size < 128 || size > MAX_TTF_FONT_SIZE)
        return false;
    std::vector<char> buffer(size + 1, 0);
    const int read = aml->ReadFileToBuffer(path, buffer.data(), size + 1);
    if (read <= 0 || static_cast<size_t>(read) > size)
        return false;
    fontData.assign(buffer.data(), static_cast<size_t>(read));
    return true;
}


bool ListFontTrueType(std::vector<std::string>& fontNames) {
    fontNames.clear();
    if (!g_initialized || aml == nullptr || g_fontsDirectory.empty())
        return false;

    DIR* directory = opendir(g_fontsDirectory.c_str());
    if (directory == nullptr)
        return false;

    struct dirent* entry = nullptr;
    while ((entry = readdir(directory)) != nullptr) {
        if (entry->d_type == DT_DIR)
            continue;

        const std::string fileName(entry->d_name);
        if (fileName.size() <= 4)
            continue;

        std::string extension = fileName.substr(fileName.size() - 4);
        for (char& c : extension)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (extension != ".ttf")
            continue;

        const std::string fontName = fileName.substr(0, fileName.size() - 4);
        if (fontName.empty() || fontName.size() > 28)
            continue;

        bool safeName = true;
        for (char c : fontName) {
            const bool valid = (c >= 'a' && c <= 'z') ||
                (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                c == '_' || c == '-';
            if (!valid) {
                safeName = false;
                break;
            }
        }
        if (!safeName)
            continue;

        const std::string fullPath = g_fontsDirectory + "/" + fileName;
        if (!aml->FileExists(fullPath.c_str()))
            continue;
        const size_t size = aml->FileSize(fullPath.c_str());
        if (size < 128 || size > MAX_TTF_FONT_SIZE)
            continue;

        fontNames.push_back(fontName);
    }
    closedir(directory);

    std::sort(fontNames.begin(), fontNames.end());
    return true;
}

bool LoadTexturePpm(const std::string& textureName, std::string& ppm) {
    ppm.clear();
    if (!g_initialized || aml == nullptr || textureName.empty() || textureName.size() > 32)
        return false;
    for (char c : textureName) {
        const bool valid = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                           (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!valid) return false;
    }
    char path[512];
    const int length = std::snprintf(path, sizeof(path), "%s/%s.ppm",
        g_texturesDirectory.c_str(), textureName.c_str());
    if (length <= 0 || static_cast<size_t>(length) >= sizeof(path) || !aml->FileExists(path))
        return false;
    const size_t size = aml->FileSize(path);
    if (size == 0 || size > MAX_TEXTURE_SIZE)
        return false;
    std::vector<char> buffer(size + 1, 0);
    const int read = aml->ReadFileToBuffer(path, buffer.data(), size + 1);
    if (read <= 0 || static_cast<size_t>(read) > size)
        return false;
    ppm.assign(buffer.data(), static_cast<size_t>(read));
    return true;
}

bool LoadTexturePng(const std::string& textureName, std::string& png) {
    png.clear();
    if (!g_initialized || aml == nullptr || textureName.empty() || textureName.size() > 32)
        return false;
    for (char c : textureName) {
        const bool valid = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                           (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!valid) return false;
    }
    char path[512];
    const int length = std::snprintf(path, sizeof(path), "%s/%s.png",
        g_texturesDirectory.c_str(), textureName.c_str());
    if (length <= 0 || static_cast<size_t>(length) >= sizeof(path) || !aml->FileExists(path))
        return false;
    const size_t size = aml->FileSize(path);
    if (size == 0 || size > MAX_TEXTURE_SIZE)
        return false;
    std::vector<char> buffer(size + 1, 0);
    const int read = aml->ReadFileToBuffer(path, buffer.data(), size + 1);
    if (read <= 0 || static_cast<size_t>(read) > size)
        return false;
    png.assign(buffer.data(), static_cast<size_t>(read));
    return true;
}

bool LoadEyePairPng(
    uint8_t pairIndex,
    bool pupil,
    std::string& png
) {
    png.clear();
    if (!g_initialized || aml == nullptr || pairIndex == 0 || pairIndex > 32)
        return false;
    char path[512];
    const int length = std::snprintf(
        path, sizeof(path), "%s/strobo_eyes/custom/%s%u.png",
        g_texturesDirectory.c_str(), pupil ? "pupil" : "iris",
        static_cast<unsigned int>(pairIndex)
    );
    if (length <= 0 || static_cast<size_t>(length) >= sizeof(path) ||
        !aml->FileExists(path))
        return false;
    const size_t size = aml->FileSize(path);
    if (size == 0 || size > MAX_TEXTURE_SIZE)
        return false;
    std::vector<char> buffer(size + 1, 0);
    const int read = aml->ReadFileToBuffer(path, buffer.data(), size + 1);
    if (read <= 0 || static_cast<size_t>(read) > size)
        return false;
    png.assign(buffer.data(), static_cast<size_t>(read));
    return true;
}

bool LoadEyeBrowsPng(std::string& png) {
    png.clear();
    if (!g_initialized || aml == nullptr)
        return false;
    const std::string path = g_texturesDirectory + "/strobo_eyes/custom/eyebrows.png";
    if (!aml->FileExists(path.c_str()))
        return false;
    const size_t size = aml->FileSize(path.c_str());
    if (size == 0 || size > MAX_TEXTURE_SIZE)
        return false;
    std::vector<char> buffer(size + 1, 0);
    const int read = aml->ReadFileToBuffer(path.c_str(), buffer.data(), size + 1);
    if (read <= 0 || static_cast<size_t>(read) > size)
        return false;
    png.assign(buffer.data(), static_cast<size_t>(read));
    return true;
}

bool AppendDiagnosticText(
    const std::string& fileName,
    const std::string& text
) {
    static std::mutex appendMutex;
    const std::lock_guard<std::mutex> lock(appendMutex);
    if (!g_initialized || aml == nullptr || text.empty() || text.size() > MAX_DIAGNOSTIC_SIZE)
        return false;

    char filePath[512];
    if (!BuildDiagnosticPath(fileName, filePath, sizeof(filePath)))
        return false;

    FILE* file = std::fopen(filePath, "ab+");
    if (file == nullptr)
        return false;

    bool ok = true;
    if (std::fseek(file, 0, SEEK_END) != 0) {
        ok = false;
    } else {
        const long currentSize = std::ftell(file);
        if (currentSize < 0) {
            ok = false;
        } else if (static_cast<size_t>(currentSize) + text.size() > MAX_DIAGNOSTIC_SIZE) {
            std::fclose(file);
            file = std::fopen(filePath, "wb");
            if (file == nullptr)
                return false;
        }
    }

    if (ok) {
        ok = std::fwrite(text.data(), 1, text.size(), file) == text.size();
        std::fflush(file);
    }
    std::fclose(file);
    return ok;
}

bool SaveDiagnosticText(
    const std::string& fileName,
    const std::string& text
) {
    if (!g_initialized ||
        aml == nullptr ||
        text.empty() ||
        text.size() > MAX_DIAGNOSTIC_SIZE) {
        return false;
    }

    char filePath[512];

    if (!BuildDiagnosticPath(
        fileName,
        filePath,
        sizeof(filePath)
    )) {
        return false;
    }

    return aml->WriteBufferToFile(
        filePath,
        text.data(),
        text.size()
    );
}

}
}
