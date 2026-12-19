
#include "profile_renderer.h"
#include "matrix_animation_engine.h"
#include "led_motion_engine.h"
#include "effect_transition_engine.h"
#include "vehicle_geometry_reader.h"
#include "profile_storage.h"
#include <mod/thirdparty/stb/stb_image.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>
#include <unordered_map>
#include <vector>

#include <plugin-sdk/game_sa/base/Matrix.h>
#include <plugin-sdk/game_sa/base/Timer.h>
#include <plugin-sdk/gta_base/DrawVertices.h>
#include <plugin-sdk/renderware/RwRender.h>
#include <plugin-sdk/renderware/RwRaster.h>

namespace VLS {

namespace {

constexpr uint32_t SEGMENTS = 12;
constexpr float NATIVE_RGB_SURFACE_OFFSET = 0.012f;

class RenderStateGuard {
public:
    explicit RenderStateGuard(
        LedLayerBlendMode blendMode = LedLayerBlendMode::Alpha,
        bool preserveTexture = false
    ) {
        Save(rwRENDERSTATETEXTURERASTER, m_texture, m_hasTexture);
        Save(rwRENDERSTATETEXTUREFILTER, m_textureFilter, m_hasTextureFilter);
        Save(rwRENDERSTATETEXTUREADDRESSU, m_textureAddressU, m_hasTextureAddressU);
        Save(rwRENDERSTATETEXTUREADDRESSV, m_textureAddressV, m_hasTextureAddressV);
        Save(rwRENDERSTATEVERTEXALPHAENABLE, m_vertexAlpha, m_hasVertexAlpha);
        Save(rwRENDERSTATESRCBLEND, m_srcBlend, m_hasSrcBlend);
        Save(rwRENDERSTATEDESTBLEND, m_destBlend, m_hasDestBlend);
        Save(rwRENDERSTATEZTESTENABLE, m_zTest, m_hasZTest);
        Save(rwRENDERSTATEZWRITEENABLE, m_zWrite, m_hasZWrite);
        Save(rwRENDERSTATECULLMODE, m_cullMode, m_hasCullMode);

        if (!preserveTexture)
            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, nullptr);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, Value(1));
        RwRenderStateSet(rwRENDERSTATESRCBLEND, Value(rwBLENDSRCALPHA));
        RwRenderStateSet(
            rwRENDERSTATEDESTBLEND,
            Value(blendMode == LedLayerBlendMode::Additive
                ? rwBLENDONE : rwBLENDINVSRCALPHA)
        );

        // Depth-test prevents LEDs from showing through vehicle body panels.
        // Keep depth writes disabled for transparent LED rendering.
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, Value(1));
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, Value(0));
        RwRenderStateSet(rwRENDERSTATECULLMODE, Value(rwCULLMODECULLNONE));
    }

    ~RenderStateGuard() {
        Restore(rwRENDERSTATETEXTURERASTER, m_texture, m_hasTexture);
        Restore(rwRENDERSTATETEXTUREFILTER, m_textureFilter, m_hasTextureFilter);
        Restore(rwRENDERSTATETEXTUREADDRESSU, m_textureAddressU, m_hasTextureAddressU);
        Restore(rwRENDERSTATETEXTUREADDRESSV, m_textureAddressV, m_hasTextureAddressV);
        Restore(rwRENDERSTATEVERTEXALPHAENABLE, m_vertexAlpha, m_hasVertexAlpha);
        Restore(rwRENDERSTATESRCBLEND, m_srcBlend, m_hasSrcBlend);
        Restore(rwRENDERSTATEDESTBLEND, m_destBlend, m_hasDestBlend);
        Restore(rwRENDERSTATEZTESTENABLE, m_zTest, m_hasZTest);
        Restore(rwRENDERSTATEZWRITEENABLE, m_zWrite, m_hasZWrite);
        Restore(rwRENDERSTATECULLMODE, m_cullMode, m_hasCullMode);
    }

    RenderStateGuard(const RenderStateGuard&) = delete;
    RenderStateGuard& operator=(const RenderStateGuard&) = delete;

private:
    static void* Value(uintptr_t value) {
        return reinterpret_cast<void*>(value);
    }

    static void Save(RwRenderState state, void*& value, bool& valid) {
        valid = RwRenderStateGet(state, &value);
    }

    static void Restore(RwRenderState state, void* value, bool valid) {
        if (valid)
            RwRenderStateSet(state, value);
    }

    void* m_texture = nullptr;
    void* m_textureFilter = nullptr;
    void* m_textureAddressU = nullptr;
    void* m_textureAddressV = nullptr;
    void* m_vertexAlpha = nullptr;
    void* m_srcBlend = nullptr;
    void* m_destBlend = nullptr;
    void* m_zTest = nullptr;
    void* m_zWrite = nullptr;
    void* m_cullMode = nullptr;

    bool m_hasTexture = false;
    bool m_hasTextureFilter = false;
    bool m_hasTextureAddressU = false;
    bool m_hasTextureAddressV = false;
    bool m_hasVertexAlpha = false;
    bool m_hasSrcBlend = false;
    bool m_hasDestBlend = false;
    bool m_hasZTest = false;
    bool m_hasZWrite = false;
    bool m_hasCullMode = false;
};

static uint8_t ClampColor(float value) {
    if (value < 0.0f) value = 0.0f;
    if (value > 255.0f) value = 255.0f;
    return static_cast<uint8_t>(value);
}

static float GetNativeRgbPolarPosition(
    const GeometryVertex& point,
    const NativeRgbSurfaceRegion& region
) {
    const float nx = region.vehicleNormal.x;
    const float ny = region.vehicleNormal.y;
    const float nz = region.vehicleNormal.z;
    const float normalLength = std::sqrt(nx*nx + ny*ny + nz*nz);
    if (normalLength <= 1e-6f)
        return 0.5f;

    // Construct a stable orthonormal basis in this component's own plane.
    // Select the least-parallel reference axis to avoid a near-zero cross product.
    float rx = 1.0f, ry = 0.0f, rz = 0.0f;
    if (std::fabs(ny) < std::fabs(nx) && std::fabs(ny) <= std::fabs(nz)) {
        rx = 0.0f; ry = 1.0f; rz = 0.0f;
    } else if (std::fabs(nz) < std::fabs(nx) && std::fabs(nz) < std::fabs(ny)) {
        rx = 0.0f; ry = 0.0f; rz = 1.0f;
    }
    float ux = ny*rz - nz*ry;
    float uy = nz*rx - nx*rz;
    float uz = nx*ry - ny*rx;
    const float uLength = std::sqrt(ux*ux + uy*uy + uz*uz);
    if (uLength <= 1e-6f)
        return 0.5f;
    ux /= uLength; uy /= uLength; uz /= uLength;
    const float vx = ny*uz - nz*uy;
    const float vy = nz*ux - nx*uz;
    const float vz = nx*uy - ny*ux;

    const float dx = point.x - region.vehicleCenter.x;
    const float dy = point.y - region.vehicleCenter.y;
    const float dz = point.z - region.vehicleCenter.z;
    const float u = dx*ux + dy*uy + dz*uz;
    const float v = dx*vx + dy*vy + dz*vz;
    if (u*u + v*v <= 1e-10f)
        return 0.5f;

    constexpr float PI = 3.14159265358979323846f;
    return (std::atan2(v, u) + PI) / (2.0f * PI);
}

static void HSVtoRGB(
    float hue,
    uint8_t& red,
    uint8_t& green,
    uint8_t& blue
) {
    hue = std::fmod(hue, 360.0f);
    if (hue < 0.0f) hue += 360.0f;

    const float c = 1.0f;
    const float x = c * (
        1.0f - std::fabs(std::fmod(hue / 60.0f, 2.0f) - 1.0f)
    );

    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;

    if (hue < 60.0f) {
        r = c; g = x;
    } else if (hue < 120.0f) {
        r = x; g = c;
    } else if (hue < 180.0f) {
        g = c; b = x;
    } else if (hue < 240.0f) {
        g = x; b = c;
    } else if (hue < 300.0f) {
        r = x; b = c;
    } else {
        r = c; b = x;
    }

    red = ClampColor(r * 255.0f);
    green = ClampColor(g * 255.0f);
    blue = ClampColor(b * 255.0f);
}

static CVector TransformPlacementLocalPoint(const CVector& point, const LedTransform& t) {
    const float k = 0.01745329251994329577f;
    const float rx=(t.rotationX + t.facingPitch)*k;
    const float ry=(t.rotationY + t.facingYaw)*k;
    const float rz=t.rotationZ*k;
    float x=(point.x-t.x) * (t.mirrorHorizontal ? -1.0f : 1.0f);
    float y=point.y-t.y;
    float z=(point.z-t.z) * (t.mirrorVertical ? -1.0f : 1.0f);

    // Cylindrical/parabolic bend across the LED width. Zero curvature
    // preserves the original flat placement exactly.
    const float halfWidth = 0.5f * t.width * t.stretchX;
    if (halfWidth > 0.0001f && std::isfinite(t.curvature)) {
        const float u = std::max(-1.0f, std::min(1.0f, x / halfWidth));
        y += t.curvature * (1.0f - u * u);
    }
    float c=std::cos(rx), s=std::sin(rx), q=y*c-z*s; z=y*s+z*c; y=q;
    c=std::cos(ry); s=std::sin(ry); q=x*c+z*s; z=-x*s+z*c; x=q;
    c=std::cos(rz); s=std::sin(rz); q=x*c-y*s; y=x*s+y*c; x=q;
    return CVector(t.x+x,t.y+y,t.z+z);
}

static CVector TransformPlacementPoint(const CVector& point, const LedTransform& t, CMatrix* matrix) {
    CVector local = TransformPlacementLocalPoint(point, t);
    return matrix->TransformPoint(local);
}

static CVector ClosestPointOnTriangle(
    const CVector& p, const CVector& a, const CVector& b, const CVector& c
) {
    const CVector ab = b - a;
    const CVector ac = c - a;
    const CVector ap = p - a;
    const float d1 = DotProduct(ab, ap);
    const float d2 = DotProduct(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f) return a;

    const CVector bp = p - b;
    const float d3 = DotProduct(ab, bp);
    const float d4 = DotProduct(ac, bp);
    if (d3 >= 0.0f && d4 <= d3) return b;

    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
        const float v = d1 / (d1 - d3);
        return a + ab * v;
    }

    const CVector cp = p - c;
    const float d5 = DotProduct(ab, cp);
    const float d6 = DotProduct(ac, cp);
    if (d6 >= 0.0f && d5 <= d6) return c;

    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
        const float w = d2 / (d2 - d6);
        return a + ac * w;
    }

    const float va = d3 * d6 - d5 * d4;
    if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
        const CVector edge = c - b;
        const float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        return b + edge * w;
    }

    const float denom = 1.0f / (va + vb + vc);
    const float v = vb * denom;
    const float w = vc * denom;
    return a + ab * v + ac * w;
}

static const SurfacePatch* FindWindshieldPatch(
    const CVector& center,
    const std::vector<AtomicMesh>& meshes,
    const std::vector<SurfacePatch>& patches,
    const AtomicMesh*& selectedMesh
) {
    const SurfacePatch* bestPatch = nullptr;
    selectedMesh = nullptr;
    float bestDistance = std::numeric_limits<float>::max();

    for (const SurfacePatch& patch : patches) {
        const bool frontCandidate =
            patch.role == SurfaceRoleCandidate::FrontGlass ||
            (patch.role == SurfaceRoleCandidate::GlassUnresolved &&
             patch.centroid.y > 0.25f &&
             std::fabs(patch.normal.y) >= std::fabs(patch.normal.x) &&
             std::fabs(patch.normal.y) >= std::fabs(patch.normal.z));
        if (!frontCandidate || patch.triangleIndices.empty())
            continue;

        const auto meshIt = std::find_if(
            meshes.begin(), meshes.end(),
            [&patch](const AtomicMesh& mesh) {
                return mesh.atomicIndex == patch.atomicIndex;
            }
        );
        if (meshIt == meshes.end() ||
            meshIt->vehicleSpaceVertices.empty())
            continue;

        float nearest = std::numeric_limits<float>::max();
        for (uint32_t triIndex : patch.triangleIndices) {
            if (triIndex >= meshIt->triangles.size()) continue;
            const GeometryTriangle& tri = meshIt->triangles[triIndex];
            if (tri.a >= meshIt->vehicleSpaceVertices.size() ||
                tri.b >= meshIt->vehicleSpaceVertices.size() ||
                tri.c >= meshIt->vehicleSpaceVertices.size()) continue;

            const GeometryVertex& av = meshIt->vehicleSpaceVertices[tri.a];
            const GeometryVertex& bv = meshIt->vehicleSpaceVertices[tri.b];
            const GeometryVertex& cv = meshIt->vehicleSpaceVertices[tri.c];
            const CVector a(av.x,av.y,av.z), b(bv.x,bv.y,bv.z), c(cv.x,cv.y,cv.z);
            const CVector q = ClosestPointOnTriangle(center,a,b,c);
            const CVector delta = center-q;
            const float distance = DotProduct(delta,delta);
            if (distance < nearest) nearest = distance;
        }

        if (nearest < bestDistance) {
            bestDistance = nearest;
            bestPatch = &patch;
            selectedMesh = &(*meshIt);
        }
    }

    // Choose the closest front-glass component even when the editor's initial
    // XYZ position is still at the vehicle origin. The LED is then projected
    // onto that real surface instead of being rejected or rendered floating.
    return bestPatch;
}

static bool ProjectToSurfacePatch(
    const CVector& point,
    const SurfacePatch& patch,
    const AtomicMesh& mesh,
    CVector& projected
) {
    float bestDistance = std::numeric_limits<float>::max();
    bool found = false;

    for (uint32_t triIndex : patch.triangleIndices) {
        if (triIndex >= mesh.triangles.size()) continue;
        const GeometryTriangle& tri = mesh.triangles[triIndex];
        if (tri.a >= mesh.vehicleSpaceVertices.size() ||
            tri.b >= mesh.vehicleSpaceVertices.size() ||
            tri.c >= mesh.vehicleSpaceVertices.size()) continue;

        const GeometryVertex& av = mesh.vehicleSpaceVertices[tri.a];
        const GeometryVertex& bv = mesh.vehicleSpaceVertices[tri.b];
        const GeometryVertex& cv = mesh.vehicleSpaceVertices[tri.c];
        const CVector a(av.x,av.y,av.z), b(bv.x,bv.y,bv.z), c(cv.x,cv.y,cv.z);
        const CVector q = ClosestPointOnTriangle(point,a,b,c);
        const CVector delta = point-q;
        const float distance = DotProduct(delta,delta);
        if (distance < bestDistance) {
            bestDistance = distance;
            projected = q;
            found = true;
        }
    }

    if (!found)
        return false;

    CVector normal(patch.normal.x,patch.normal.y,patch.normal.z);
    const float length = std::sqrt(DotProduct(normal,normal));
    if (length > 1e-5f) {
        normal *= (0.012f / length);
        projected += normal;
    }
    return true;
}

