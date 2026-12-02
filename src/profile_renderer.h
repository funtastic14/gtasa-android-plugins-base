
#pragma once

#include <cstdint>

#include <plugin-sdk/game_sa/entity/Vehicle.h>

#include "vehicle_profile.h"

namespace VLS {

struct NativeLightRenderStats {
    uint32_t dedicatedNodeCount = 0;
    uint32_t dedicatedMeshesReady = 0;
    uint32_t dedicatedNodePatches = 0;
    uint32_t dedicatedTrianglesSubmitted = 0;
    uint32_t dedicatedTrianglesDrawn = 0;
    uint32_t dedicatedTransformFailed = 0;
    uint32_t dedicatedDrawFailed = 0;
    uint32_t lightingPatches = 0;
    uint32_t frontPatches = 0;
    uint32_t rearPatches = 0;
    uint32_t unclassifiedSidePatches = 0;
    uint32_t sideDisabled = 0;
    uint32_t missingMesh = 0;
    uint32_t invalidGeometry = 0;
    uint32_t missingVehicleMatrix = 0;
    uint32_t emptyTriangleOutput = 0;
    uint32_t transformFailed = 0;
    uint32_t drawFailed = 0;
    uint32_t renderedPatches = 0;
    uint32_t submittedVertices = 0;
    uint32_t submittedIndices = 0;
    uint32_t validTriangles = 0;
    uint32_t alpha = 0;
};

class ProfileRenderer {
public:
    static uint32_t RenderVehicleProfile(
        CVehicle* vehicle,
        const VehicleProfile& profile,
        uint32_t frameTimeMs,
        const EffectSequenceStep* activeStep = nullptr,
        const EffectSequenceStep* previousStep = nullptr,
        float transitionProgress = 1.0f,
        EffectTransitionMode transitionMode = EffectTransitionMode::Crossfade,
        EffectTransitionDirection transitionDirection = EffectTransitionDirection::LeftToRight
    );

    static bool RenderSelectedEffect(
        CVehicle* vehicle,
        const VehicleProfile& profile,
        uint32_t placementId,
        uint32_t effectIndex
    );

    static void InvalidateEyeTextureCache();

    static uint32_t RenderNativeLights(
        CVehicle* vehicle,
        const VehicleProfile& profile,
        uint32_t frameTimeMs,
        NativeLightRenderStats* stats = nullptr
    );
};

}
