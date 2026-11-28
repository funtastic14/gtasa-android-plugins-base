#include "native_rgb_texture_manager.h"

#include "profile_storage.h"

#include <mod/logger.h>
#include <mod/texture_loader.h>

#include <plugin-sdk/game_sa/entity/Vehicle.h>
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
};

static std::unordered_map<int, std::string> g_modelGroups;
static bool g_configLoaded = false;
static TexturePair g_loadedPair;
static uintptr_t g_lastClump = 0;
static int g_lastModelId = -1;
static std::string g_lastGroup;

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

static void LoadConfigOnce() {
    if (g_configLoaded)
        return;
    g_configLoaded = true;

    std::string config;
    if (!ProfileStorage::LoadNativeRgbVariantConfig(config)) {
        logger->Info(
            "[VLS] Native RGB texture variants: vehicles.ini not found; original lamp atlases remain active."
        );
        return;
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

    logger->Info(
        "[VLS] Native RGB texture variants: loaded %u model mappings.",
        static_cast<unsigned int>(g_modelGroups.size())
    );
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
    if (directory == nullptr)
        return false;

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
        static_cast<size_t>(onLength) >= sizeof(onPath))
        return false;

    next.off = TextureLoader::LoadTextureFromFile(
        offPath, "vehiclelights128", 512
    );
    next.on = TextureLoader::LoadTextureFromFile(
        onPath, "vehiclelightson128", 512
    );
    if (next.off == nullptr || next.on == nullptr) {
        logger->Error(
            "[VLS] Native RGB texture group '%s' is incomplete; both OFF and ON PNG files are required.",
            group.c_str()
        );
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
        logger->Error(
            "[VLS] Native RGB texture group '%s' rejected: OFF/ON dimensions differ or exceed 512x512.",
            group.c_str()
        );
        ReleasePair(next);
        return false;
    }

    ReleasePair(g_loadedPair);
    g_loadedPair = std::move(next);
    logger->Info(
        "[VLS] Native RGB texture group '%s' loaded (%dx%d).",
        group.c_str(), offRaster->width, offRaster->height
    );
    return true;
}

static RpAtomic* ApplyToAtomic(RpAtomic* atomic, void* data) {
    if (atomic == nullptr || data == nullptr)
        return atomic;
    ApplyContext* context = static_cast<ApplyContext*>(data);
    if (context->pair == nullptr)
        return atomic;

    RpGeometry* geometry = atomic->geometry;
    if (geometry == nullptr || geometry->matList.materials == nullptr)
        return atomic;

    const RwInt32 count = std::max<RwInt32>(
        0, std::min<RwInt32>(geometry->matList.numMaterials, 256)
    );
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
    if (vehicle == nullptr || modelId < 0 || vehicle->m_pRwClump == nullptr) {
        ResetActiveSelection();
        return false;
    }

    LoadConfigOnce();
    const auto mapping = g_modelGroups.find(modelId);
    if (mapping == g_modelGroups.end()) {
        ResetActiveSelection();
        return false;
    }

    RpClump* clump = vehicle->m_pRwClump;
    const uintptr_t clumpIdentity = reinterpret_cast<uintptr_t>(clump);
    if (g_lastClump == clumpIdentity &&
        g_lastModelId == modelId &&
        g_lastGroup == mapping->second)
        return true;

    if (!LoadPair(mapping->second)) {
        g_lastClump = clumpIdentity;
        g_lastModelId = modelId;
        g_lastGroup = mapping->second;
        return false;
    }

    if (RpMaterialSetTexture == nullptr || RpClumpForAllAtomics == nullptr) {
        logger->Error("[VLS] Native RGB texture variants unavailable: RenderWare material API is missing.");
        return false;
    }

    ApplyContext context;
    context.pair = &g_loadedPair;
    RpClumpForAllAtomics(clump, ApplyToAtomic, &context);

    g_lastClump = clumpIdentity;
    g_lastModelId = modelId;
    g_lastGroup = mapping->second;

    logger->Info(
        "[VLS] Native RGB texture apply model=%d group=%s OFF=%u ON=%u dimensionMismatch=%u",
        modelId, mapping->second.c_str(),
        static_cast<unsigned int>(context.offApplied),
        static_cast<unsigned int>(context.onApplied),
        static_cast<unsigned int>(context.dimensionMismatch)
    );
    return context.offApplied + context.onApplied > 0;
}

void ResetActiveSelection() {
    g_lastClump = 0;
    g_lastModelId = -1;
    g_lastGroup.clear();
}

void Shutdown() {
    ReleasePair(g_loadedPair);
    g_modelGroups.clear();
    g_configLoaded = false;
    ResetActiveSelection();
}

} // namespace NativeRgbTextureManager
} // namespace VLS