static void SetVertex(
    RwIm3DVertex& vertex,
    const CVector& position,
    uint8_t red,
    uint8_t green,
    uint8_t blue,
    uint8_t alpha = 255
) {
    vertex.x = position.x;
    vertex.y = position.y;
    vertex.z = position.z;

    vertex.normal.x = 0.0f;
    vertex.normal.y = -1.0f;
    vertex.normal.z = 0.0f;

    vertex.r = red;
    vertex.g = green;
    vertex.b = blue;
    vertex.a = alpha;

    vertex.u = 0.0f;
    vertex.v = 0.0f;
}


// Build a compact polygon mesh for one LED element. The placement/panel
// rectangle is unchanged; only the geometry inside each cell is shaped.
static void BuildElementGeometry(
    LedElementShape shape,
    float centerX,
    float centerZ,
    float halfWidth,
    float halfHeight,
    float y,
    CVector outVertices[32],
    RwImVertexIndex outIndices[96],
    uint32_t& vertexCount,
    uint32_t& indexCount
) {
    static const float unitX[16] = {
        1.0f, 0.92388f, 0.707107f, 0.382683f,
        0.0f, -0.382683f, -0.707107f, -0.92388f,
        -1.0f, -0.92388f, -0.707107f, -0.382683f,
        0.0f, 0.382683f, 0.707107f, 0.92388f
    };
    static const float unitZ[16] = {
        0.0f, 0.382683f, 0.707107f, 0.92388f,
        1.0f, 0.92388f, 0.707107f, 0.382683f,
        0.0f, -0.382683f, -0.707107f, -0.92388f,
        -1.0f, -0.92388f, -0.707107f, -0.382683f
    };
    vertexCount = 0;
    indexCount = 0;
    auto add = [&](float x, float z) {
        outVertices[vertexCount++] = CVector(centerX + x * halfWidth, y,
                                             centerZ + z * halfHeight);
    };
    auto triangle = [&](uint32_t a, uint32_t b, uint32_t c) {
        outIndices[indexCount++] = static_cast<RwImVertexIndex>(a);
        outIndices[indexCount++] = static_cast<RwImVertexIndex>(b);
        outIndices[indexCount++] = static_cast<RwImVertexIndex>(c);
    };
    if (shape == LedElementShape::Square) {
        add(-1.0f, -1.0f); add(1.0f, -1.0f);
        add(1.0f, 1.0f); add(-1.0f, 1.0f);
        triangle(0, 1, 2); triangle(0, 2, 3);
        return;
    }
    if (shape == LedElementShape::Diamond ||
        shape == LedElementShape::Triangle ||
        shape == LedElementShape::Hexagon ||
        shape == LedElementShape::Octagon) {
        uint32_t count = 4;
        static const uint8_t diamond[4] = {0, 4, 8, 12};
        static const uint8_t trianglePoints[3] = {0, 5, 11};
        static const uint8_t hexagon[6] = {0, 3, 5, 8, 11, 13};
        static const uint8_t octagon[8] = {0, 2, 4, 6, 8, 10, 12, 14};
        const uint8_t* points = diamond;
        if (shape == LedElementShape::Triangle) { count = 3; points = trianglePoints; }
        else if (shape == LedElementShape::Hexagon) { count = 6; points = hexagon; }
        else if (shape == LedElementShape::Octagon) { count = 8; points = octagon; }
        add(0.0f, 0.0f);
        for (uint32_t i = 0; i < count; ++i)
            add(unitX[points[i]], unitZ[points[i]]);
        for (uint32_t i = 0; i < count; ++i)
            triangle(0, i + 1, ((i + 1) % count) + 1);
        return;
    }
    if (shape == LedElementShape::CircleOutline) {
        // Eight segments keep round pixels readable while halving the vertex
        // budget. Dense 64x64 matrices can then remain inside RenderWare's
        // 16-bit index range instead of losing the complete effect.
        constexpr uint32_t segments = 8;
        for (uint32_t i = 0; i < segments; ++i) {
            const uint32_t source = i * 2u;
            add(unitX[source], unitZ[source]);
        }
        for (uint32_t i = 0; i < segments; ++i) {
            const uint32_t source = i * 2u;
            add(unitX[source] * 0.68f, unitZ[source] * 0.68f);
        }
        for (uint32_t i = 0; i < segments; ++i) {
            const uint32_t next = (i + 1u) % segments;
            triangle(i, next, segments + next);
            triangle(i, segments + next, segments + i);
        }
        return;
    }
    // Eight-sided filled disc: sufficient at LED-cell scale and bounded.
    add(0.0f, 0.0f);
    for (uint32_t i = 0; i < 8; ++i) {
        const uint32_t source = i * 2u;
        add(unitX[source], unitZ[source]);
    }
    for (uint32_t i = 0; i < 8; ++i)
        triangle(0, i + 1u, ((i + 1u) % 8u) + 1u);
}

static void AppendLightGeometry(
    std::vector<RwIm3DVertex>& vertices,
    std::vector<RwImVertexIndex>& indices,
    LedElementShape shape,
    float centerX, float centerZ, float halfWidth, float halfHeight, float y,
    const LedTransform& transform, CMatrix* matrix,
    uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha
) {
    if (alpha == 0 || halfWidth <= 0.0f || halfHeight <= 0.0f ||
        vertices.size() + 32u > 65536u)
        return;
    CVector local[32];
    RwImVertexIndex localIndices[96];
    uint32_t vertexCount = 0, indexCount = 0;
    BuildElementGeometry(shape, centerX, centerZ, halfWidth, halfHeight, y,
        local, localIndices, vertexCount, indexCount);
    const uint32_t base = static_cast<uint32_t>(vertices.size());
    for (uint32_t i = 0; i < vertexCount; ++i) {
        RwIm3DVertex vertex;
        SetVertex(vertex, TransformPlacementPoint(local[i], transform, matrix),
            red, green, blue, alpha);
        vertices.push_back(vertex);
    }
    for (uint32_t i = 0; i < indexCount; ++i)
        indices.push_back(static_cast<RwImVertexIndex>(base + localIndices[i]));
}

static MotionPlaybackMode GetPlacementMotionPlayback(const LedPlacement& placement) {
    switch (placement.animationMode) {
    case 1: return MotionPlaybackMode::Automatic;
    case 2: return MotionPlaybackMode::Random;
    case 3: return MotionPlaybackMode::Sequential;
    default: return MotionPlaybackMode::Manual;
    }
}

static bool DrawEffectGeometry(
    std::vector<RwIm3DVertex>& vertices,
    std::vector<RwImVertexIndex>& indices,
    LedLayerBlendMode blendMode
) {
    if (vertices.empty() || indices.empty())
        return false;
    RenderStateGuard stateGuard(blendMode);
    const RwUInt32 flags = rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA;
    if (RwIm3DTransform(vertices.data(),
            static_cast<RwUInt32>(vertices.size()), nullptr, flags) == nullptr)
        return false;
    const bool rendered = RwIm3DRenderIndexedPrimitive(
        rwPRIMTYPETRILIST, indices.data(),
        static_cast<RwUInt32>(indices.size()));
    RwIm3DEnd();
    return rendered;
}


struct EyeUvRect {
    float left = 0.0f;
    float right = 0.5f;
    float top = 0.0f;
    float bottom = 1.0f;
    bool valid = false;
};

struct EyeGpuTexturePair {
    std::string name;
    RwRaster* iris = nullptr;
    RwRaster* pupil = nullptr;
    RwRaster* eyebrows = nullptr;
    uint16_t width = 0;
    uint16_t height = 0;
    uint16_t eyebrowWidth = 0;
    uint16_t eyebrowHeight = 0;
    EyeUvRect eyebrowUv[2];
};

static EyeGpuTexturePair g_eyeGpuPairs[2];
static uint32_t g_nextEyeGpuPair = 0;

static void DestroyEyeGpuPair(EyeGpuTexturePair& pair) {
    if (pair.iris != nullptr) RwRasterDestroy(pair.iris);
    if (pair.pupil != nullptr) RwRasterDestroy(pair.pupil);
    if (pair.eyebrows != nullptr) RwRasterDestroy(pair.eyebrows);
    pair = EyeGpuTexturePair();
}

static RwRaster* CreateEyeRaster(
    const std::string& encoded,
    int& imageWidth,
    int& imageHeight
) {
    imageWidth = imageHeight = 0;
    if (encoded.empty() || encoded.size() > static_cast<size_t>(0x7fffffff))
        return nullptr;
    const stbi_uc* bytes = reinterpret_cast<const stbi_uc*>(encoded.data());
    const int byteCount = static_cast<int>(encoded.size());
    if (!stbi_info_from_memory(bytes, byteCount, &imageWidth, &imageHeight, nullptr) ||
        imageWidth <= 0 || imageHeight <= 0 ||
        imageWidth > 1024 || imageHeight > 1024)
        return nullptr;
    stbi_uc* pixels = stbi_load_from_memory(
        bytes, byteCount, &imageWidth, &imageHeight, nullptr, STBI_rgb_alpha);
    if (pixels == nullptr)
        return nullptr;

    RwRaster* raster = RwRasterCreate(
        imageWidth, imageHeight, 32,
        rwRASTERTYPETEXTURE | rwRASTERFORMAT8888);
    if (raster == nullptr) {
        stbi_image_free(pixels);
        return nullptr;
    }
    RwUInt8* destination = RwRasterLock(raster, 0, rwRASTERLOCKWRITE);
    if (destination == nullptr) {
        RwRasterDestroy(raster);
        stbi_image_free(pixels);
        return nullptr;
    }
    const size_t sourceStride = static_cast<size_t>(imageWidth) * 4u;
    const size_t destinationStride = static_cast<size_t>(
        std::max<RwInt32>(raster->stride, imageWidth * 4));
    for (int y = 0; y < imageHeight; ++y) {
        std::memcpy(destination + static_cast<size_t>(y) * destinationStride,
            pixels + static_cast<size_t>(y) * sourceStride, sourceStride);
    }
    RwRasterUnlock(raster);
    stbi_image_free(pixels);
    return raster;
}

static bool ComputeEyeBrowUvRects(
    const std::string& encoded,
    EyeUvRect (&rects)[2],
    uint16_t& imageWidth,
    uint16_t& imageHeight
) {
    imageWidth = imageHeight = 0;
    if (encoded.empty() || encoded.size() > static_cast<size_t>(0x7fffffff))
        return false;
    int width = 0, height = 0;
    const stbi_uc* bytes = reinterpret_cast<const stbi_uc*>(encoded.data());
    const int byteCount = static_cast<int>(encoded.size());
    if (!stbi_info_from_memory(bytes, byteCount, &width, &height, nullptr) ||
        width < 2 || height < 2 || width > 1024 || height > 1024 ||
        (width % 2) != 0)
        return false;
    stbi_uc* pixels = stbi_load_from_memory(
        bytes, byteCount, &width, &height, nullptr, STBI_rgb_alpha);
    if (pixels == nullptr)
        return false;

    const int halfWidth = width / 2;
    bool anyVisible = false;
    for (int eye = 0; eye < 2; ++eye) {
        const int halfStart = eye * halfWidth;
        int minX = halfStart + halfWidth, maxX = halfStart - 1;
        int minY = height, maxY = -1;
        for (int y = 0; y < height; ++y) {
            for (int x = halfStart; x < halfStart + halfWidth; ++x) {
                const size_t alphaIndex =
                    (static_cast<size_t>(y) * width + x) * 4u + 3u;
                if (pixels[alphaIndex] <= 8u)
                    continue;
                minX = std::min(minX, x);
                maxX = std::max(maxX, x);
                minY = std::min(minY, y);
                maxY = std::max(maxY, y);
            }
        }
        if (maxX < minX || maxY < minY) {
            rects[eye].valid = false;
            continue;
        }

        anyVisible = true;
        const int padX = std::max(1, (maxX - minX + 1) / 40);
        const int padY = std::max(1, (maxY - minY + 1) / 30);
        minX = std::max(halfStart, minX - padX);
        maxX = std::min(halfStart + halfWidth - 1, maxX + padX);
        minY = std::max(0, minY - padY);
        maxY = std::min(height - 1, maxY + padY);
        rects[eye].left = static_cast<float>(minX) / width;
        rects[eye].right = static_cast<float>(maxX + 1) / width;
        rects[eye].top = static_cast<float>(minY) / height;
        rects[eye].bottom = static_cast<float>(maxY + 1) / height;
        rects[eye].valid = true;
    }

    imageWidth = static_cast<uint16_t>(width);
    imageHeight = static_cast<uint16_t>(height);
    stbi_image_free(pixels);
    return anyVisible;
}

static EyeGpuTexturePair* GetEyeGpuPair(const std::string& pairName) {
    if (pairName.empty())
        return nullptr;
    for (EyeGpuTexturePair& pair : g_eyeGpuPairs) {
        if (pair.name == pairName && pair.iris != nullptr && pair.pupil != nullptr)
            return &pair;
    }

    if (pairName.size() < 5 || pairName.compare(0, 4, "pair") != 0)
        return nullptr;
    char* end = nullptr;
    const unsigned long parsed = std::strtoul(pairName.c_str() + 4, &end, 10);
    if (end == pairName.c_str() + 4 || *end != '\0' || parsed < 1 || parsed > 32)
        return nullptr;

    std::string irisPng;
    std::string pupilPng;
    if (!ProfileStorage::LoadEyePairPng(static_cast<uint8_t>(parsed), false, irisPng) ||
        !ProfileStorage::LoadEyePairPng(static_cast<uint8_t>(parsed), true, pupilPng))
        return nullptr;

    int irisWidth = 0, irisHeight = 0, pupilWidth = 0, pupilHeight = 0;
    RwRaster* irisRaster = CreateEyeRaster(irisPng, irisWidth, irisHeight);
    if (irisRaster == nullptr)
        return nullptr;
    RwRaster* pupilRaster = CreateEyeRaster(pupilPng, pupilWidth, pupilHeight);
    if (pupilRaster == nullptr || pupilWidth != irisWidth || pupilHeight != irisHeight) {
        RwRasterDestroy(irisRaster);
        if (pupilRaster != nullptr) RwRasterDestroy(pupilRaster);
        return nullptr;
    }

    EyeGpuTexturePair& slot = g_eyeGpuPairs[g_nextEyeGpuPair++ % 2u];
    DestroyEyeGpuPair(slot);
    slot.name = pairName;
    slot.iris = irisRaster;
    slot.pupil = pupilRaster;
    std::string eyebrowPng;
    if (ProfileStorage::LoadEyeBrowsPng(eyebrowPng)) {
        int eyebrowWidth = 0, eyebrowHeight = 0;
        slot.eyebrows = CreateEyeRaster(eyebrowPng, eyebrowWidth, eyebrowHeight);
        if (slot.eyebrows != nullptr &&
            (eyebrowWidth < 2 || eyebrowHeight < 2 || (eyebrowWidth % 2) != 0 ||
             !ComputeEyeBrowUvRects(
                 eyebrowPng, slot.eyebrowUv,
                 slot.eyebrowWidth, slot.eyebrowHeight))) {
            RwRasterDestroy(slot.eyebrows);
            slot.eyebrows = nullptr;
            slot.eyebrowWidth = slot.eyebrowHeight = 0;
        }
    }
    slot.width = static_cast<uint16_t>(irisWidth);
    slot.height = static_cast<uint16_t>(irisHeight);
    return &slot;
}

static float EyeBlinkEnvelope(float elapsed, float duration) {
    const float p = std::max(0.0f, std::min(1.0f, elapsed / duration));
    const float triangle = 1.0f - std::fabs(2.0f * p - 1.0f);
    return triangle * triangle * (3.0f - 2.0f * triangle);
}

