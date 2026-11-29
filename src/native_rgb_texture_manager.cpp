#include "native_rgb_texture_manager.h"

#include "profile_storage.h"

#include <mod/logger.h>
#include <mod/texture_loader.h>

#include <plugin-sdk/game_sa/entity/Vehicle.h>
#include <plugin-sdk/game_sa/base/Timer.h>
#include <plugin-sdk/renderware/RpAtomic.h>
#include <plugin-sdk/renderware/RpClump.h>
#include <plugin-sdk/renderware/RpGeometry.h>
#include <plugin-sdk/renderware/RpMaterial.h>
#include <plugin-sdk/renderware/RwRaster.h>
#include <plugin-sdk/renderware/RwTexture.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace VLS {
namespace NativeRgbTextureManager {
namespace {

struct TexturePair {
    std::string group;
    RwTexture* off = nullptr;
    RwTexture* on = nullptr;
};

struct ApplyContext {
    const TexturePair* pair = nullptr;
    uint32_t offApplied = 0;
    uint32_t onApplied = 0;
    uint32_t dimensionMismatch = 0;
    uint32_t atomics = 0;
    uint32_t geometries = 0;
    uint32_t materials = 0;
    uint32_t offFound = 0;
    uint32_t onFound = 0;
    uint32_t atomicIndex = 0;
    char mismatchSamples[1200]{};
    size_t mismatchSamplesLength = 0;
};

static std::unordered_map<int, std::string> g_modelGroups;
static bool g_configLoaded = false;
static TexturePair g_loadedPair;
static uintptr_t g_lastClump = 0;
static int g_lastModelId = -1;
static std::string g_lastGroup;
static uint32_t g_nextRetryAtMs = 0;
static uint32_t g_retryCount = 0;
static uint32_t g_firstAttemptAtMs = 0;
static std::string g_diagnosticText;
static std::string g_lastFailureDetail;

static bool RetryWindowOpen(uint32_t now) {
    return g_nextRetryAtMs == 0 ||
        static_cast<int32_t>(now - g_nextRetryAtMs) >= 0;
}

static void WriteDiagnostic(const std::string& status, const std::string& detail) {
    char header[2048];
    const uint32_t now = CTimer::GetTimeMS();
    const uint32_t elapsed = g_firstAttemptAtMs == 0 ? 0 : now - g_firstAttemptAtMs;
    const int length = std::snprintf(
        header, sizeof(header),
        "VLS NATIVE RGB MULTI TEXTURE DIAGNOSTIC\n"
        "Status: %s\n"
        "Elapsed since first attempt: %u ms\n"
        "Retry count: %u\n"
        "Last update time: %u ms\n"
        "Detail: %s\n",
        status.c_str(), static_cast<unsigned int>(elapsed),
        static_cast<unsigned int>(g_retryCount),
        static_cast<unsigned int>(now), detail.c_str()
    );
    if (length > 0 && static_cast<size_t>(length) < sizeof(header)) {
        g_diagnosticText.assign(header, static_cast<size_t>(length));
        ProfileStorage::SaveDiagnosticText("native_rgb_texture.txt", g_diagnosticText);
    }
}

static bool BeginRetry(uint32_t now, const std::string& status, const std::string& detail) {
    if (g_firstAttemptAtMs == 0)
        g_firstAttemptAtMs = now;
    ++g_retryCount;
    g_nextRetryAtMs = now + 1000;
    WriteDiagnostic(status, g_lastFailureDetail.empty() ? detail : g_lastFailureDetail);
    return false;
}

static std::string Trim(const std::string& value) {
    const size_t first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return std::string();
    const size_t last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

static std::string Lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

static bool IsSafeGroupName(const std::string& name) {
    if (name.empty() || name.size() > 32)
        return false;
    for (unsigned char c : name) {
        if (!std::isalnum(c) && c != '_' && c != '-')
            return false;
    }
    return true;
}

static bool ParseModelIds(
    const std::string& value,
    const std::string& group
) {
    size_t start = 0;
    bool any = false;
    while (start < value.size()) {
        const size_t comma = value.find(',', start);
        const size_t end = comma == std::string::npos ? value.size() : comma;
        const std::string token = Trim(value.substr(start, end - start));
        if (!token.empty()) {
            char* tail = nullptr;
            const long modelId = std::strtol(token.c_str(), &tail, 10);
            if (tail != token.c_str() && *tail == '\0' &&
                modelId >= 0 && modelId <= 10000) {
                const int id = static_cast<int>(modelId);
                const auto inserted = g_modelGroups.emplace(id, group);
                if (!inserted.second && inserted.first->second != group) {
                    logger->Error(
                        "[VLS] Native RGB texture config: model %d already belongs to group '%s'; ignoring group '%s'.",
                        id, inserted.first->second.c_str(), group.c_str()
                    );
                } else {
                    any = true;
                }
            } else {
                logger->Error(
                    "[VLS] Native RGB texture config: invalid model ID '%s' in group '%s'.",
                    token.c_str(), group.c_str()
                );
            }
        }
        if (comma == std::string::npos)
            break;
        start = comma + 1;
    }
    return any;
}

static bool LoadConfigOnce() {
    if (g_configLoaded)
        return true;

    std::string config;
    std::string readDiagnostic;
    if (!ProfileStorage::LoadNativeRgbVariantConfig(config, readDiagnostic)) {
        g_lastFailureDetail = readDiagnostic;
        logger->Error("[VLS] Native RGB config read failed: %s", readDiagnostic.c_str());
        WriteDiagnostic("CONFIG_READ_FAILED", readDiagnostic);
        return false;
    }

    std::string currentGroup;
    size_t lineStart = 0;
    while (lineStart <= config.size()) {
        const size_t newline = config.find('\n', lineStart);
        const size_t lineEnd = newline == std::string::npos ? config.size() : newline;
        std::string line = Trim(config.substr(lineStart, lineEnd - lineStart));
        if (!line.empty() && line[0] != ';' && line[0] != '#') {
            if (line.front() == '[' && line.back() == ']') {
                currentGroup = Trim(line.substr(1, line.size() - 2));
                if (!IsSafeGroupName(currentGroup)) {
                    logger->Error(
                        "[VLS] Native RGB texture config: invalid group name '%s'.",
                        currentGroup.c_str()
                    );
                    currentGroup.clear();
                }
            } else {
                const size_t equals = line.find('=');
                if (equals != std::string::npos && !currentGroup.empty()) {
                    const std::string key = Lower(Trim(line.substr(0, equals)));
                    const std::string value = Trim(line.substr(equals + 1));
                    if (key == "models")
                        ParseModelIds(value, currentGroup);
                }
            }
        }
        if (newline == std::string::npos)
            break;
        lineStart = newline + 1;
    }

    g_configLoaded = true;
    char detail[320];
    std::snprintf(
        detail, sizeof(detail), "%s; parsed model mappings=%u",
        readDiagnostic.c_str(), static_cast<unsigned int>(g_modelGroups.size())
    );
    logger->Info("[VLS] Native RGB config: %s", detail);
    WriteDiagnostic(g_modelGroups.empty() ? "CONFIG_READ_NO_VALID_MAPPING" : "CONFIG_OK", detail);
    return true;
}

static bool IsTextureFamily(
    const std::string& rawName,
    const char* baseName
) {
    const std::string name = Lower(rawName);
    const size_t baseLength = std::strlen(baseName);
    if (name.compare(0, baseLength, baseName) != 0)
        return false;
    return name.size() == baseLength ||
        (name.size() > baseLength && name[baseLength] == '_');
}

static int GetLampTextureKind(const char* rawName) {
    if (rawName == nullptr || rawName[0] == '\0')
        return 0;
    const std::string name(rawName);
    if (IsTextureFamily(name, "vehiclelightson128"))
        return 2; // ON atlas
    if (IsTextureFamily(name, "vehiclelights128") ||
        IsTextureFamily(name, "vehiclelight128"))
        return 1; // OFF atlas
    return 0;
}

static void ReleasePair(TexturePair& pair) {
    if (pair.off != nullptr) {
        RwTextureDestroy(pair.off);
        pair.off = nullptr;
    }
    if (pair.on != nullptr) {
        RwTextureDestroy(pair.on);
        pair.on = nullptr;
    }
    pair.group.clear();
}

static bool LoadPair(const std::string& group) {
    if (g_loadedPair.group == group &&
        g_loadedPair.off != nullptr && g_loadedPair.on != nullptr)
        return true;

    TexturePair next;
    next.group = group;
    const char* directory = ProfileStorage::GetNativeRgbTexturesDirectory();
    if (directory == nullptr) {
        g_lastFailureDetail = "ProfileStorage returned no native_rgb texture directory";
        WriteDiagnostic("TEXTURE_DIRECTORY_UNAVAILABLE", g_lastFailureDetail);
        return false;
    }

    char offPath[512];
    char onPath[512];
    const int offLength = std::snprintf(
        offPath, sizeof(offPath),
        "%s/vehiclelights128_%s.png", directory, group.c_str()
    );
    const int onLength = std::snprintf(
        onPath, sizeof(onPath),
        "%s/vehiclelightson128_%s.png", directory, group.c_str()
    );
    if (offLength <= 0 || onLength <= 0 ||
        static_cast<size_t>(offLength) >= sizeof(offPath) ||
        static_cast<size_t>(onLength) >= sizeof(onPath)) {
        g_lastFailureDetail = "Native RGB OFF/ON PNG path exceeded the path buffer";
        WriteDiagnostic("TEXTURE_PATH_TOO_LONG", g_lastFailureDetail);
        return false;
    }

    logger->Info("[VLS] Native RGB texture load: OFF='%s' ON='%s'", offPath, onPath);
    next.off = TextureLoader::LoadTextureFromFile(
        offPath, "vehiclelights128", 512
    );
    next.on = TextureLoader::LoadTextureFromFile(
        onPath, "vehiclelightson128", 512
    );
    if (next.off == nullptr || next.on == nullptr) {
        char detail[1100];
        std::snprintf(
            detail, sizeof(detail),
            "group=%s; OFF=%s (%s); ON=%s (%s). Check PNG existence, decode, dimensions and file access.",
            group.c_str(), offPath, next.off ? "loaded" : "FAILED",
            onPath, next.on ? "loaded" : "FAILED"
        );
        g_lastFailureDetail = detail;
        logger->Error("[VLS] Native RGB texture pair incomplete: %s", detail);
        WriteDiagnostic("PNG_LOAD_FAILED", detail);
        ReleasePair(next);
        return false;
    }

    RwRaster* offRaster = RwTextureGetRaster(next.off);
    RwRaster* onRaster = RwTextureGetRaster(next.on);
    if (offRaster == nullptr || onRaster == nullptr ||
        offRaster->width <= 0 || offRaster->height <= 0 ||
        offRaster->width != onRaster->width ||
        offRaster->height != onRaster->height ||
        offRaster->width > 512 || offRaster->height > 512) {
        char detail[256];
        std::snprintf(
            detail, sizeof(detail),
            "group=%s; OFF=%dx%d; ON=%dx%d; required: same dimensions, 1..512 px",
            group.c_str(),
            offRaster ? offRaster->width : 0, offRaster ? offRaster->height : 0,
            onRaster ? onRaster->width : 0, onRaster ? onRaster->height : 0
        );
        g_lastFailureDetail = detail;
        logger->Error("[VLS] Native RGB texture dimensions rejected: %s", detail);
        WriteDiagnostic("PNG_DIMENSION_MISMATCH", detail);
        ReleasePair(next);
        return false;
    }

    ReleasePair(g_loadedPair);
    g_loadedPair = std::move(next);
    char detail[256];
    std::snprintf(
        detail, sizeof(detail),
        "group=%s; OFF and ON PNG loaded successfully; size=%dx%d",
        group.c_str(), offRaster->width, offRaster->height
    );
    logger->Info("[VLS] Native RGB texture pair loaded: %s", detail);
    g_lastFailureDetail.clear();
    WriteDiagnostic("PNG_PAIR_LOADED", detail);
    return true;
}

static RpAtomic* ApplyToAtomic(RpAtomic* atomic, void* data) {
    if (atomic == nullptr || data == nullptr)
        return atomic;
    ApplyContext* context = static_cast<ApplyContext*>(data);
    if (context->pair == nullptr)
        return atomic;

    const uint32_t currentAtomicIndex = context->atomicIndex++;
    ++context->atomics;
    RpGeometry* geometry = atomic->geometry;
    if (geometry == nullptr || geometry->matList.materials == nullptr)
        return atomic;
    ++context->geometries;

    const RwInt32 count = std::max<RwInt32>(
        0, std::min<RwInt32>(geometry->matList.numMaterials, 256)
    );
    context->materials += static_cast<uint32_t>(count);
    for (RwInt32 i = 0; i < count; ++i) {
        RpMaterial* material = geometry->matList.materials[i];
        if (material == nullptr)
            continue;
        RwTexture* original = RpMaterialGetTexture(material);
        if (original == nullptr)
            continue;

        const int kind = GetLampTextureKind(RwTextureGetName(original));
        if (kind == 0)
            continue;

        if (kind == 2)
            ++context->onFound;
        else
            ++context->offFound;
        RwTexture* replacement = kind == 2
            ? context->pair->on : context->pair->off;
        if (replacement == nullptr || replacement == original)
            continue;

        RwRaster* sourceRaster = RwTextureGetRaster(original);
        RwRaster* customRaster = RwTextureGetRaster(replacement);
        if (sourceRaster == nullptr || customRaster == nullptr ||
            sourceRaster->width != customRaster->width ||
            sourceRaster->height != customRaster->height) {
            ++context->dimensionMismatch;
            if (context->dimensionMismatch <= 5 &&
                context->mismatchSamplesLength < sizeof(context->mismatchSamples) - 1) {
                const char* originalName = RwTextureGetName(original);
                if (originalName == nullptr)
                    originalName = "(unnamed)";
                const int written = std::snprintf(
                    context->mismatchSamples + context->mismatchSamplesLength,
                    sizeof(context->mismatchSamples) - context->mismatchSamplesLength,
                    "%s%s atomic=%u material=%d kind=%s name=%s source=%dx%d custom=%dx%d",
                    context->mismatchSamplesLength == 0 ? "" : " | ",
                    "",
                    static_cast<unsigned int>(currentAtomicIndex),
                    static_cast<int>(i),
                    kind == 2 ? "ON" : "OFF",
                    originalName,
                    sourceRaster ? sourceRaster->width : 0,
                    sourceRaster ? sourceRaster->height : 0,
                    customRaster ? customRaster->width : 0,
                    customRaster ? customRaster->height : 0
                );
                if (written > 0) {
                    const size_t available = sizeof(context->mismatchSamples) - context->mismatchSamplesLength;
                    context->mismatchSamplesLength +=
                        static_cast<size_t>(written) < available
                            ? static_cast<size_t>(written)
                            : available - 1;
                }
            }
            continue;
        }

        RpMaterialSetTexture(material, replacement);
        if (kind == 2)
            ++context->onApplied;
        else
            ++context->offApplied;
    }
    return atomic;
}

} // namespace

bool Update(CVehicle* vehicle, int modelId) {
    const uint32_t now = CTimer::GetTimeMS();
    if (vehicle == nullptr || modelId < 0 || vehicle->m_pRwClump == nullptr) {
        ResetActiveSelection();
        return false;
    }

    if (g_firstAttemptAtMs == 0)
        g_firstAttemptAtMs = now;
    if (!RetryWindowOpen(now))
        return false;

    if (!LoadConfigOnce()) {
        return BeginRetry(now, "CONFIG_READ_FAILED", "See AML log for exact vehicles.ini path and read error");
    }
    const auto mapping = g_modelGroups.find(modelId);
    if (mapping == g_modelGroups.end()) {
        char detail[160];
        std::snprintf(detail, sizeof(detail),
            "Active model=%d has no entry in vehicles.ini; verify [group] and models= list",
            modelId);
        g_lastFailureDetail = detail;
        WriteDiagnostic("MODEL_NOT_MAPPED", detail);
        g_nextRetryAtMs = now + 1000;
        return false;
    }

    RpClump* clump = vehicle->m_pRwClump;
    const uintptr_t clumpIdentity = reinterpret_cast<uintptr_t>(clump);
    if (g_lastClump == clumpIdentity &&
        g_lastModelId == modelId &&
        g_lastGroup == mapping->second)
        return true;

    if (!LoadPair(mapping->second)) {
        return BeginRetry(now, "PNG_PAIR_NOT_READY", "OFF/ON custom PNG pair could not be loaded; will retry in 1 second");
    }

    if (RpMaterialSetTexture == nullptr || RpClumpForAllAtomics == nullptr) {
        logger->Error("[VLS] Native RGB texture variants unavailable: RenderWare material API is missing.");
        return BeginRetry(now, "RENDERWARE_API_MISSING", "RpMaterialSetTexture or RpClumpForAllAtomics is null");
    }

    ApplyContext context;
    context.pair = &g_loadedPair;
    RpClumpForAllAtomics(clump, ApplyToAtomic, &context);

    RwRaster* customOffRaster = RwTextureGetRaster(g_loadedPair.off);
    RwRaster* customOnRaster = RwTextureGetRaster(g_loadedPair.on);
    char detail[2200];
    std::snprintf(
        detail, sizeof(detail),
        "model=%d group=%s clump=%p atomics=%u geometries=%u materials=%u OFF-found=%u ON-found=%u OFF-applied=%u ON-applied=%u dimensionMismatch=%u customOFF=%dx%d customON=%dx%d mismatchSamples=[%s]",
        modelId, mapping->second.c_str(), static_cast<void*>(clump),
        static_cast<unsigned int>(context.atomics),
        static_cast<unsigned int>(context.geometries),
        static_cast<unsigned int>(context.materials),
        static_cast<unsigned int>(context.offFound),
        static_cast<unsigned int>(context.onFound),
        static_cast<unsigned int>(context.offApplied),
        static_cast<unsigned int>(context.onApplied),
        static_cast<unsigned int>(context.dimensionMismatch),
        customOffRaster ? customOffRaster->width : 0,
        customOffRaster ? customOffRaster->height : 0,
        customOnRaster ? customOnRaster->width : 0,
        customOnRaster ? customOnRaster->height : 0,
        context.mismatchSamplesLength > 0 ? context.mismatchSamples : "none"
    );
    logger->Info("[VLS] Native RGB texture apply: %s", detail);

    if (context.offApplied + context.onApplied > 0) {
        g_lastClump = clumpIdentity;
        g_lastModelId = modelId;
        g_lastGroup = mapping->second;
        g_retryCount = 0;
        g_nextRetryAtMs = 0;
        g_lastFailureDetail.clear();
        WriteDiagnostic("APPLIED_SUCCESS", detail);
        return true;
    }

    return BeginRetry(
        now,
        context.offFound + context.onFound == 0 ? "NO_STANDARD_LAMP_MATERIALS" : "MATERIAL_APPLY_FAILED",
        detail
    );
}

void ResetActiveSelection() {
    g_lastClump = 0;
    g_lastModelId = -1;
    g_lastGroup.clear();
    g_nextRetryAtMs = 0;
    g_retryCount = 0;
    g_firstAttemptAtMs = 0;
}

void Shutdown() {
    ReleasePair(g_loadedPair);
    g_modelGroups.clear();
    g_configLoaded = false;
    ResetActiveSelection();
}

} // namespace NativeRgbTextureManager
} // namespace VLS
