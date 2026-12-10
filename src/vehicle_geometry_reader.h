
#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

struct CVehicle;
struct RwFrame;
struct RwRaster;

namespace VLS {

struct GeometryScanStats {
    char failureReason[128] = {};
    uint32_t atomicCount = 0;
    uint32_t geometryCount = 0;

    uint64_t totalVertices = 0;
    uint64_t totalTriangles = 0;

    uint32_t cpuVertexGeometryCount = 0;
    uint32_t nativeGeometryCount = 0;
    uint32_t vertexBufferGeometryCount = 0;
    uint32_t lightingMaterialCount = 0;
    uint32_t missingVertexDataCount = 0;
    uint32_t missingTriangleDataCount = 0;

    // Mesh cache statistics
    uint32_t cachedMeshCount = 0;
    uint64_t cachedVertexCount = 0;
    uint64_t cachedTriangleCount = 0;

    // Skipped mesh statistics
    uint32_t skippedNoCpuVertexCount = 0;
    uint32_t skippedVertexLimitCount = 0;
    uint32_t skippedNoTriangleDataCount = 0;
    uint32_t skippedInvalidVertexCount = 0;
    uint32_t skippedNoValidTriangleCount = 0;

    uint64_t invalidTriangleIndexCount = 0;
};

struct GeometryVertex {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    // Original RenderWare texture coordinates, when CPU UV data is available.
    float u = 0.0f;
    float v = 0.0f;
};

struct GeometryTriangle {
    uint16_t a = 0;
    uint16_t b = 0;
    uint16_t c = 0;
    int16_t materialIndex = -1;
};

struct MeshMaterialInfo {
    int16_t index = -1;
    std::string textureName;
    std::string maskName;
    // Borrowed from the live model material; VLS never modifies or releases it.
    ::RwRaster* raster = nullptr;
};

enum class SurfaceRoleCandidate : uint8_t {
    Unknown,
    BodyChassis,
    FrontGlass,
    RearGlass,
    SideGlass,
    GlassUnresolved,
    Lighting
};

struct SurfacePatch {
    uint32_t atomicIndex = 0;
    int16_t materialIndex = -1;
    std::string frameName;
    std::string textureName;
    std::string maskName;
    SurfaceRoleCandidate role = SurfaceRoleCandidate::Unknown;
    std::vector<uint32_t> triangleIndices;
    GeometryVertex centroid;
    GeometryVertex normal;
    GeometryVertex minBounds;
    GeometryVertex maxBounds;
    float area = 0.0f;
};

enum class DedicatedRgbNodeSide : uint8_t { Front, Rear, Interior };

struct DedicatedRgbNode {
    uint32_t atomicIndex = 0;
    uintptr_t atomicIdentity = 0;
    uintptr_t geometryIdentity = 0;
    uintptr_t frameIdentity = 0;
    DedicatedRgbNodeSide side = DedicatedRgbNodeSide::Front;
    uint8_t groupIndex = 0;
    bool matchedAncestorFrame = false;
    std::string frameName;
};

struct NativeRgbSurfaceRegion {
    // Component-local center/normal are derived once from the copied DFF mesh.
    // Vehicle-space values are refreshed from the animated frame transform.
    GeometryVertex localCenter;
    GeometryVertex localNormal;
    GeometryVertex vehicleCenter;
    GeometryVertex vehicleNormal;
};

struct AtomicMesh {
    uint32_t atomicIndex = 0;
    uint32_t geometryIndex = 0;
    // Numeric identities are validated against the dedicated DFF node; no RW pointer is dereferenced from this cache.
    uintptr_t atomicIdentity = 0;
    uintptr_t frameIdentity = 0;
    // Numeric identity only; the RenderWare geometry is always re-resolved.
    uintptr_t geometryIdentity = 0;
    // Set once during dedicated-node extraction; avoids a per-frame node-list search.
    bool isDedicatedRgb = false;
    DedicatedRgbNodeSide dedicatedRgbSide = DedicatedRgbNodeSide::Front;
    uint8_t dedicatedRgbGroupIndex = 0;
    std::string dedicatedRgbFrameName;

    RwFrame* frame = nullptr;

    // Vertex coordinates transformed into vehicle-local space during Scan().
    // Valid for surface sampling/attachment; original vertices remain unchanged.
    std::vector<GeometryVertex> vertices;
    bool hasTextureCoordinates = false;
    std::vector<GeometryVertex> vehicleSpaceVertices;
    std::vector<GeometryTriangle> triangles;
    // One region index per source triangle; UINT32_MAX means no valid region.
    std::vector<uint32_t> nativeRgbTriangleRegion;
    std::vector<NativeRgbSurfaceRegion> nativeRgbRegions;
    // Cached vehicle-local transform signature and bounds. Static named DFF
    // nodes skip per-frame vertex transforms; animated parent changes still
    // invalidate the signature and refresh the cache.
    bool hasCachedVehicleTransform = false;
    GeometryVertex cachedTransformOrigin;
    GeometryVertex cachedTransformX;
    GeometryVertex cachedTransformY;
    GeometryVertex cachedTransformZ;
    bool nativeRgbBoundsValid = false;
    GeometryVertex nativeRgbBoundsMin;
    GeometryVertex nativeRgbBoundsMax;
    GeometryVertex nativeRgbBoundsCenter;
    std::vector<MeshMaterialInfo> materials;
};

class VehicleGeometryReader {
public:
    // Membaca metadata dan menyimpan mesh CPU kendaraan aktif.
    static bool Scan(
        CVehicle* vehicle,
        int modelId,
        GeometryScanStats& stats,
        bool textureNameMode = false
    );

    // Advances a bounded CPU-mesh copy on the game thread.
    // complete becomes true on success or a fail-closed rejection.
    static bool ScanIncremental(
        CVehicle* vehicle,
        int modelId,
        GeometryScanStats& stats,
        bool& complete,
        bool textureNameMode = false
    );

    // Lightweight lookup for explicitly named rgb_light_front/rear DFF nodes.
    // This does not copy geometry or alter the legacy Native RGB scan.
    static bool ScanDedicatedRgbNodes(CVehicle* vehicle, int modelId);
    // Copies only the explicitly named RGB DFF atomics; never scans unrelated vehicle geometry.
    static bool ScanDedicatedRgbMeshes(CVehicle* vehicle, int modelId, GeometryScanStats& stats);
    static const std::vector<DedicatedRgbNode>& GetDedicatedRgbNodes();
    // Refreshes named RGB mesh transforms from their original DFF frames each render frame.
    // This preserves animated hood/trunk hierarchy without reparenting suffix nodes.
    static bool RefreshDedicatedRgbMeshTransforms(CVehicle* vehicle);

    // Mengakses mesh kendaraan yang terakhir dipindai.
    static const std::vector<AtomicMesh>& GetMeshes();

    // Surface components derived from the scanned vehicle mesh.
    static const std::vector<SurfacePatch>& GetSurfacePatches();

    // Menghapus cache mesh kendaraan.
    static void Clear();
};

} // namespace VLS