static bool DrawEyeTextureQuad(
    RwRaster* raster,
    const LedTransform& transform,
    CMatrix* vehicleMatrix,
    float centerX,
    float centerZ,
    float halfWidth,
    float halfHeight,
    float silhouetteCenterX,
    float silhouetteCenterZ,
    float silhouetteHalfWidth,
    float silhouetteHalfHeight,
    uint8_t tintRed,
    uint8_t tintGreen,
    uint8_t tintBlue,
    uint8_t alpha,
    LedLayerBlendMode blendMode,
    EyeShape eyeShape,
    float textureRotationRadians = 0.0f
) {
    if (raster == nullptr || vehicleMatrix == nullptr ||
        halfWidth <= 0.0001f || halfHeight <= 0.0001f || alpha == 0u)
        return false;

    // The high-resolution PNG is still mapped over its complete canvas, but
    // the GPU mesh is alpha-masked to the same silhouette used by the
    // procedural eye. This prevents iris/pupil artwork escaping sleepy and
    // half-circle apertures without shrinking or distorting the source PNG.
    constexpr uint32_t GRID = 64u;
    constexpr uint32_t SIDE = GRID + 1u;
    static std::vector<RwIm3DVertex> vertices;
    static std::vector<RwImVertexIndex> indices;
    vertices.resize(SIDE * SIDE);
    indices.clear();
    indices.reserve(GRID * GRID * 6u);

    const float y = transform.y + 0.004f;
    for (uint32_t row = 0; row <= GRID; ++row) {
        const float v = static_cast<float>(row) / GRID;
        for (uint32_t column = 0; column <= GRID; ++column) {
            const float u = static_cast<float>(column) / GRID;
            const float localX = centerX - halfWidth + 2.0f * halfWidth * u;
            const float localZ = centerZ + halfHeight - 2.0f * halfHeight * v;
            const float dx = (localX - silhouetteCenterX) /
                std::max(0.0001f, silhouetteHalfWidth);
            // Matrix rows increase downward. Match the procedural eye's positive-down Y axis.
            const float dy = (silhouetteCenterZ - localZ) /
                std::max(0.0001f, silhouetteHalfHeight);
            const float absX = std::fabs(dx);
            const float radialMargin = 1.0f - std::sqrt(dx * dx + dy * dy);
            float shapeMargin = radialMargin;
            switch (eyeShape) {
            case EyeShape::Sleepy:
                shapeMargin = std::min(radialMargin,
                    dy - (-0.18f + 0.30f * absX));
                break;
            case EyeShape::HalfCircle:
                shapeMargin = std::min(radialMargin, dy + 0.02f);
                break;
            case EyeShape::Angry:
                shapeMargin = std::min(radialMargin,
                    std::min(dy - (-0.88f + 0.48f * absX),
                             (0.98f - 0.12f * absX) - dy));
                break;
            case EyeShape::Original:
                shapeMargin = std::min(radialMargin,
                    (1.04f - 0.12f * absX) - std::fabs(dy));
                break;
            case EyeShape::Round:
            default:
                break;
            }
            // Keep every sample outside the actual eye aperture fully
            // transparent. The previous 0.5 + margin formula left a halo
            // outside the contour and could make the surrounding PNG canvas
            // appear beyond the eyeball. Feather only from the inside.
            const float edge = shapeMargin > 0.0f
                ? std::max(0.72f, std::min(1.0f, 0.72f + shapeMargin * 8.0f))
                : 0.0f;
            const uint8_t vertexAlpha = ClampColor(alpha * edge);
            const uint32_t index = row * SIDE + column;
            SetVertex(vertices[index],
                TransformPlacementPoint(
                    CVector(localX, y, localZ),
                    transform, vehicleMatrix),
                tintRed, tintGreen, tintBlue, vertexAlpha);
            if (std::fabs(textureRotationRadians) > 0.0001f) {
                const float du = u - 0.5f;
                const float dv = v - 0.5f;
                const float c = std::cos(textureRotationRadians);
                const float sn = std::sin(textureRotationRadians);
                vertices[index].u = 0.5f + c * du - sn * dv;
                vertices[index].v = 0.5f + sn * du + c * dv;
            } else {
                vertices[index].u = u;
                vertices[index].v = v;
            }
        }
    }
    for (uint32_t row = 0; row < GRID; ++row) {
        for (uint32_t column = 0; column < GRID; ++column) {
            const RwImVertexIndex a = static_cast<RwImVertexIndex>(row * SIDE + column);
            const RwImVertexIndex b = static_cast<RwImVertexIndex>(a + 1u);
            const RwImVertexIndex d = static_cast<RwImVertexIndex>((row + 1u) * SIDE + column);
            const RwImVertexIndex c = static_cast<RwImVertexIndex>(d + 1u);
            indices.push_back(a); indices.push_back(b); indices.push_back(c);
            indices.push_back(a); indices.push_back(c); indices.push_back(d);
        }
    }

    RenderStateGuard stateGuard(blendMode, true);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, raster);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER,
        reinterpret_cast<void*>(rwFILTERLINEAR));
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESSU,
        reinterpret_cast<void*>(rwTEXTUREADDRESSCLAMP));
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESSV,
        reinterpret_cast<void*>(rwTEXTUREADDRESSCLAMP));
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, reinterpret_cast<void*>(1));
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, reinterpret_cast<void*>(1));
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, reinterpret_cast<void*>(0));
    RwRenderStateSet(rwRENDERSTATECULLMODE, reinterpret_cast<void*>(rwCULLMODECULLNONE));

    if (RwIm3DTransform(vertices.data(),
            static_cast<RwUInt32>(vertices.size()), nullptr,
            rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA | rwIM3D_VERTEXUV) == nullptr)
        return false;
    const bool rendered = RwIm3DRenderIndexedPrimitive(
        rwPRIMTYPETRILIST, indices.data(),
        static_cast<RwUInt32>(indices.size()));
    RwIm3DEnd();
    return rendered;
}

static float ProceduralEyeShapeMargin(
    EyeShape shape, float dx, float dy
) {
    const float absX = std::fabs(dx);
    const float radial = 1.0f - std::sqrt(dx * dx + dy * dy);
    switch (shape) {
    case EyeShape::Sleepy:
        return std::min(radial, dy - (-0.18f + 0.30f * absX));
    case EyeShape::HalfCircle:
        return std::min(radial, dy + 0.02f);
    case EyeShape::Angry:
        return std::min(radial, std::min(
            dy - (-0.88f + 0.48f * absX),
            (0.98f - 0.12f * absX) - dy));
    case EyeShape::Original:
        return std::min(radial, (1.04f - 0.12f * absX) - std::fabs(dy));
    case EyeShape::Round:
    default:
        return radial;
    }
}

// Engine-generated upper/lower eyelids. No eyelid PNG or CPU image buffer is
// required: two curved masks advance from the eye edges and meet at closure.
static bool DrawProceduralEyelids(
    const LedTransform& transform,
    CMatrix* vehicleMatrix,
    float centerX,
    float centerZ,
    float halfWidth,
    float halfHeight,
    EyeShape eyeShape,
    float closeAmount,
    uint8_t red,
    uint8_t green,
    uint8_t blue,
    LedLayerBlendMode blendMode
) {
    const float close = TransitionEngine::Clamp01(closeAmount);
    if (vehicleMatrix == nullptr || close <= 0.015f ||
        halfWidth <= 0.0001f || halfHeight <= 0.0001f)
        return false;

    constexpr uint32_t GRID_X = 40u;
    constexpr uint32_t GRID_Y = 24u;
    static std::vector<RwIm3DVertex> vertices;
    static std::vector<RwImVertexIndex> indices;
    vertices.clear();
    indices.clear();
    if (vertices.capacity() < GRID_X * GRID_Y * 4u)
        vertices.reserve(GRID_X * GRID_Y * 4u);
    if (indices.capacity() < GRID_X * GRID_Y * 6u)
        indices.reserve(GRID_X * GRID_Y * 6u);

    const float y = transform.y + 0.007f;
    // Eyelid pixels must be fully opaque; partial alpha lets the iris texture
    // bleed through and tints even a configured black closed-eye color.
    constexpr uint8_t lidAlpha = 255u;
    const auto appendCell = [&](float x0, float z0, float x1, float z1) {
        const uint32_t base = static_cast<uint32_t>(vertices.size());
        const float px[4] = {x0, x1, x1, x0};
        const float pz[4] = {z0, z0, z1, z1};
        for (uint32_t k = 0; k < 4u; ++k) {
            const float dx = (px[k] - centerX) / halfWidth;
            const float dy = (centerZ - pz[k]) / halfHeight;
            const float margin = ProceduralEyeShapeMargin(eyeShape, dx, dy);
            // Fully closed eyelids must be opaque. Partial edge alpha
            // lets the underlying pale-blue iris bleed through the lid.
            const uint8_t a = lidAlpha;
            SetVertex(vertices.emplace_back(),
                TransformPlacementPoint(CVector(px[k], y, pz[k]), transform, vehicleMatrix),
                red, green, blue, a);
        }
        indices.push_back(static_cast<RwImVertexIndex>(base));
        indices.push_back(static_cast<RwImVertexIndex>(base + 1u));
        indices.push_back(static_cast<RwImVertexIndex>(base + 2u));
        indices.push_back(static_cast<RwImVertexIndex>(base));
        indices.push_back(static_cast<RwImVertexIndex>(base + 2u));
        indices.push_back(static_cast<RwImVertexIndex>(base + 3u));
    };

    for (uint32_t row = 0; row < GRID_Y; ++row) {
        const float v0 = static_cast<float>(row) / GRID_Y;
        const float v1 = static_cast<float>(row + 1u) / GRID_Y;
        const float zTop = centerZ + halfHeight - 2.0f * halfHeight * v0;
        const float zBottom = centerZ + halfHeight - 2.0f * halfHeight * v1;
        const float midV = (v0 + v1) * 0.5f;
        for (uint32_t column = 0; column < GRID_X; ++column) {
            const float u0 = static_cast<float>(column) / GRID_X;
            const float u1 = static_cast<float>(column + 1u) / GRID_X;
            const float xLeft = centerX - halfWidth + 2.0f * halfWidth * u0;
            const float xRight = centerX - halfWidth + 2.0f * halfWidth * u1;
            const float dx = ((u0 + u1) * 0.5f - 0.5f) * 2.0f;
            const float dy = (midV - 0.5f) * 2.0f;
            if (ProceduralEyeShapeMargin(eyeShape, dx, dy) <= 0.0f)
                continue;
            const float absX = std::fabs(dx);
            const float upperEdge = -1.0f + close * 1.04f + 0.10f * absX;
            const float lowerEdge =  1.0f - close * 1.04f - 0.10f * absX;
            if (dy <= upperEdge || dy >= lowerEdge)
                appendCell(xLeft, zTop, xRight, zBottom);
        }
    }

    if (vertices.empty() || indices.empty())
        return false;
    RenderStateGuard stateGuard(blendMode);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, nullptr);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, reinterpret_cast<void*>(1));
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, reinterpret_cast<void*>(1));
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, reinterpret_cast<void*>(0));
    RwRenderStateSet(rwRENDERSTATECULLMODE, reinterpret_cast<void*>(rwCULLMODECULLNONE));
    if (RwIm3DTransform(vertices.data(), static_cast<RwUInt32>(vertices.size()),
            nullptr, rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA) == nullptr)
        return false;
    const bool rendered = RwIm3DRenderIndexedPrimitive(
        rwPRIMTYPETRILIST, indices.data(), static_cast<RwUInt32>(indices.size()));
    RwIm3DEnd();
    return rendered;
}

static bool DrawEyeBrowTexture(
    RwRaster* raster,
    const LedTransform& transform,
    CMatrix* vehicleMatrix,
    float centerX,
    float centerZ,
    float halfWidth,
    float halfHeight,
    float rotationRadians,
    float uvLeft,
    float uvRight,
    float uvTop,
    float uvBottom,
    uint8_t alpha,
    LedLayerBlendMode blendMode
) {
    if (raster == nullptr || vehicleMatrix == nullptr || alpha == 0u ||
        halfWidth <= 0.0001f || halfHeight <= 0.0001f)
        return false;
    const float cs = std::cos(rotationRadians);
    const float sn = std::sin(rotationRadians);
    const float dx[4] = {-halfWidth, halfWidth, halfWidth, -halfWidth};
    const float dz[4] = { halfHeight, halfHeight, -halfHeight, -halfHeight};
    const float u[4] = {uvLeft, uvRight, uvRight, uvLeft};
    const float v[4] = {uvTop, uvTop, uvBottom, uvBottom};
    RwIm3DVertex vertices[4];
    const float y = transform.y + 0.006f;
    for (uint32_t i = 0; i < 4u; ++i) {
        const float x = centerX + dx[i] * cs + dz[i] * sn;
        const float z = centerZ - dx[i] * sn + dz[i] * cs;
        SetVertex(vertices[i],
            TransformPlacementPoint(CVector(x, y, z), transform, vehicleMatrix),
            255, 255, 255, alpha);
        vertices[i].u = u[i];
        vertices[i].v = v[i];
    }
    RwImVertexIndex indices[6] = {0, 1, 2, 0, 2, 3};
    RenderStateGuard stateGuard(blendMode, true);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, raster);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, reinterpret_cast<void*>(rwFILTERLINEAR));
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESSU, reinterpret_cast<void*>(rwTEXTUREADDRESSCLAMP));
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESSV, reinterpret_cast<void*>(rwTEXTUREADDRESSCLAMP));
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, reinterpret_cast<void*>(1));
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, reinterpret_cast<void*>(1));
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, reinterpret_cast<void*>(0));
    RwRenderStateSet(rwRENDERSTATECULLMODE, reinterpret_cast<void*>(rwCULLMODECULLNONE));
    if (RwIm3DTransform(vertices, 4u, nullptr,
            rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA | rwIM3D_VERTEXUV) == nullptr)
        return false;
    const bool rendered = RwIm3DRenderIndexedPrimitive(
        rwPRIMTYPETRILIST, indices, 6u);
    RwIm3DEnd();
    return rendered;
}

static bool RenderHighResolutionEyeOverlay(
    CVehicle* vehicle,
    const LedPlacement& placement,
    const LedEffectConfig& effect,
    uint32_t timeMs,
    const EyeOverlayState& state,
    EyeGpuTexturePair& textures,
    float alphaCoverage,
    EffectTransitionMode transitionMode,
    EffectTransitionDirection transitionDirection,
    float transitionProgress,
    bool incomingTransition,
    uint32_t transitionSeed
) {
    if (vehicle == nullptr || textures.iris == nullptr || textures.pupil == nullptr)
        return false;
    CMatrix* matrix = vehicle->GetMatrix();
    if (matrix == nullptr)
        return false;

    const LedTransform& t = placement.transform;
    const float width = t.width * t.stretchX;
    const float height = t.height * t.stretchY;
    const float eyeHalfWidth = width * 0.22f;
    const float eyeHalfHeight = height * 0.43f;
    const float eyeCenterZ = t.z;
    const float irisMoveX = state.gazeX * eyeHalfWidth * 0.68f * 0.34f;
    const float irisMoveZ = state.gazeY * eyeHalfHeight * 0.68f * 0.34f;
    const float pupilMoveX = state.gazeX * eyeHalfWidth * 0.34f;
    const float pupilMoveZ = state.gazeY * eyeHalfHeight * 0.34f;

    bool rendered = false;
    for (uint32_t eye = 0; eye < 2; ++eye) {
        float blink = state.blinkAmount;
        if (state.motion == EyeMotion::Wink) {
            const float winkPhase = std::fmod(
                static_cast<float>(timeMs) * std::max(0.05f, effect.speed), 840.0f);
            const bool thisEyeCloses = (eye == 0u && winkPhase < 420.0f) ||
                (eye == 1u && winkPhase >= 420.0f);
            if (thisEyeCloses) {
                const float phase = eye == 0u ? winkPhase : winkPhase - 420.0f;
                blink = std::max(blink, EyeBlinkEnvelope(phase, 420.0f));
            }
        }
        // Drive the high-resolution PNGs from the same per-eye blink
        // envelope as the procedural eyelids. Let the artwork close fully;
        // a minimum 3.5% slit previously left visible iris/pupil pixels.
        const float blinkScale = TransitionEngine::Clamp01(1.0f - blink);
        const float centerX = t.x + (eye == 0u ? -width * 0.25f : width * 0.25f);
        if (blinkScale <= 0.015f) {
            rendered |= DrawProceduralEyelids(
                t, matrix, centerX, eyeCenterZ, eyeHalfWidth, eyeHalfHeight,
                state.eyeShape, blink,
                effect.eyeClosedRed, effect.eyeClosedGreen, effect.eyeClosedBlue,
                LedLayerBlendMode::Alpha);
            continue;
        }
        float transition = 1.0f;
        if (transitionProgress < 1.0f) {
            const float nx = (eye == 0u ? 0.25f : 0.75f);
            transition = TransitionEngine::EvaluateIncoming(
                transitionMode, transitionDirection, transitionProgress,
                nx, 0.5f, static_cast<uint16_t>(eye == 0u ? 0u : effect.matrix.columns / 2u),
                static_cast<uint16_t>(effect.matrix.rows / 2u),
                effect.matrix.columns, effect.matrix.rows, transitionSeed);
            if (!incomingTransition) transition = 1.0f - transition;
        }
        const uint8_t alpha = ClampColor(
            std::min(1.0f, effect.brightness) * effect.opacity * 255.0f *
            TransitionEngine::Clamp01(alphaCoverage * transition));
        const float irisOffsetX = state.irisOffsetX * eyeHalfWidth * 0.25f;
        const float irisOffsetZ = -state.irisOffsetY * eyeHalfHeight * 0.25f;
        const float pupilOffsetX = irisOffsetX + state.pupilOffsetX * eyeHalfWidth * 0.25f;
        const float pupilOffsetZ = irisOffsetZ - state.pupilOffsetY * eyeHalfHeight * 0.25f;

        rendered |= DrawEyeTextureQuad(
            textures.iris, t, matrix,
            centerX + irisMoveX + irisOffsetX,
            eyeCenterZ + (-irisMoveZ + irisOffsetZ) * blinkScale,
            eyeHalfWidth * state.irisScaleX,
            eyeHalfHeight * state.irisScaleY * blinkScale,
            centerX, eyeCenterZ, eyeHalfWidth, eyeHalfHeight * blinkScale,
            effect.eyeIrisRed, effect.eyeIrisGreen, effect.eyeIrisBlue,
            alpha, effect.blendMode, state.eyeShape,
            state.irisRotationRadians *
                (state.irisRotationOppositeEyes && eye == 1u ? -1.0f : 1.0f));
        rendered |= DrawEyeTextureQuad(
            textures.pupil, t, matrix,
            centerX + pupilMoveX + pupilOffsetX,
            eyeCenterZ + (-pupilMoveZ + pupilOffsetZ) * blinkScale,
            eyeHalfWidth * state.pupilScaleX,
            eyeHalfHeight * state.pupilScaleY * blinkScale,
            centerX, eyeCenterZ, eyeHalfWidth, eyeHalfHeight * blinkScale,
            effect.eyePupilRed, effect.eyePupilGreen, effect.eyePupilBlue,
            alpha, effect.blendMode, state.eyeShape);
        rendered |= DrawProceduralEyelids(
            t, matrix, centerX, eyeCenterZ, eyeHalfWidth, eyeHalfHeight,
            state.eyeShape, blink,
            effect.eyeClosedRed, effect.eyeClosedGreen, effect.eyeClosedBlue,
            LedLayerBlendMode::Alpha);
    }

    // Eyebrows use alpha-trimmed UV rectangles and their own canvas-relative
    // coordinates. They do not inherit iris gaze or eye geometry transforms.
    if (effect.eyeEyebrowsEnabled && textures.eyebrows != nullptr) {
        const float eyebrowAlpha = ClampColor(
            std::min(1.0f, effect.brightness) * effect.opacity *
            255.0f * TransitionEngine::Clamp01(alphaCoverage));
        for (uint32_t eye = 0; eye < 2u; ++eye) {
            const bool leftEye = eye == 0u;
            const EyeUvRect& uv = textures.eyebrowUv[eye];
            if (!uv.valid)
                continue;

            float raise = leftEye ? effect.eyeEyebrowLeftRaise
                                  : effect.eyeEyebrowRightRaise;
            float tilt = leftEye ? effect.eyeEyebrowLeftTilt
                                 : effect.eyeEyebrowRightTilt;
            const float offsetX = leftEye ? effect.eyeEyebrowLeftOffsetX
                                          : effect.eyeEyebrowRightOffsetX;
            const float offsetZ = leftEye ? effect.eyeEyebrowLeftOffsetZ
                                          : effect.eyeEyebrowRightOffsetZ;
            EyebrowMotion browMotion = effect.eyeEyebrowMotion;
            // Profiles created before the selectable motion controller used a
            // boolean. Preserve their old wiper-like animation on load.
            if (browMotion == EyebrowMotion::Off && effect.eyeEyebrowAutoMotion)
                browMotion = EyebrowMotion::Wiper;
            if (browMotion != EyebrowMotion::Off) {
                const float phase = static_cast<float>(timeMs) *
                    std::max(0.05f, effect.eyeEyebrowSpeed) * 0.0015f;
                const float sidePhase = leftEye ? 0.0f : 3.14159265358979323846f;
                switch (browMotion) {
                case EyebrowMotion::Wiper:
                    raise += std::sin(phase + sidePhase) * 0.10f;
                    tilt += std::cos(phase + sidePhase) * 10.0f;
                    break;
                case EyebrowMotion::Synchronized:
                    raise += std::sin(phase) * 0.11f;
                    tilt += std::sin(phase - 0.7f) * 5.0f;
                    break;
                case EyebrowMotion::Alternating:
                    raise += std::sin(phase + sidePhase) * 0.12f;
                    tilt += std::sin(phase - 0.8f) * 7.0f;
                    break;
                case EyebrowMotion::Opposite:
                    raise += std::sin(phase + sidePhase) * 0.12f;
                    tilt += std::cos(phase + sidePhase) * 13.0f;
                    break;
                case EyebrowMotion::Wave:
                    raise += std::sin(phase + (leftEye ? -0.85f : 0.85f)) * 0.13f;
                    tilt += std::sin(phase + (leftEye ? 0.0f : 1.7f)) * 9.0f;
                    break;
                case EyebrowMotion::TiltPulse:
                    raise += std::sin(phase * 0.7f) * 0.035f;
                    tilt += std::sin(phase) * (leftEye ? 18.0f : -18.0f);
                    break;
                case EyebrowMotion::Expressive:
                    raise += std::sin(phase + (leftEye ? 0.0f : 1.15f)) * 0.10f;
                    tilt += std::cos(phase * 0.8f + (leftEye ? 0.0f : 1.3f)) *
                        (leftEye ? 15.0f : -15.0f);
                    break;
                case EyebrowMotion::Off:
                default:
                    break;
                }
            }
            if (state.motion == EyeMotion::Wink) {
                const float winkPhase = std::fmod(
                    static_cast<float>(timeMs) *
                    std::max(0.05f, effect.speed), 840.0f);
                const bool thisEyeWinks = (leftEye && winkPhase < 420.0f) ||
                    (!leftEye && winkPhase >= 420.0f);
                if (thisEyeWinks) raise += 0.08f;
            }

            const float sign = leftEye ? -1.0f : 1.0f;
            const float browCenterX = t.x + sign * width * 0.25f +
                offsetX * width * 0.5f;
            const float browCenterZ = t.z + height * 0.50f +
                (offsetZ + raise * 0.35f) * height * 0.5f;
            const float browHalfWidth = width * 0.20f *
                std::max(0.25f, std::min(4.0f, effect.eyeEyebrowWidthScale));
            const float cropWidth = (uv.right - uv.left) *
                std::max<uint16_t>(1u, textures.eyebrowWidth);
            const float cropHeight = (uv.bottom - uv.top) *
                std::max<uint16_t>(1u, textures.eyebrowHeight);
            const float sourceAspect = cropHeight / std::max(1.0f, cropWidth);
            const float browHalfHeight = browHalfWidth * sourceAspect *
                std::max(0.5f, std::min(6.0f, effect.eyeEyebrowHeightScale));

            rendered |= DrawEyeBrowTexture(
                textures.eyebrows, t, matrix, browCenterX, browCenterZ,
                browHalfWidth, browHalfHeight,
                tilt * 0.01745329251994329577f,
                uv.left, uv.right, uv.top, uv.bottom,
                eyebrowAlpha, effect.blendMode);
        }
    }
    return rendered;
}

static bool RenderMatrixEffect(
    CVehicle* vehicle,
    const LedPlacement& placement,
    const LedEffectConfig& effect,
    uint32_t motionTimeMs,
    const MotionFrameState& motionFrame,
    float alphaCoverage = 1.0f,
    EffectTransitionMode transitionMode = EffectTransitionMode::Crossfade,
    EffectTransitionDirection transitionDirection = EffectTransitionDirection::LeftToRight,
    float transitionProgress = 1.0f,
    bool incomingTransition = true,
    uint32_t transitionSeed = 0
) {
    if (vehicle == nullptr || !effect.matrix.enabled)
        return false;

    CMatrix* matrix = vehicle->GetMatrix();
    if (matrix == nullptr)
        return false;

    const uint32_t columns = effect.matrix.columns;
    const uint32_t rows = effect.matrix.rows;

    if (columns == 0 || rows == 0)
        return false;

    const uint32_t pixelCount = columns * rows;

    if (pixelCount > 4096)
        return false;

    // Transition masks use the same logical coordinates as the shared
    // animation canvas. This keeps wipes, shutters, radial reveals and pixel
    // dissolves continuous when one matrix is split across several regions.
    const bool useSharedCanvas =
        effect.matrix.canvasEnabled &&
        effect.matrix.canvasColumns > 0 &&
        effect.matrix.canvasRows > 0 &&
        static_cast<uint32_t>(effect.matrix.canvasOffsetColumn) + columns <=
            effect.matrix.canvasColumns &&
        static_cast<uint32_t>(effect.matrix.canvasOffsetRow) + rows <=
            effect.matrix.canvasRows;
    const uint16_t transitionColumns = useSharedCanvas
        ? effect.matrix.canvasColumns : static_cast<uint16_t>(columns);
    const uint16_t transitionRows = useSharedCanvas
        ? effect.matrix.canvasRows : static_cast<uint16_t>(rows);
    const uint16_t transitionOffsetColumn = useSharedCanvas
        ? effect.matrix.canvasOffsetColumn : 0u;
    const uint16_t transitionOffsetRow = useSharedCanvas
        ? effect.matrix.canvasOffsetRow : 0u;

    const LedTransform& t = placement.transform;

    if (!std::isfinite(t.x) ||
        !std::isfinite(t.y) ||
        !std::isfinite(t.z) ||
        !std::isfinite(t.width) ||
        !std::isfinite(t.height) ||
        !std::isfinite(t.stretchX) ||
        !std::isfinite(t.stretchY) ||
        t.width <= 0.0f ||
        t.height <= 0.0f ||
        t.stretchX <= 0.0f ||
        t.stretchY <= 0.0f)
        return false;

    const float effectiveWidth = t.width * t.stretchX;
    const float effectiveHeight = t.height * t.stretchY;
    const float cellWidth = effectiveWidth / static_cast<float>(columns);
    const float cellHeight = effectiveHeight / static_cast<float>(rows);

    const float matrixGap = motionFrame.pattern == LedMotionPattern::Checkerboard
        ? 0.42f : 0.12f;
    const float gapX = cellWidth * matrixGap;
    const float gapZ = cellHeight * matrixGap;

    const float pixelWidth = cellWidth - gapX;
    const float pixelHeight = cellHeight - gapZ;

    if (pixelWidth <= 0.0f || pixelHeight <= 0.0f)
        return false;

    // Reuse capacity across frames: matrix effects can run on several vehicles,
    // so allocating two fresh vectors for every placement every frame is costly on mobile.
    static std::vector<RwIm3DVertex> vertices;
    static std::vector<RwImVertexIndex> indices;
    static std::vector<RwIm3DVertex> lightVertices;
    static std::vector<RwImVertexIndex> lightIndices;
    vertices.clear();
    indices.clear();
    lightVertices.clear();
    lightIndices.clear();
    // Per-pixel shape selection means one matrix may mix simple and complex
    // meshes. Reserve bounded reusable capacity; the 16-bit index guard below
    // remains authoritative for unusually dense matrices.
    const size_t vertexReserve = std::min<size_t>(
        static_cast<size_t>(pixelCount) * 32u, 65536u);
    const size_t indexReserve = static_cast<size_t>(pixelCount) * 96u;
    if (vertices.capacity() < vertexReserve)
        vertices.reserve(vertexReserve);
    if (indices.capacity() < indexReserve)
        indices.reserve(indexReserve);

    // Resolve and decode the selected eye art once per placement, before
    // entering the per-pixel hot loop. Texture changes may load here, never
    // during each pixel evaluation.
    EyeOverlayState eyeOverlayState;
    EyeGpuTexturePair* eyeGpuPair = nullptr;
    bool useHighResolutionEyeOverlay = false;
    if (effect.type == LedEffectType::StroboEyes &&
        MatrixAnimationEngine::GetEyeOverlayState(
            effect, motionTimeMs, eyeOverlayState)) {
        eyeGpuPair = GetEyeGpuPair(eyeOverlayState.textureName);
        useHighResolutionEyeOverlay = eyeGpuPair != nullptr;
    }
    // The direct GPU texture path does not need a CPU-side 64x64 decoded
    // copy. Keep the legacy sampler only as a safe fallback when GPU upload
    // is unavailable.
    if (!useHighResolutionEyeOverlay)
        MatrixAnimationEngine::PrepareEffect(effect, motionTimeMs);

    for (uint32_t row = 0; row < rows; ++row) {
        for (uint32_t column = 0; column < columns; ++column) {
            MatrixPixelOutput output;

            if (!MatrixAnimationEngine::EvaluatePixel(
                    effect,
                    static_cast<uint16_t>(column),
                    static_cast<uint16_t>(row),
                    motionTimeMs,
                    output,
                    GetPlacementMotionPlayback(placement),
                    placement.animationIntervalMs,
                    &motionFrame,
                    useHighResolutionEyeOverlay
                ))
                return false;

            // Invisible pixels do not need vertices or triangles at all.
            if (!output.visible || output.intensity <= 0.001f)
                continue;

            const float left =
                t.x - effectiveWidth * 0.5f +
                static_cast<float>(column) * cellWidth +
                gapX * 0.5f;
            const float right = left + pixelWidth;
            const float top =
                t.z + effectiveHeight * 0.5f -
                static_cast<float>(row) * cellHeight -
                gapZ * 0.5f;
            const float bottom = top - pixelHeight;

            const uint8_t red = ClampColor(output.red * output.intensity);
            const uint8_t green = ClampColor(output.green * output.intensity);
            const uint8_t blue = ClampColor(output.blue * output.intensity);
            float transitionCoverage = 1.0f;
            if (transitionProgress < 1.0f) {
                transitionCoverage = TransitionEngine::EvaluateIncoming(
                    transitionMode, transitionDirection, transitionProgress,
                    (static_cast<float>(transitionOffsetColumn + column) + 0.5f) /
                        static_cast<float>(transitionColumns),
                    (static_cast<float>(transitionOffsetRow + row) + 0.5f) /
                        static_cast<float>(transitionRows),
                    static_cast<uint16_t>(transitionOffsetColumn + column),
                    static_cast<uint16_t>(transitionOffsetRow + row),
                    transitionColumns, transitionRows, transitionSeed
                );
                if (!incomingTransition)
                    transitionCoverage = 1.0f - transitionCoverage;
            }

            const float centerX = (left + right) * 0.5f;
            const float centerZ = (top + bottom) * 0.5f;
            const float baseHalfWidth = (right - left) * 0.5f;
            const float baseHalfHeight = (top - bottom) * 0.5f;
            if (lightVertices.size() < 65000u) {
            if (effect.lightSpreadEnabled)
                AppendLightGeometry(lightVertices, lightIndices, LedElementShape::Square,
                    centerX, centerZ, baseHalfWidth * 2.8f, baseHalfHeight * 2.8f,
                    t.y + 0.002f, t, matrix, red, green, blue,
                    ClampColor(35.0f * effect.lightSpreadIntensity * output.intensity *
                        TransitionEngine::Clamp01(alphaCoverage * transitionCoverage)));
            if (effect.glowEnabled) {
                AppendLightGeometry(lightVertices, lightIndices, LedElementShape::CircleFilled,
                    centerX, centerZ, baseHalfWidth * 2.0f, baseHalfHeight * 2.0f,
                    t.y + 0.001f, t, matrix, red, green, blue,
                    ClampColor(65.0f * effect.glowIntensity * output.intensity *
                        TransitionEngine::Clamp01(alphaCoverage * transitionCoverage)));
                AppendLightGeometry(lightVertices, lightIndices, LedElementShape::CircleFilled,
                    centerX, centerZ, baseHalfWidth * 1.35f, baseHalfHeight * 1.35f,
                    t.y + 0.0015f, t, matrix, red, green, blue,
                    ClampColor(85.0f * effect.glowIntensity * output.intensity *
                        TransitionEngine::Clamp01(alphaCoverage * transitionCoverage)));
            }
            if (effect.coronaEnabled)
                AppendLightGeometry(lightVertices, lightIndices, LedElementShape::CircleFilled,
                    centerX, centerZ, baseHalfWidth * 1.45f, baseHalfHeight * 1.45f,
                    t.y + 0.003f, t, matrix, red, green, blue,
                    ClampColor(105.0f * effect.coronaIntensity * output.intensity *
                        TransitionEngine::Clamp01(alphaCoverage * transitionCoverage)));
            }

            const uint32_t vertexBase = static_cast<uint32_t>(vertices.size());
            CVector local[32];
            RwImVertexIndex shapeIndices[96];
            uint32_t shapeVertexCount = 0;
            uint32_t shapeIndexCount = 0;
            const LedElementShape pixelShape =
                effect.matrix.pixels.size() == pixelCount &&
                effect.matrix.pixels[row * columns + column].elementShape != LedElementShape::Inherit
                    ? effect.matrix.pixels[row * columns + column].elementShape
                    : effect.elementShape;
            BuildElementGeometry(pixelShape,
                (left + right) * 0.5f, (top + bottom) * 0.5f,
                (right - left) * 0.5f, (top - bottom) * 0.5f, t.y,
                local, shapeIndices, shapeVertexCount, shapeIndexCount);
            // RenderWare uses 16-bit indices. Reject an oversized mesh safely
            // rather than allowing index wrap on very dense custom matrices.
            if (vertices.size() + shapeVertexCount > 65536u)
                return false;
            for (uint32_t v = 0; v < shapeVertexCount; ++v) {
                CVector world = TransformPlacementPoint(local[v], t, matrix);
                RwIm3DVertex vertex;
                SetVertex(vertex, world, red, green, blue,
                    ClampColor(output.alpha * TransitionEngine::Clamp01(alphaCoverage * transitionCoverage)));
                vertices.push_back(vertex);
            }
            for (uint32_t i = 0; i < shapeIndexCount; ++i)
                indices.push_back(static_cast<RwImVertexIndex>(vertexBase + shapeIndices[i]));
        }
    }

    if (vertices.empty() || indices.empty())
        return false;

    const bool rendered = DrawEffectGeometry(
        vertices, indices, effect.blendMode);
    // Keep corona/glow/spread in an isolated additive pass; the LED core
    // always retains its configured Alpha/Additive blend mode.
    if (!lightVertices.empty() && !lightIndices.empty())
        DrawEffectGeometry(lightVertices, lightIndices, LedLayerBlendMode::Additive);

    bool eyeOverlayRendered = false;
    if (useHighResolutionEyeOverlay && eyeGpuPair != nullptr) {
        eyeOverlayRendered = RenderHighResolutionEyeOverlay(
            vehicle, placement, effect, motionTimeMs, eyeOverlayState,
            *eyeGpuPair, alphaCoverage, transitionMode, transitionDirection,
            transitionProgress, incomingTransition, transitionSeed);
    }
    return rendered || eyeOverlayRendered;
}

static bool RenderEffect(
    CVehicle* vehicle,
    const LedPlacement& placement,
    const LedEffectConfig& effect,
    uint32_t motionTimeMs,
    const MotionFrameState& motionFrame,
    float alphaCoverage = 1.0f,
    EffectTransitionMode transitionMode = EffectTransitionMode::Crossfade,
    EffectTransitionDirection transitionDirection = EffectTransitionDirection::LeftToRight,
    float transitionProgress = 1.0f,
    bool incomingTransition = true,
    uint32_t transitionSeed = 0
) {
    if (vehicle == nullptr || !effect.enabled)
        return false;

    if (effect.matrix.enabled)
        return RenderMatrixEffect(vehicle, placement, effect, motionTimeMs, motionFrame,
            alphaCoverage, transitionMode, transitionDirection, transitionProgress,
            incomingTransition, transitionSeed);

    CMatrix* matrix = vehicle->GetMatrix();
    if (matrix == nullptr)
        return false;

    const LedTransform& t = placement.transform;

    if (!std::isfinite(t.x) ||
        !std::isfinite(t.y) ||
        !std::isfinite(t.z) ||
        !std::isfinite(t.width) ||
        !std::isfinite(t.height) ||
        !std::isfinite(t.stretchX) ||
        !std::isfinite(t.stretchY) ||
        !std::isfinite(t.rotationX) ||
        !std::isfinite(t.rotationY) ||
        !std::isfinite(t.rotationZ) ||
        !std::isfinite(t.curvature) ||
        !std::isfinite(t.facingYaw) ||
        !std::isfinite(t.facingPitch) ||
        !std::isfinite(effect.brightness) ||
        !std::isfinite(effect.opacity) ||
        !std::isfinite(effect.speed))
        return false;

    if (t.width <= 0.0f ||
        t.height <= 0.0f ||
        t.stretchX <= 0.0f ||
        t.stretchY <= 0.0f ||
        effect.brightness <= 0.0f ||
        effect.opacity <= 0.0f ||
        effect.speed <= 0.0f)
        return false;

    float brightness = effect.brightness;
    if (brightness > 1.0f)
        brightness = 1.0f;

    const bool isWindshieldZone =
        placement.zone == LedZone::Windshield ||
        placement.zone == LedZone::FrontUpWindshield;
    const AtomicMesh* surfaceMesh = nullptr;
    const SurfacePatch* surfacePatch = nullptr;
    bool projectToWindshield = false;
    if (isWindshieldZone) {
        const CVector center(t.x,t.y,t.z);
        surfacePatch = FindWindshieldPatch(
            center,
            VehicleGeometryReader::GetMeshes(),
            VehicleGeometryReader::GetSurfacePatches(),
            surfaceMesh
        );
        // Surface recognition is an enhancement, not a hard render
        // dependency. Keep the established vehicle-local renderer alive
        // when a model has no readable CPU glass geometry or no valid patch.
        projectToWindshield = surfacePatch != nullptr && surfaceMesh != nullptr;

        // Projecting every rotated corner back onto the glass cancels the
        // intended tilt. When the user rotates the placement, use the full
        // vehicle-local transform so the orientation remains visible.
        const bool hasPlacementRotation =
            std::fabs(t.rotationX) > 0.001f ||
            std::fabs(t.rotationY) > 0.001f ||
            std::fabs(t.rotationZ) > 0.001f ||
            std::fabs(t.facingYaw) > 0.001f ||
            std::fabs(t.facingPitch) > 0.001f;
        if (hasPlacementRotation)
            projectToWindshield = false;
    }

    const float effectiveWidth = t.width * t.stretchX;
    const float effectiveHeight = t.height * t.stretchY;
    const float segmentWidth = effectiveWidth / SEGMENTS;
    const float halfHeight = effectiveHeight * 0.5f;

    // Reuse bounded buffers; non-square shapes can require up to 32 vertices
    // and 96 indices per LED (circle outline).
    static std::vector<RwIm3DVertex> vertices;
    static std::vector<RwImVertexIndex> indices;
    static std::vector<RwIm3DVertex> lightVertices;
    static std::vector<RwImVertexIndex> lightIndices;
    vertices.clear();
    indices.clear();
    lightVertices.clear();
    lightIndices.clear();
    if (vertices.capacity() < SEGMENTS * 32) vertices.reserve(SEGMENTS * 32);
    if (indices.capacity() < SEGMENTS * 96) indices.reserve(SEGMENTS * 96);

    const bool strobeOn = motionFrame.phase < 0.5f;

    // Strip effects can occupy a region of the same logical canvas used by
    // matrix effects. The physical geometry remains placement-local; only
    // animation/color sampling uses these shared logical coordinates.
    const LedMatrixConfig& stripCanvas = effect.matrix;
    const bool useSharedStripCanvas =
        stripCanvas.canvasEnabled &&
        stripCanvas.canvasColumns >= SEGMENTS &&
        stripCanvas.canvasRows > 0 &&
        static_cast<uint32_t>(stripCanvas.canvasOffsetColumn) + SEGMENTS <=
            stripCanvas.canvasColumns &&
        static_cast<uint32_t>(stripCanvas.canvasOffsetRow) <
            stripCanvas.canvasRows;
    const uint16_t logicalColumns = useSharedStripCanvas
        ? stripCanvas.canvasColumns : static_cast<uint16_t>(SEGMENTS);
    const uint16_t logicalRows = useSharedStripCanvas
        ? stripCanvas.canvasRows : 1u;
    const uint16_t logicalRow = useSharedStripCanvas
        ? stripCanvas.canvasOffsetRow : 0u;

    for (uint32_t i = 0; i < SEGMENTS; ++i) {
        const uint16_t logicalColumn = static_cast<uint16_t>(
            (useSharedStripCanvas ? stripCanvas.canvasOffsetColumn : 0u) + i
        );
        const float nx = (static_cast<float>(logicalColumn) + 0.5f) /
            static_cast<float>(logicalColumns);
        const float ny = (static_cast<float>(logicalRow) + 0.5f) /
            static_cast<float>(logicalRows);

        float intensity = 1.0f;

        uint8_t red = effect.red;
        uint8_t green = effect.green;
        uint8_t blue = effect.blue;

        // The selected motion pattern is the sole spatial movement controller.
        // Effect type supplies its visual character (flash/color/shape), not a
        // second hidden left-to-right sweep that would fight Zoom/Center/Flow.
        switch (effect.type) {
        case LedEffectType::RunningLED:
            intensity = 1.0f;
            break;

        case LedEffectType::StroboWave:
            intensity = (!effect.stroboFlashEnabled || strobeOn) ? 1.0f : 0.0f;
            break;

        case LedEffectType::StroboEyes:
            // The strip renderer has no 2D eye geometry; let the selected
            // motion pattern control its spatial envelope consistently.
            intensity = 1.0f;
            break;

        case LedEffectType::RGB: {
            float colorPosition = nx;
            switch (ResolveLedColorDirection(effect, motionTimeMs)) {
            case LedColorDirection::RightToLeft:
            case LedColorDirection::BottomToTop:
            case LedColorDirection::DiagonalUp:
                colorPosition = 1.0f - colorPosition;
                break;
            case LedColorDirection::CenterOut:
                colorPosition = std::fabs(colorPosition - 0.5f) * 2.0f;
                break;
            case LedColorDirection::EdgeToCenter:
                colorPosition = 1.0f - std::fabs(colorPosition - 0.5f) * 2.0f;
                break;
            default:
                break;
            }
            HSVtoRGB(
                motionFrame.phase * 360.0f +
                    colorPosition * effect.colorSpread * 360.0f,
                red, green, blue
            );
            break;
        }

        default:
            return false;
        }

        // Only general-purpose effects sample the shared motion field.
        // Strobo Eyes and Running Text retain their dedicated movement engines.
        if (effect.type == LedEffectType::RunningLED ||
            effect.type == LedEffectType::RGB ||
            effect.type == LedEffectType::StroboWave) {
            const float phase01 = motionFrame.phase;
            intensity *= EvaluateMotionIntensity(
                motionFrame.pattern, nx, ny, phase01,
                logicalColumn, logicalRow,
                logicalColumns, logicalRows,
                1.0f, 1.0f,
                static_cast<float>(motionFrame.timeMs) * effect.speed / 1800.0f
            );
        }

        if (effect.type != LedEffectType::RGB) {
            float position = nx;
            switch (ResolveLedColorDirection(effect, motionTimeMs)) {
            case LedColorDirection::RightToLeft:
            case LedColorDirection::BottomToTop:
            case LedColorDirection::DiagonalUp:
                position = 1.0f - nx;
                break;
            case LedColorDirection::CenterOut:
                position = std::fabs(nx - 0.5f) * 2.0f;
                break;
            case LedColorDirection::EdgeToCenter:
                position = 1.0f - std::fabs(nx - 0.5f) * 2.0f;
                break;
            default:
                // A one-dimensional strip maps vertical/diagonal flow
                // onto its own longitudinal axis.
                position = nx;
                break;
            }
            const float spread = effect.colorSpread < 0.1f ? 0.1f : effect.colorSpread;
            const float rawPosition = position * spread;
            const float blend = rawPosition - std::floor(rawPosition);
            switch (ResolveLedColorMode(effect, motionFrame.timeMs)) {
            case LedColorMode::Gradient:
                red = ClampColor(static_cast<float>(red) * (1.0f - blend) + effect.secondaryRed * blend);
                green = ClampColor(static_cast<float>(green) * (1.0f - blend) + effect.secondaryGreen * blend);
                blue = ClampColor(static_cast<float>(blue) * (1.0f - blend) + effect.secondaryBlue * blend);
                break;
            case LedColorMode::ThreeColorGradient: {
                const float t = blend < 0.5f ? blend * 2.0f : (blend - 0.5f) * 2.0f;
                const float ar = blend < 0.5f ? effect.red : effect.secondaryRed;
                const float ag = blend < 0.5f ? effect.green : effect.secondaryGreen;
                const float ab = blend < 0.5f ? effect.blue : effect.secondaryBlue;
                const float br = blend < 0.5f ? effect.secondaryRed : effect.tertiaryRed;
                const float bg = blend < 0.5f ? effect.secondaryGreen : effect.tertiaryGreen;
                const float bb = blend < 0.5f ? effect.secondaryBlue : effect.tertiaryBlue;
                red = ClampColor(ar * (1.0f - t) + br * t);
                green = ClampColor(ag * (1.0f - t) + bg * t);
                blue = ClampColor(ab * (1.0f - t) + bb * t);
                break;
            }
            case LedColorMode::Rainbow:
                HSVtoRGB(motionFrame.phase * 360.0f + blend * 360.0f, red, green, blue);
                break;
            case LedColorMode::ColorCycle:
                HSVtoRGB(motionFrame.phase * 360.0f, red, green, blue);
                break;
            case LedColorMode::ColorWave: {
                const float wave = 0.5f + 0.5f * std::sin(
                    blend * 6.28318530718f * 2.0f - motionFrame.phase * 6.28318530718f
                );
                HSVtoRGB(wave * 360.0f + motionFrame.phase * 360.0f, red, green, blue);
                break;
            }
            case LedColorMode::ColorPulse: {
                const float pulse = 0.5f + 0.5f * std::sin(motionFrame.phase * 6.28318530718f);
                red = ClampColor(static_cast<float>(red) * (1.0f - pulse) + effect.secondaryRed * pulse);
                green = ClampColor(static_cast<float>(green) * (1.0f - pulse) + effect.secondaryGreen * pulse);
                blue = ClampColor(static_cast<float>(blue) * (1.0f - pulse) + effect.secondaryBlue * pulse);
                break;
            }
            case LedColorMode::Alternating: {
                const uint32_t band = static_cast<uint32_t>(
                    std::floor(blend * 8.0f + motionFrame.phase * 8.0f)
                );
                if ((band & 1u) != 0u) {
                    red = effect.secondaryRed; green = effect.secondaryGreen; blue = effect.secondaryBlue;
                }
                break;
            }
            case LedColorMode::Solid:
            default:
                break;
            }
        }

        red = ClampColor(red * brightness * intensity);
        green = ClampColor(green * brightness * intensity);
        blue = ClampColor(blue * brightness * intensity);
        float transitionCoverage = 1.0f;
        if (transitionProgress < 1.0f) {
            transitionCoverage = TransitionEngine::EvaluateIncoming(
                transitionMode, transitionDirection, transitionProgress,
                nx, ny, logicalColumn, logicalRow,
                logicalColumns, logicalRows, transitionSeed
            );
            if (!incomingTransition)
                transitionCoverage = 1.0f - transitionCoverage;
        }

        const float left =
            t.x - effectiveWidth * 0.5f + i * segmentWidth;

        const float right =
            left + segmentWidth * 0.88f;

        const float centerX = (left + right) * 0.5f;
        const float centerZ = t.z;
        const float halfWidth = (right - left) * 0.5f;
        const uint8_t lightAlpha = ClampColor(255.0f * intensity *
            effect.opacity * alphaCoverage * transitionCoverage);
        if (effect.lightSpreadEnabled)
            AppendLightGeometry(lightVertices, lightIndices, LedElementShape::Square,
                centerX, centerZ, halfWidth * 2.8f, halfHeight * 2.8f,
                t.y + 0.002f, t, matrix, red, green, blue,
                ClampColor(35.0f * effect.lightSpreadIntensity * lightAlpha / 255.0f));
        if (effect.glowEnabled) {
            AppendLightGeometry(lightVertices, lightIndices, LedElementShape::CircleFilled,
                centerX, centerZ, halfWidth * 2.0f, halfHeight * 2.0f,
                t.y + 0.001f, t, matrix, red, green, blue,
                ClampColor(65.0f * effect.glowIntensity * lightAlpha / 255.0f));
            AppendLightGeometry(lightVertices, lightIndices, LedElementShape::CircleFilled,
                centerX, centerZ, halfWidth * 1.35f, halfHeight * 1.35f,
                t.y + 0.0015f, t, matrix, red, green, blue,
                ClampColor(85.0f * effect.glowIntensity * lightAlpha / 255.0f));
        }
        if (effect.coronaEnabled)
            AppendLightGeometry(lightVertices, lightIndices, LedElementShape::CircleFilled,
                centerX, centerZ, halfWidth * 1.45f, halfHeight * 1.45f,
                t.y + 0.003f, t, matrix, red, green, blue,
                ClampColor(105.0f * effect.coronaIntensity * lightAlpha / 255.0f));

        CVector local[32];
        RwImVertexIndex shapeIndices[96];
        uint32_t shapeVertexCount = 0;
        uint32_t shapeIndexCount = 0;
        BuildElementGeometry(effect.elementShape,
            (left + right) * 0.5f, t.z,
            (right - left) * 0.5f, halfHeight, t.y,
            local, shapeIndices, shapeVertexCount, shapeIndexCount);
        const RwImVertexIndex base =
            static_cast<RwImVertexIndex>(vertices.size());
        for (uint32_t v = 0; v < shapeVertexCount; ++v) {
            CVector world;
            if (projectToWindshield) {
                CVector vehicleLocal = TransformPlacementLocalPoint(local[v], t);
                CVector projected;
                if (ProjectToSurfacePatch(vehicleLocal, *surfacePatch, *surfaceMesh, projected)) {
                    world = matrix->TransformPoint(projected);
                } else {
                    // A single failed corner must not cancel the whole LED.
                    world = TransformPlacementPoint(local[v], t, matrix);
                }
            } else {
                // Preserve the previously working placement path as fallback.
                world = TransformPlacementPoint(local[v], t, matrix);
            }
            RwIm3DVertex vertex;
            SetVertex(vertex, world, red, green, blue,
                ClampColor(effect.opacity * 255.0f *
                    TransitionEngine::Clamp01(alphaCoverage * transitionCoverage)));
            vertices.push_back(vertex);
        }
        for (uint32_t i = 0; i < shapeIndexCount; ++i)
            indices.push_back(static_cast<RwImVertexIndex>(base + shapeIndices[i]));
    }

    const bool rendered = DrawEffectGeometry(
        vertices, indices, effect.blendMode);
    // Keep corona/glow/spread in an isolated additive pass; the LED core
    // always retains its configured Alpha/Additive blend mode.
    if (!lightVertices.empty() && !lightIndices.empty())
        DrawEffectGeometry(lightVertices, lightIndices, LedLayerBlendMode::Additive);
    return rendered;
}


static bool ContainsLampName(
    const std::string& value,
    const char* token
) {
    const size_t tokenLength = std::strlen(token);
    if (tokenLength == 0 || value.size() < tokenLength)
        return false;
    return std::search(value.begin(), value.end(), token, token + tokenLength,
        [](unsigned char left, unsigned char right) {
            return static_cast<unsigned char>(std::tolower(left)) == right;
        }) != value.end();
}

static int ResolveNativeLightSide(
    const SurfacePatch& patch,
    bool frontAxisPositive,
    float vehicleCenterY,
    float vehicleLength
) {
    const auto frameContains = [&patch](const char* token) {
        return ContainsLampName(patch.frameName, token);
    };
    const auto materialContains = [&patch](const char* token) {
        return ContainsLampName(patch.textureName, token) ||
            ContainsLampName(patch.maskName, token);
    };

    // Explicit model frame names are the strongest side hint. Keep material
    // atlas checks specific: generic words such as "back" often occur in
    // texture filenames unrelated to the physical rear of the vehicle.
    const bool namedFront =
        frameContains("head") || frameContains("front") ||
        materialContains("headlight") || materialContains("head_light") ||
        materialContains("frontlamp") || materialContains("front_lamp") ||
        materialContains("frontlight") || materialContains("front_light");
    const bool namedRear =
        frameContains("tail") || frameContains("rear") ||
        frameContains("back") ||
        materialContains("taillight") || materialContains("tail_light") ||
        materialContains("rearlamp") || materialContains("rear_lamp") ||
        materialContains("backlight") || materialContains("back_light");
    if (namedFront != namedRear)
        return namedFront ? 1 : -1;

    // Vehicle origins are not consistently centered in modded DFFs. Compare
    // the lamp centroid to the whole scanned vehicle envelope instead of
    // assuming that +Y/-Y are measured from the origin.
    const float origin = std::isfinite(vehicleCenterY) ? vehicleCenterY : 0.0f;
    const float threshold = std::max(0.015f, vehicleLength * 0.025f);
    const float relativeY = patch.centroid.y - origin;
    const float longitudinal = frontAxisPositive ? relativeY : -relativeY;
    if (longitudinal > threshold) return 1;
    if (longitudinal < -threshold) return -1;
    return 0;
}

static uint32_t RenderNativeLightsBatched(
    CVehicle* vehicle,
    const VehicleProfile& profile,
    const std::vector<AtomicMesh>& meshes,
    const std::vector<SurfacePatch>& patches,
    uint32_t timeMs,
    NativeLightRenderStats* stats
) {
    const auto& dedicatedNodes = VehicleGeometryReader::GetDedicatedRgbNodes();
    if (!VehicleGeometryReader::RefreshDedicatedRgbMeshTransforms(vehicle)) {
        if (stats != nullptr) ++stats->missingVehicleMatrix;
        return 0;
    }
    if (stats != nullptr)
        stats->dedicatedNodeCount = static_cast<uint32_t>(dedicatedNodes.size());
    if (vehicle == nullptr || meshes.empty() ||
        (patches.empty() && dedicatedNodes.empty()))
        return 0;

    CMatrix* vehicleMatrix = vehicle->GetMatrix();
    if (vehicleMatrix == nullptr) {
        if (stats != nullptr) ++stats->missingVehicleMatrix;
        return 0;
    }

    // Dedicated RGB nodes are intentionally allowed beyond the legacy
    // 256-atomic scan ceiling. Index every extracted mesh so numbered DFF
    // siblings are still addressable during the final render pass.
    static std::unordered_map<uint32_t, const AtomicMesh*> meshByAtomic;
    meshByAtomic.clear();
    if (meshByAtomic.bucket_count() < meshes.size() * 2u + 1u)
        meshByAtomic.reserve(meshes.size() * 2u + 1u);
    float vehicleMinY = std::numeric_limits<float>::max();
    float vehicleMaxY = std::numeric_limits<float>::lowest();
    for (const AtomicMesh& mesh : meshes) {
        meshByAtomic[mesh.atomicIndex] = &mesh;
        // Dedicated DFF nodes already carry their exact front/rear/interior
        // side. Whole-mesh bounds are needed only by legacy material patches.
        for (const GeometryVertex& vertex : mesh.vehicleSpaceVertices) {
            if (!std::isfinite(vertex.y))
                continue;
            vehicleMinY = std::min(vehicleMinY, vertex.y);
            vehicleMaxY = std::max(vehicleMaxY, vertex.y);
        }
    }
    const float vehicleLength =
        std::max(0.0f, vehicleMaxY - vehicleMinY);
    const float vehicleCenterY = vehicleLength > 0.01f
        ? (vehicleMinY + vehicleMaxY) * 0.5f : 0.0f;

    // Exact DFF node names own their complete atomic mesh. A legacy
    // material patch on the same atomic must never downgrade the dedicated
    // node to heuristic material filtering: that can silently omit suffix
    // meshes whose authored material is not classified as Lighting.
    bool dedicatedFrontPatchAvailable = false;
    bool dedicatedRearPatchAvailable = false;
    bool dedicatedInteriorPatchAvailable = false;
    for (const AtomicMesh& mesh : meshes) {
        if (!mesh.isDedicatedRgb ||
            mesh.vertices.empty() ||
            mesh.vehicleSpaceVertices.size() != mesh.vertices.size() ||
            mesh.triangles.empty())
            continue;
        if (stats != nullptr) ++stats->dedicatedMeshesReady;
        if (mesh.dedicatedRgbSide == DedicatedRgbNodeSide::Front)
            dedicatedFrontPatchAvailable = true;
        else if (mesh.dedicatedRgbSide == DedicatedRgbNodeSide::Rear)
            dedicatedRearPatchAvailable = true;
        else if (mesh.dedicatedRgbSide == DedicatedRgbNodeSide::Interior)
            dedicatedInteriorPatchAvailable = true;
    }

    // One reusable batch replaces a separate RenderWare transform/draw call
    // for every lamp island. Keep each batch below the 16-bit index ceiling.
    static std::vector<RwIm3DVertex> vertices;
    static std::vector<RwImVertexIndex> indices;
    constexpr size_t MAX_BATCH_VERTICES = 60000u;
    if (vertices.capacity() < 24000u) vertices.reserve(24000u);
    if (indices.capacity() < 24000u) indices.reserve(24000u);
    vertices.clear();
    indices.clear();

    RenderStateGuard stateGuard(profile.nativeLights.blendMode);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, nullptr);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, reinterpret_cast<void*>(1));
    RwRenderStateSet(rwRENDERSTATESRCBLEND, reinterpret_cast<void*>(rwBLENDSRCALPHA));
    // RenderStateGuard applies the selected native base-layer blend mode.
    // Alpha remains the backward-compatible default; Additive is opt-in.
    // Respect the vehicle depth buffer: the RGB overlay must not shine
    // through body panels. Keep depth writes disabled for transparency.
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, reinterpret_cast<void*>(1));
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, reinterpret_cast<void*>(0));
    RwRenderStateSet(rwRENDERSTATECULLMODE, reinterpret_cast<void*>(rwCULLMODECULLNONE));

    // Keep synthetic exact-node patches and their triangle-index arrays alive
    // across frames. The source topology is immutable after the named DFF
    // extraction; only cached bounds/centers change when a node's parent moves.
    static CVehicle* dedicatedPatchVehicle = nullptr;
    static std::vector<SurfacePatch> dedicatedRenderPatches;
    static std::vector<const SurfacePatch*> renderPatchRefs;
    if (dedicatedPatchVehicle != vehicle ||
        dedicatedRenderPatches.size() != dedicatedNodes.size()) {
        dedicatedPatchVehicle = vehicle;
        dedicatedRenderPatches.clear();
        dedicatedRenderPatches.resize(dedicatedNodes.size());
    }
    for (size_t nodeIndex = 0; nodeIndex < dedicatedNodes.size(); ++nodeIndex) {
        const DedicatedRgbNode& node = dedicatedNodes[nodeIndex];
        SurfacePatch& exact = dedicatedRenderPatches[nodeIndex];
        const auto meshIt = meshByAtomic.find(node.atomicIndex);
        const AtomicMesh* exactMesh =
            meshIt != meshByAtomic.end() ? meshIt->second : nullptr;
        if (exactMesh == nullptr ||
            !exactMesh->isDedicatedRgb ||
            exactMesh->atomicIdentity != node.atomicIdentity ||
            exactMesh->geometryIdentity != node.geometryIdentity ||
            exactMesh->frameIdentity != node.frameIdentity ||
            exactMesh->vertices.empty() ||
            exactMesh->vehicleSpaceVertices.size() != exactMesh->vertices.size() ||
            exactMesh->triangles.empty() ||
            !exactMesh->nativeRgbBoundsValid) {
            exact.role = SurfaceRoleCandidate::Unknown;
            exact.triangleIndices.clear();
            continue; // This side remains eligible for legacy fallback.
        }
        exact.atomicIndex = node.atomicIndex;
        exact.frameName = node.frameName;
        exact.role = SurfaceRoleCandidate::Lighting;
        exact.materialIndex = -2; // Render every valid triangle in this exact atomic.
        exact.minBounds = exactMesh->nativeRgbBoundsMin;
        exact.maxBounds = exactMesh->nativeRgbBoundsMax;
        exact.centroid = exactMesh->nativeRgbBoundsCenter;
        exact.normal = GeometryVertex{};
        exact.normal.y = node.side == DedicatedRgbNodeSide::Front ? 1.0f : -1.0f;
        if (exact.triangleIndices.size() != exactMesh->triangles.size()) {
            exact.triangleIndices.resize(exactMesh->triangles.size());
            for (uint32_t i = 0; i < exact.triangleIndices.size(); ++i)
                exact.triangleIndices[i] = i;
        }
    }
    renderPatchRefs.clear();
    if (renderPatchRefs.capacity() < patches.size() + dedicatedRenderPatches.size())
        renderPatchRefs.reserve(patches.size() + dedicatedRenderPatches.size());
    for (const SurfacePatch& patch : patches)
        renderPatchRefs.push_back(&patch);
    for (const SurfacePatch& patch : dedicatedRenderPatches) {
        if (patch.role == SurfaceRoleCandidate::Lighting &&
            !patch.triangleIndices.empty())
            renderPatchRefs.push_back(&patch);
    }

    uint32_t renderedPatches = 0;
    uint32_t batchPatchCount = 0;
    uint32_t batchDedicatedTriangles = 0;
    // Keep a small contribution from the original GTA lamp texture while
    // prioritizing the saturated RGB hue. Alpha blending avoids the white
    // color buildup caused by additive blending over bright lamp textures.
    const uint8_t alpha = ClampColor(profile.nativeLights.rgbFlowIntensity * 220.0f);
    if (stats != nullptr) stats->alpha = alpha;
    const float flowTime = static_cast<float>(timeMs) * 0.09f;

    const auto flushBatch = [&]() {
        if (indices.empty())
            return;

        const RwUInt32 flags = rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA;
        if (RwIm3DTransform(
                vertices.data(),
                static_cast<RwUInt32>(vertices.size()),
                nullptr,
                flags
            ) == nullptr) {
            if (stats != nullptr) {
                ++stats->transformFailed;
                if (batchDedicatedTriangles > 0u)
                    ++stats->dedicatedTransformFailed;
            }
        } else {
            const bool ok = RwIm3DRenderIndexedPrimitive(
                rwPRIMTYPETRILIST,
                indices.data(),
                static_cast<RwUInt32>(indices.size())
            );
            RwIm3DEnd();
            if (ok) {
                renderedPatches += batchPatchCount;
                if (stats != nullptr)
                    stats->dedicatedTrianglesDrawn += batchDedicatedTriangles;
            } else if (stats != nullptr) {
                ++stats->drawFailed;
                if (batchDedicatedTriangles > 0u)
                    ++stats->dedicatedDrawFailed;
            }
        }
        vertices.clear();
        indices.clear();
        batchPatchCount = 0;
        batchDedicatedTriangles = 0;
    };

    for (const SurfacePatch* patchPointer : renderPatchRefs) {
        if (patchPointer == nullptr)
            continue;
        const SurfacePatch& patch = *patchPointer;
        if (patch.role != SurfaceRoleCandidate::Lighting)
            continue;
        if (stats != nullptr) {
            ++stats->lightingPatches;
            if (patch.materialIndex == -2)
                ++stats->dedicatedNodePatches;
        }

        // Resolve the mesh once per patch. Dedicated nodes already carry
        // their authoritative side, so avoid string-based frame/material
        // heuristics for those patches.
        const auto meshIt = meshByAtomic.find(patch.atomicIndex);
        const AtomicMesh* mesh =
            meshIt != meshByAtomic.end() ? meshIt->second : nullptr;
        const AtomicMesh* dedicatedMesh = mesh;
        const bool isDedicatedFrontAtomic =
            dedicatedMesh != nullptr && dedicatedMesh->isDedicatedRgb &&
            dedicatedMesh->dedicatedRgbSide == DedicatedRgbNodeSide::Front;
        const bool isDedicatedRearAtomic =
            dedicatedMesh != nullptr && dedicatedMesh->isDedicatedRgb &&
            dedicatedMesh->dedicatedRgbSide == DedicatedRgbNodeSide::Rear;
        const bool isDedicatedInteriorAtomic =
            dedicatedMesh != nullptr && dedicatedMesh->isDedicatedRgb &&
            dedicatedMesh->dedicatedRgbSide == DedicatedRgbNodeSide::Interior;
        const bool isDedicatedNodePatch =
            dedicatedMesh != nullptr && dedicatedMesh->isDedicatedRgb &&
            patch.materialIndex == -2 &&
            patch.frameName == dedicatedMesh->dedicatedRgbFrameName;

        int lightSide = isDedicatedFrontAtomic ? 1 :
            (isDedicatedRearAtomic ? -1 :
            (isDedicatedInteriorAtomic ? 0 :
            ResolveNativeLightSide(
                patch, profile.nativeLights.frontAxisPositive,
                vehicleCenterY, vehicleLength)));

        // The synthetic sentinel patch is the sole render pass for a valid
        // dedicated node. Never render the old classified patch from that
        // same atomic a second time.
        if ((isDedicatedFrontAtomic && dedicatedFrontPatchAvailable && !isDedicatedNodePatch) ||
            (isDedicatedRearAtomic && dedicatedRearPatchAvailable && !isDedicatedNodePatch) ||
            (isDedicatedInteriorAtomic && dedicatedInteriorPatchAvailable && !isDedicatedNodePatch))
            continue;

        // A valid exact node owns its side exclusively; heuristic candidates
        // on that side are suppressed. Missing/unrenderable nodes leave only
        // their own side eligible for the legacy fallback.
        const bool interior = isDedicatedInteriorAtomic;
        // The named DFF ancestry supplies the side for either its exact
        // synthetic patch or a legacy classified material patch.
        if (isDedicatedFrontAtomic)
            lightSide = 1;
        else if (isDedicatedRearAtomic)
            lightSide = -1;
        else if (interior)
            lightSide = 0;
        if (dedicatedFrontPatchAvailable) {
            if (isDedicatedFrontAtomic) lightSide = 1;
            else if (lightSide > 0) continue;
        }
        if (dedicatedRearPatchAvailable) {
            if (isDedicatedRearAtomic) lightSide = -1;
            else if (lightSide < 0) continue;
        }

        const bool front = lightSide > 0;
        const bool rear = lightSide < 0;
        if (front && stats != nullptr) ++stats->frontPatches;
        if (rear && stats != nullptr) ++stats->rearPatches;
        if (lightSide == 0 && !interior) {
            if (stats != nullptr) ++stats->unclassifiedSidePatches;
            continue;
        }
        if ((front && !profile.nativeLights.rgbHeadlightsEnabled) ||
            (rear && !profile.nativeLights.rgbTaillightsEnabled) ||
            (interior && !profile.nativeLights.rgbInteriorEnabled)) {
            if (stats != nullptr) ++stats->sideDisabled;
            continue;
        }

        const NativeRgbGroupConfig* numberedGroup=nullptr;
        if(isDedicatedNodePatch&&mesh!=nullptr&&mesh->dedicatedRgbGroupIndex>0){const size_t gi=mesh->dedicatedRgbGroupIndex-1u;if(front)numberedGroup=&profile.nativeLights.headGroups[gi];else if(rear)numberedGroup=&profile.nativeLights.tailGroups[gi];else if(interior)numberedGroup=&profile.nativeLights.interiorGroups[gi];if(!numberedGroup||!numberedGroup->enabled)continue;}
        if (mesh == nullptr) {
            if (stats != nullptr) ++stats->missingMesh;
            continue;
        }
        if (mesh->vertices.empty() ||
            mesh->vehicleSpaceVertices.size() != mesh->vertices.size() ||
            mesh->vertices.size() > 65535u ||
            patch.triangleIndices.empty()) {
            if (stats != nullptr) ++stats->invalidGeometry;
            continue;
        }

        // If a transparent lamp lens/glass surface sits in front of the
        // vehiclelights geometry, project the RGB overlay onto that local
        // glass patch. Opaque body panels remain protected by the normal
        // depth test; this is deliberately not a global Z-test bypass.
        const SurfacePatch* glassProjectionPatch = nullptr;
        const AtomicMesh* glassProjectionMesh = nullptr;
        float bestGlassDistanceSq = 0.80f * 0.80f;
        if (!isDedicatedNodePatch) for (const SurfacePatch& candidate : patches) {
            if (candidate.role != SurfaceRoleCandidate::FrontGlass &&
                candidate.role != SurfaceRoleCandidate::RearGlass &&
                candidate.role != SurfaceRoleCandidate::SideGlass &&
                candidate.role != SurfaceRoleCandidate::GlassUnresolved)
                continue;
            const int glassSide = ResolveNativeLightSide(
                candidate, profile.nativeLights.frontAxisPositive,
                vehicleCenterY, vehicleLength);
            if (glassSide != 0 && glassSide != lightSide)
                continue;
            // Reject unrelated windshield/body glass far from the lamp.
            const float overlapX = std::min(patch.maxBounds.x, candidate.maxBounds.x) -
                                   std::max(patch.minBounds.x, candidate.minBounds.x);
            const float overlapZ = std::min(patch.maxBounds.z, candidate.maxBounds.z) -
                                   std::max(patch.minBounds.z, candidate.minBounds.z);
            if (overlapX < -0.10f || overlapZ < -0.10f)
                continue;
            const float dx = patch.centroid.x - candidate.centroid.x;
            const float dy = patch.centroid.y - candidate.centroid.y;
            const float dz = patch.centroid.z - candidate.centroid.z;
            const float distanceSq = dx*dx + dy*dy + dz*dz;
            if (distanceSq >= bestGlassDistanceSq)
                continue;
            const auto candidateMeshIt = meshByAtomic.find(candidate.atomicIndex);
            const AtomicMesh* candidateMesh = candidateMeshIt != meshByAtomic.end()
                ? candidateMeshIt->second : nullptr;
            if (candidateMesh == nullptr || candidate.triangleIndices.empty())
                continue;
            bestGlassDistanceSq = distanceSq;
            glassProjectionPatch = &candidate;
            glassProjectionMesh = candidateMesh;
        }

        const float minX = patch.minBounds.x;
        const float width = std::max(0.001f, patch.maxBounds.x - minX);
        CVector outward(patch.normal.x, patch.normal.y, patch.normal.z);
        const float normalLength = std::sqrt(DotProduct(outward, outward));
        if (normalLength > 0.0001f) {
            outward = outward * (1.0f / normalLength);
            const CVector center(patch.centroid.x, patch.centroid.y, patch.centroid.z);
            if (DotProduct(outward, center) < 0.0f)
                outward = outward * -1.0f;
        } else {
            outward = CVector(0.0f, front ? 1.0f : -1.0f, 0.0f);
        }

        // Dedicated RGB nodes obey the same depth test as every other
        // native-light surface. The small normal offset below prevents
        // z-fighting without allowing the overlay to shine through bodywork.
        bool patchAdded = false;
        for (uint32_t triangleIndex : patch.triangleIndices) {
            if (triangleIndex >= mesh->triangles.size())
                continue;
            const GeometryTriangle& triangle = mesh->triangles[triangleIndex];
            if ((!isDedicatedNodePatch && triangle.materialIndex != patch.materialIndex) ||
                triangle.a >= mesh->vertices.size() ||
                triangle.b >= mesh->vertices.size() ||
                triangle.c >= mesh->vertices.size())
                continue;

            if (stats != nullptr) {
                ++stats->validTriangles;
                if (isDedicatedNodePatch)
                    ++stats->dedicatedTrianglesSubmitted;
                stats->submittedVertices += 3u;
                stats->submittedIndices += 3u;
            }
            if (vertices.size() + 3u > MAX_BATCH_VERTICES)
                flushBatch();

            const uint16_t sourceIndices[3] = {
                triangle.a, triangle.b, triangle.c
            };
            const NativeRgbSurfaceRegion* rotationRegion = nullptr;
            if (isDedicatedNodePatch &&
                triangleIndex < mesh->nativeRgbTriangleRegion.size()) {
                const uint32_t regionIndex =
                    mesh->nativeRgbTriangleRegion[triangleIndex];
                if (regionIndex < mesh->nativeRgbRegions.size())
                    rotationRegion = &mesh->nativeRgbRegions[regionIndex];
            }

            // Use each triangle's own geometric normal instead of one
            // averaged patch normal. Curved lamp housings can contain faces
            // with different directions; a single average may push some
            // triangles back into the body and make only part of a lamp show.
            const GeometryVertex& la = mesh->vehicleSpaceVertices[triangle.a];
            const GeometryVertex& lb = mesh->vehicleSpaceVertices[triangle.b];
            const GeometryVertex& lc = mesh->vehicleSpaceVertices[triangle.c];
            const CVector edge1(lb.x - la.x, lb.y - la.y, lb.z - la.z);
            const CVector edge2(lc.x - la.x, lc.y - la.y, lc.z - la.z);
            CVector triangleOutward(
                edge1.y * edge2.z - edge1.z * edge2.y,
                edge1.z * edge2.x - edge1.x * edge2.z,
                edge1.x * edge2.y - edge1.y * edge2.x
            );
            const float triangleNormalLength = std::sqrt(
                DotProduct(triangleOutward, triangleOutward)
            );
            if (triangleNormalLength > 0.0001f) {
                triangleOutward = triangleOutward * (1.0f / triangleNormalLength);
                const CVector triangleCenter(
                    (la.x + lb.x + lc.x) / 3.0f,
                    (la.y + lb.y + lc.y) / 3.0f,
                    (la.z + lb.z + lc.z) / 3.0f
                );
                if (DotProduct(triangleOutward, triangleCenter) < 0.0f)
                    triangleOutward = triangleOutward * -1.0f;
            } else {
                triangleOutward = outward;
            }

            for (uint16_t sourceIndex : sourceIndices) {
                const GeometryVertex& source = mesh->vertices[sourceIndex];
                const GeometryVertex& local = mesh->vehicleSpaceVertices[sourceIndex];
                CVector vehicleLocal(local.x, local.y, local.z);
                bool projectedToGlass = false;
                if (!isDedicatedNodePatch && glassProjectionPatch != nullptr && glassProjectionMesh != nullptr) {
                    CVector glassPoint;
                    if (ProjectToSurfacePatch(vehicleLocal, *glassProjectionPatch,
                            *glassProjectionMesh, glassPoint)) {
                        const CVector delta = glassPoint - vehicleLocal;
                        const float distanceSq = DotProduct(delta, delta);
                        // Keep projection strictly local to a lens-sized region.
                        if (distanceSq <= 0.80f * 0.80f) {
                            vehicleLocal = glassPoint;
                            projectedToGlass = true;
                        }
                    }
                }
                if (isDedicatedNodePatch && !interior) {
                    // Headlight/taillight surfaces can be adjusted independently.
                    const float widthScale = front
                        ? profile.nativeLights.headWidthScale
                        : profile.nativeLights.tailWidthScale;
                    const float heightScale = front
                        ? profile.nativeLights.headHeightScale
                        : profile.nativeLights.tailHeightScale;
                    const float surfaceOffset = front
                        ? profile.nativeLights.headSurfaceOffset
                        : profile.nativeLights.tailSurfaceOffset;
                    const GeometryVertex& scaleCenter =
                        rotationRegion != nullptr
                            ? rotationRegion->vehicleCenter : patch.centroid;
                    vehicleLocal.x = scaleCenter.x +
                        (vehicleLocal.x - scaleCenter.x) * widthScale;
                    vehicleLocal.z = scaleCenter.z +
                        (vehicleLocal.z - scaleCenter.z) * heightScale;

                    if (!projectedToGlass)
                        vehicleLocal += triangleOutward *
                            (NATIVE_RGB_SURFACE_OFFSET + surfaceOffset);
                } else if (isDedicatedNodePatch) {
                    // Interior DFF nodes use their authored size and position.
                    vehicleLocal += triangleOutward * NATIVE_RGB_SURFACE_OFFSET;
                } else if (!projectedToGlass) {
                    vehicleLocal += triangleOutward * NATIVE_RGB_SURFACE_OFFSET;
                }
                const CVector world = vehicleMatrix->TransformPoint(vehicleLocal);

                const NativeRgbColorMode colorMode=numberedGroup?numberedGroup->colorMode:(front?profile.nativeLights.headColorMode:(rear?profile.nativeLights.tailColorMode:profile.nativeLights.interiorColorMode));
                const LedColorDirection direction=numberedGroup?numberedGroup->direction:(front?profile.nativeLights.headDirection:(rear?profile.nativeLights.tailDirection:profile.nativeLights.interiorDirection));
                const float speed=numberedGroup?numberedGroup->speed:(front?profile.nativeLights.headSpeed:(rear?profile.nativeLights.tailSpeed:profile.nativeLights.interiorSpeed));
                const float saturation=numberedGroup?numberedGroup->saturation:(front?profile.nativeLights.headSaturation:(rear?profile.nativeLights.tailSaturation:profile.nativeLights.interiorSaturation));
                const uint8_t solidRed=numberedGroup?numberedGroup->red:(front?profile.nativeLights.headRed:(rear?profile.nativeLights.tailRed:profile.nativeLights.interiorRed));
                const uint8_t solidGreen=numberedGroup?numberedGroup->green:(front?profile.nativeLights.headGreen:(rear?profile.nativeLights.tailGreen:profile.nativeLights.interiorGreen));
                const uint8_t solidBlue=numberedGroup?numberedGroup->blue:(front?profile.nativeLights.headBlue:(rear?profile.nativeLights.tailBlue:profile.nativeLights.interiorBlue));
                const float minZ = patch.minBounds.z;
                const float depth = std::max(0.001f, patch.maxBounds.z - minZ);
                float position = 0.0f;
                switch (direction) {
                    case LedColorDirection::RightToLeft: position = 1.0f - (local.x - minX) / width; break;
                    case LedColorDirection::TopToBottom: position = 1.0f - (local.z - minZ) / depth; break;
                    case LedColorDirection::BottomToTop: position = (local.z - minZ) / depth; break;
                    case LedColorDirection::DiagonalDown: position = 0.5f * ((local.x - minX) / width + 1.0f - (local.z - minZ) / depth); break;
                    case LedColorDirection::DiagonalUp: position = 0.5f * ((local.x - minX) / width + (local.z - minZ) / depth); break;
                    case LedColorDirection::CenterOut: {
                        const float dx = std::fabs((local.x - minX) / width - 0.5f) * 2.0f;
                        const float dz = std::fabs((local.z - minZ) / depth - 0.5f) * 2.0f;
                        position = std::max(dx, dz); break;
                    }
                    case LedColorDirection::EdgeToCenter: {
                        const float dx = std::fabs((local.x - minX) / width - 0.5f) * 2.0f;
                        const float dz = std::fabs((local.z - minZ) / depth - 0.5f) * 2.0f;
                        position = 1.0f - std::max(dx, dz); break;
                    }
                    case LedColorDirection::FrontToBack:
                        // Use whole-vehicle Y bounds, not each lighting patch's
                        // local bounds; otherwise each separate lamp mesh restarts
                        // the rainbow and front-to-back becomes fragmented.
                        position = profile.nativeLights.frontAxisPositive
                            ? (vehicleMaxY - local.y) / std::max(0.001f, vehicleLength)
                            : (local.y - vehicleMinY) / std::max(0.001f, vehicleLength);
                        break;
                    case LedColorDirection::BackToFront:
                        position = profile.nativeLights.frontAxisPositive
                            ? (local.y - vehicleMinY) / std::max(0.001f, vehicleLength)
                            : (vehicleMaxY - local.y) / std::max(0.001f, vehicleLength);
                        break;
                    case LedColorDirection::RotateClockwise:
                    case LedColorDirection::RotateCounterClockwise:
                        position = rotationRegion != nullptr
                            ? GetNativeRgbPolarPosition(local, *rotationRegion)
                            : GetNativeRgbPolarPosition(local, NativeRgbSurfaceRegion{
                                patch.centroid, patch.normal, patch.centroid, patch.normal});
                        break;
                    case LedColorDirection::LeftToRight:
                    default: position = (local.x - minX) / width; break;
                }
                position = std::max(0.0f, std::min(1.0f, position));
                uint8_t red = solidRed, green = solidGreen, blue = solidBlue;
                if (colorMode == NativeRgbColorMode::Rainbow) {
                    float hue = position * 360.0f;
                    if (direction == LedColorDirection::RotateClockwise) {
                        // Positive hue drift makes a fixed colour travel clockwise.
                        hue += flowTime * speed;
                    } else if (direction == LedColorDirection::RotateCounterClockwise) {
                        hue -= flowTime * speed;
                    } else {
                        hue += std::fmod(flowTime * speed, 360.0f);
                    }
                    HSVtoRGB(hue, red, green, blue);
                    const float gray = static_cast<float>(red) * 0.299f + static_cast<float>(green) * 0.587f + static_cast<float>(blue) * 0.114f;
                    red = ClampColor(gray + (static_cast<float>(red) - gray) * saturation);
                    green = ClampColor(gray + (static_cast<float>(green) - gray) * saturation);
                    blue = ClampColor(gray + (static_cast<float>(blue) - gray) * saturation);
                    // Keep Native RGB rainbow vivid but avoid the over-bright,
                    // glossy look of full-value vertex colours on lamp meshes.
                    constexpr float NATIVE_RGB_RAINBOW_BRIGHTNESS = 0.78f;
                    red = ClampColor(static_cast<float>(red) * NATIVE_RGB_RAINBOW_BRIGHTNESS);
                    green = ClampColor(static_cast<float>(green) * NATIVE_RGB_RAINBOW_BRIGHTNESS);
                    blue = ClampColor(static_cast<float>(blue) * NATIVE_RGB_RAINBOW_BRIGHTNESS);
                }

                RwIm3DVertex vertex;
                SetVertex(vertex, world, red, green, blue, alpha);
                vertex.u = source.u;
                vertex.v = source.v;
                const RwImVertexIndex next =
                    static_cast<RwImVertexIndex>(vertices.size());
                vertices.push_back(vertex);
                indices.push_back(next);
            }
            if (isDedicatedNodePatch)
                ++batchDedicatedTriangles;
            patchAdded = true;
        }
        if (isDedicatedNodePatch) {
            if (patchAdded)
                ++batchPatchCount;
            flushBatch();
        }
        if (patchAdded) {
            if (!isDedicatedNodePatch)
                ++batchPatchCount;
        } else if (stats != nullptr) {
            // Count lighting patches that passed material/side filtering but
            // produced no valid triangle output. This keeps the on-device
            // diagnostic useful when a material group is empty or malformed.
            ++stats->emptyTriangleOutput;
        }
    }

    flushBatch();
    if (stats != nullptr)
        stats->renderedPatches += renderedPatches;
    return renderedPatches;
}
} // namespace


void ProfileRenderer::InvalidateEyeTextureCache() {
    for (EyeGpuTexturePair& pair : g_eyeGpuPairs)
        DestroyEyeGpuPair(pair);
    g_nextEyeGpuPair = 0;
}

uint32_t ProfileRenderer::RenderNativeLights(
    CVehicle* vehicle,
    const VehicleProfile& profile,
    uint32_t frameTimeMs,
    NativeLightRenderStats* stats
) {
    if (vehicle == nullptr || !profile.enabled ||
        (!profile.nativeLights.rgbHeadlightsEnabled &&
         !profile.nativeLights.rgbTaillightsEnabled &&
         !profile.nativeLights.rgbInteriorEnabled)) {
        return 0;
    }

    const std::vector<AtomicMesh>& meshes = VehicleGeometryReader::GetMeshes();
    const std::vector<SurfacePatch>& patches = VehicleGeometryReader::GetSurfacePatches();
    const auto& dedicatedNodes = VehicleGeometryReader::GetDedicatedRgbNodes();
    if (meshes.empty() || (patches.empty() && dedicatedNodes.empty()))
        return 0;

    return RenderNativeLightsBatched(
        vehicle, profile, meshes, patches, frameTimeMs, stats
    );
}

uint32_t ProfileRenderer::RenderVehicleProfile(
    CVehicle* vehicle,
    const VehicleProfile& profile,
    uint32_t frameTimeMs,
    const EffectSequenceStep* activeStep,
    const EffectSequenceStep* previousStep,
    float transitionProgress,
    EffectTransitionMode transitionMode,
    EffectTransitionDirection transitionDirection
) {
    if (vehicle == nullptr || !profile.enabled)
        return 0;

    uint32_t rendered = 0;

    // The caller supplies one frame timestamp shared with Native RGB.

    for (const LedPlacement& placement : profile.placements) {
        if (!placement.enabled || placement.effects.empty())
            continue;

        // During a sequence step change, draw the outgoing effect first
        // and fade the incoming effect over it. Both use the same frame clock.
        const bool isOutgoing = previousStep != nullptr &&
            previousStep->placementId == placement.id &&
            previousStep->effectIndex < placement.effects.size();
        const bool isIncoming = activeStep != nullptr &&
            activeStep->placementId == placement.id &&
            activeStep->effectIndex < placement.effects.size();
        if (isOutgoing || isIncoming) {
            // Repeating the same effect in adjacent sequence steps is not a
            // visual change. Draw it once at full opacity instead of blending
            // two identical passes, which would otherwise dim alpha layers.
            if (isOutgoing && isIncoming &&
                previousStep->effectIndex == activeStep->effectIndex) {
                const LedEffectConfig& effect =
                    placement.effects[activeStep->effectIndex];
                const MotionFrameState frame = BuildMotionFrameState(
                    effect, frameTimeMs,
                    GetPlacementMotionPlayback(placement),
                    placement.animationIntervalMs
                );
                if (RenderEffect(vehicle, placement, effect, frameTimeMs, frame))
                    ++rendered;
                continue;
            }

            const uint32_t transitionSeed =
                (static_cast<uint32_t>(profile.modelId) * 2654435761u) ^
                (activeStep->placementId * 2246822519u) ^
                (activeStep->effectIndex * 3266489917u);
            if (isOutgoing) {
                const LedEffectConfig& outgoing =
                    placement.effects[previousStep->effectIndex];
                const MotionFrameState outgoingFrame = BuildMotionFrameState(
                    outgoing, frameTimeMs,
                    GetPlacementMotionPlayback(placement),
                    placement.animationIntervalMs
                );
                if (RenderEffect(vehicle, placement, outgoing, frameTimeMs,
                        outgoingFrame, 1.0f, transitionMode,
                        transitionDirection, transitionProgress, false,
                        transitionSeed))
                    ++rendered;
            }
            if (isIncoming) {
                const LedEffectConfig& incoming =
                    placement.effects[activeStep->effectIndex];
                const MotionFrameState incomingFrame = BuildMotionFrameState(
                    incoming, frameTimeMs,
                    GetPlacementMotionPlayback(placement),
                    placement.animationIntervalMs
                );
                if (RenderEffect(vehicle, placement, incoming, frameTimeMs,
                        incomingFrame, 1.0f, transitionMode,
                        transitionDirection, transitionProgress, true,
                        transitionSeed))
                    ++rendered;
            }
            continue;
        }

        // Draw effect layers in stable ascending order without allocating
        // a temporary sort buffer in the per-frame render path.
        bool hasPreviousLayer = false;
        uint8_t previousLayerOrder = 0;
        size_t previousLayerIndex = 0;
        for (size_t layer = 0; layer < placement.effects.size(); ++layer) {
            size_t selectedIndex = placement.effects.size();
            uint8_t selectedOrder = 255;
            for (size_t candidate = 0; candidate < placement.effects.size(); ++candidate) {
                const uint8_t order = placement.effects[candidate].layerOrder;
                const bool followsPrevious = !hasPreviousLayer ||
                    order > previousLayerOrder ||
                    (order == previousLayerOrder && candidate > previousLayerIndex);
                if (!followsPrevious)
                    continue;
                if (selectedIndex == placement.effects.size() || order < selectedOrder) {
                    selectedIndex = candidate;
                    selectedOrder = order;
                }
            }
            if (selectedIndex == placement.effects.size())
                break;
            const LedEffectConfig& layerEffect = placement.effects[selectedIndex];
            const MotionFrameState layerMotionFrame = BuildMotionFrameState(
                layerEffect, frameTimeMs, GetPlacementMotionPlayback(placement),
                placement.animationIntervalMs
            );
            if (RenderEffect(vehicle, placement, layerEffect,
                    frameTimeMs, layerMotionFrame))
                ++rendered;
            hasPreviousLayer = true;
            previousLayerOrder = selectedOrder;
            previousLayerIndex = selectedIndex;
        }
    }

    return rendered;
}

bool ProfileRenderer::RenderSelectedEffect(
    CVehicle* vehicle,
    const VehicleProfile& profile,
    uint32_t placementId,
    uint32_t effectIndex
) {
    if (vehicle == nullptr || !profile.enabled)
        return false;

    for (const LedPlacement& placement : profile.placements) {
        if (placement.id != placementId)
            continue;
        if (!placement.enabled)
            return false;

        if (effectIndex >= placement.effects.size())
            return false;

        const uint32_t motionTimeMs = CTimer::GetTimeMS();
        const MotionFrameState motionFrame = BuildMotionFrameState(
            placement.effects[effectIndex], motionTimeMs,
            GetPlacementMotionPlayback(placement),
            placement.animationIntervalMs
        );
        return RenderEffect(
            vehicle,
            placement,
            placement.effects[effectIndex],
            motionTimeMs,
            motionFrame
        );
    }

    return false;
}

}
