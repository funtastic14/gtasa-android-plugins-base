
#include "logic.h"

#include "vehicle_manager.h"
#include "vehicle_profile_manager.h"
#include "profile_storage.h"
#include "profile_sequence_runtime.h"
#include "profile_renderer.h"
#include "vehicle_geometry_reader.h"
#include "vehicle_light_engine.h"
#include "native_rgb_texture_manager.h"
#include "animation_controller.h"
#include "vehicle_profile.h"
#include "matrix_animation_engine.h"

#include <mod/amlmod.h>
#include <mod/config.h>
#include <mod/logger.h>

#include <plugin-sdk/game_sa/Events.h>
#include <plugin-sdk/game_sa/base/Timer.h>
#include <plugin-sdk/game_sa/engine/MenuManager.h>
#include <plugin-sdk/renderware/imgui/imgui_impl_renderware.h>

#include <algorithm>
#include <array>
#include <unordered_set>
#include <unordered_map>
#include <vector>
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <cstdio>
#include <string>

namespace Logic {

static bool g_enabled = true;
static bool g_editorOpen = false;
static bool g_imguiInitialized = false;
static float g_uiOpacityPercent = 100.0f;
static float g_imguiWindowRed = 0.025f;
static float g_imguiWindowGreen = 0.045f;
static float g_imguiWindowBlue = 0.075f;
static float g_imguiMenuRed = 0.045f;
static float g_imguiMenuGreen = 0.22f;
static float g_imguiMenuBlue = 0.30f;
static ConfigEntry* g_pImguiMenuRed = nullptr;
static ConfigEntry* g_pImguiMenuGreen = nullptr;
static ConfigEntry* g_pImguiMenuBlue = nullptr;
static ConfigEntry* g_pImguiWindowRed = nullptr;
static ConfigEntry* g_pImguiWindowGreen = nullptr;
static ConfigEntry* g_pImguiWindowBlue = nullptr;

static ConfigEntry* g_pVLSWindowPosX = nullptr;
static ConfigEntry* g_pVLSWindowPosY = nullptr;
static ConfigEntry* g_pVLSWindowWidth = nullptr;
static ConfigEntry* g_pVLSWindowHeight = nullptr;

// Keep the editor window stationary while its own X slider is being dragged.
// The slider's live value is persisted separately and applied after release.
static bool g_vlsWindowXSliderActive = false;
static bool g_vlsWindowXAppliedValid = false;
static float g_vlsWindowXApplied = 0.0f;

static void EnsureVLSWindowConfig() {
    if (!cfg) return;
    if (!g_pVLSWindowPosX) g_pVLSWindowPosX = cfg->Bind("VLSWindowPosX", -1.0f, "VehicleLEDSystem");
    if (!g_pVLSWindowPosY) g_pVLSWindowPosY = cfg->Bind("VLSWindowPosY", -1.0f, "VehicleLEDSystem");
    if (!g_pVLSWindowWidth) g_pVLSWindowWidth = cfg->Bind("VLSWindowWidth", 460.0f, "VehicleLEDSystem");
    if (!g_pVLSWindowHeight) g_pVLSWindowHeight = cfg->Bind("VLSWindowHeight", 580.0f, "VehicleLEDSystem");
    if (!g_pImguiWindowRed) g_pImguiWindowRed = cfg->Bind("ImGuiWindowRed", 0.025f, "VehicleLEDSystem");
    if (!g_pImguiWindowGreen) g_pImguiWindowGreen = cfg->Bind("ImGuiWindowGreen", 0.045f, "VehicleLEDSystem");
    if (!g_pImguiWindowBlue) g_pImguiWindowBlue = cfg->Bind("ImGuiWindowBlue", 0.075f, "VehicleLEDSystem");
    if (!g_pImguiMenuRed) g_pImguiMenuRed = cfg->Bind("ImGuiMenuRed", 0.045f, "VehicleLEDSystem");
    if (!g_pImguiMenuGreen) g_pImguiMenuGreen = cfg->Bind("ImGuiMenuGreen", 0.22f, "VehicleLEDSystem");
    if (!g_pImguiMenuBlue) g_pImguiMenuBlue = cfg->Bind("ImGuiMenuBlue", 0.30f, "VehicleLEDSystem");
    g_imguiMenuRed = std::clamp(g_pImguiMenuRed->GetFloat(), 0.0f, 1.0f);
    g_imguiMenuGreen = std::clamp(g_pImguiMenuGreen->GetFloat(), 0.0f, 1.0f);
    g_imguiMenuBlue = std::clamp(g_pImguiMenuBlue->GetFloat(), 0.0f, 1.0f);
    g_imguiWindowRed = std::clamp(g_pImguiWindowRed->GetFloat(), 0.0f, 1.0f);
    g_imguiWindowGreen = std::clamp(g_pImguiWindowGreen->GetFloat(), 0.0f, 1.0f);
    g_imguiWindowBlue = std::clamp(g_pImguiWindowBlue->GetFloat(), 0.0f, 1.0f);
}

static int g_brightness = 100;
static float g_animationSpeed = 1.0f;

static int g_selectedPixel = 0;
static int g_selectedPlacement = 0;
static int g_selectedEffect = 0;
static uint32_t g_effectEditorPlacementId = 0;
static int g_editorPage = 0;
static int g_adjustmentScaleMode = 1;
static const char* g_adjustmentScaleNames[] = {"Very Fine", "Normal", "Fast", "Very Fast"};
static const float g_adjustmentScaleValues[] = {0.1f, 1.0f, 5.0f, 20.0f};
static char g_runningTextBuffer[129] = {};
static char g_runningFontBuffer[33] = {};
static char g_runningTextureBuffer[33] = {};
static const VLS::LedEffectConfig* g_runningTextBufferEffect = nullptr;
static const VLS::LedEffectConfig* g_runningFontBufferEffect = nullptr;
static const VLS::LedEffectConfig* g_runningTextureBufferEffect = nullptr;
static bool g_runningTextureCustomSelection = false;
static bool g_runningTextKeyboardOpen = false;

static VLS::VehicleManager g_vehicleManager;
static VLS::VehicleProfileManager g_profileManager;
static VLS::ProfileSequenceRuntime g_sequenceRuntime;
static VLS::AnimationController g_animationController; // Legacy controller.
static std::unordered_map<uint32_t, VLS::AnimationController> g_placementControllers;

static VLS::AnimationMode g_animationMode =
    VLS::AnimationMode::Manual;

static uint32_t g_animationIntervalMs = 3000;

static const VLS::VehicleProfile* g_currentProfile = nullptr;

static int g_lastLoggedModelId = -2;
static bool g_sequenceSelectionAttempted = false;

static std::unordered_set<int> g_profileLoadAttempted;
static std::unordered_set<int> g_pendingProfileLoads;

static std::vector<CVehicle*> g_frameVehicles;
static std::unordered_set<CVehicle*> g_frameVehicleSet;

static constexpr uint32_t MAX_MATRIX_PIXELS = 4096;

// ---------------------------------------------------------
// Vehicle geometry scan state
// ---------------------------------------------------------

static CVehicle* g_geometryScanVehicle = nullptr;
static int g_geometryScanModelId = -1;
static bool g_geometryScanSucceeded = false;
static bool g_geometryScanAttemptComplete = false;
static bool g_geometryScanClumpUnavailable = false;
static uintptr_t g_geometryScanClumpIdentity = 0;
static bool g_geometryScanDiagnosticLogged = false;
static bool g_nativeRgbRenderDiagnosticLogged = false;
// Detailed diagnostic files are opt-in; routine gameplay should not recreate them.
static constexpr bool ENABLE_AUTOMATIC_DIAGNOSTIC_FILES = false;

// Temporary UI/lifecycle diagnostics. Throttled to avoid per-frame log spam.
static uint32_t g_uiDiagLastPeriodicMs = 0;
static uint32_t g_uiDiagRenderFrames = 0;
static uint32_t g_uiDiagRwInitCount = 0;
static uint32_t g_uiDiagShutdownCount = 0;
static bool g_uiDiagLastEditorOpen = false;
static bool g_uiDiagLastImguiInitialized = false;
static int g_uiDiagLastProfileModel = -999;
static const VLS::VehicleProfile* g_uiDiagLastProfile = nullptr;
static unsigned int g_uiDiagLastPlacementCount = 0;
static bool g_uiDiagLastProfileBlocked = false;

static void LogVLSUiDiagnostic(const char* stage, int modelId = -999,
                               const VLS::VehicleProfile* profile = nullptr) {
    const uint32_t now = CTimer::GetTimeMS();
    logger->Info(
        "[VLS-UI-DIAG] stage=%s time=%u frame=%u rwInit=%u shutdown=%u "
        "imgui=%d editor=%d model=%d profile=%p placements=%u blocked=%d",
        stage, now, g_uiDiagRenderFrames, g_uiDiagRwInitCount,
        g_uiDiagShutdownCount, g_imguiInitialized ? 1 : 0,
        g_editorOpen ? 1 : 0, modelId, static_cast<const void*>(profile),
        profile ? static_cast<unsigned int>(profile->placements.size()) : 0u,
        modelId >= 0 && g_profileManager.IsLoadBlocked(modelId) ? 1 : 0
    );
}



// ---------------------------------------------------------
// Profile helpers
// ---------------------------------------------------------

static void ResetSequenceRuntime() {
    g_sequenceRuntime.Stop();
    g_sequenceSelectionAttempted = false;
}

static void ResetAnimationRuntime() {
    ResetSequenceRuntime();
    g_animationController.Reset();
    g_animationController.SetMode(g_animationMode);
    g_placementControllers.clear();
}

static void EnsureProfileLoaded(int modelId, bool retryBlocked = false) {
    if (modelId < 0)
        return;

    if (retryBlocked && g_profileManager.IsLoadBlocked(modelId))
        g_profileLoadAttempted.erase(modelId);

    if (g_profileManager.IsLoadBlocked(modelId) && !retryBlocked)
        return;

    if (!g_profileLoadAttempted.insert(modelId).second)
        return;

    const VLS::ProfileLoadResult result =
        g_profileManager.LoadDetailed(modelId);

    if (result == VLS::ProfileLoadResult::Loaded) {
        logger->Info("Vehicle profile loaded: Model ID %d", modelId);
    } else if (result == VLS::ProfileLoadResult::Missing) {
        logger->Info("No saved profile for model ID %d; a new profile may be created.", modelId);
    } else {
        logger->Info("Profile load ERROR for model ID %d; editing and saving are blocked to protect existing data.", modelId);
    }
}

static void ProcessPendingProfileLoads() {
    for (const int modelId : g_pendingProfileLoads)
        EnsureProfileLoaded(modelId);

    g_pendingProfileLoads.clear();
}

static VLS::VehicleProfile* EnsureEditorProfile(int modelId) {
    if (modelId < 0)
        return nullptr;

    // Retry a blocked persisted profile when the editor is explicitly opened.
    EnsureProfileLoaded(modelId, true);

    // Keep the editor and live VLS runtime available even if an existing file
    // cannot be read. GetOrCreate is memory-only in this case: MarkDirty and
    // Save are rejected by VehicleProfileManager while the load remains blocked,
    // so the unreadable on-disk profile is never overwritten.
    VLS::VehicleProfile* profile =
        g_profileManager.Find(modelId);

    if (profile == nullptr)
        profile = &g_profileManager.GetOrCreate(modelId);

    if (profile->placements.empty()) {
        VLS::LedPlacement placement;

        placement.id = 1;
        placement.zone = VLS::LedZone::Windshield;

        placement.transform.x = 0.0f;
        placement.transform.y = 0.0f;
        placement.transform.z = 0.0f;

        placement.transform.rotationX = 0.0f;
        placement.transform.rotationY = 0.0f;
        placement.transform.rotationZ = 0.0f;

        placement.transform.width = 2.5f;
        placement.transform.height = 0.18f;

        VLS::LedEffectConfig effect;

        effect.type = VLS::LedEffectType::RunningLED;
        effect.enabled = true;

        effect.red = 0;
        effect.green = 180;
        effect.blue = 255;

        effect.brightness = 1.0f;
        effect.speed = 1.0f;

        placement.effects.push_back(effect);
        profile->placements.push_back(placement);

        g_profileManager.MarkDirty(modelId);
    }

    VLS::LedPlacement& placement =
        profile->placements[0];

    if (placement.effects.empty()) {
        VLS::LedEffectConfig effect;

        effect.type = VLS::LedEffectType::RunningLED;
        effect.enabled = true;

        effect.red = 0;
        effect.green = 180;
        effect.blue = 255;

        effect.brightness = 1.0f;
        effect.speed = 1.0f;

        placement.effects.push_back(effect);
        g_profileManager.MarkDirty(modelId);
    }

    return profile;
}


// ---------------------------------------------------------
// Matrix helpers
// ---------------------------------------------------------

static bool SyncMatrixPixels(
    VLS::LedEffectConfig& effect
) {
    VLS::LedMatrixConfig& matrix = effect.matrix;

    if (matrix.columns == 0 || matrix.rows == 0)
        return false;

    uint32_t count =
        static_cast<uint32_t>(matrix.columns) *
        static_cast<uint32_t>(matrix.rows);

    if (count == 0 || count > MAX_MATRIX_PIXELS)
        return false;

    const size_t oldSize = matrix.pixels.size();

    if (oldSize == count)
        return true;

    matrix.pixels.resize(count);

    for (size_t i = oldSize; i < matrix.pixels.size(); ++i) {
        VLS::LedMatrixPixel& pixel = matrix.pixels[i];

        pixel.enabled = true;
        pixel.direction = VLS::LedDirection::LeftToRight;
        pixel.customAngle = 0.0f;

        pixel.red = effect.red;
        pixel.green = effect.green;
        pixel.blue = effect.blue;

        pixel.brightness = 1.0f;
        pixel.speed = 1.0f;
    }

    return true;
}


// ---------------------------------------------------------
// ImGui definitions
// ---------------------------------------------------------

static const char* g_patternNames[] = {
    "Running LED",
    "Running Text",
    "RGB",
    "Strobo Wave",
    "Strobo Eyes"
};

static const VLS::LedEffectType g_patternTypes[] = {
    VLS::LedEffectType::RunningLED,
    VLS::LedEffectType::RunningText,
    VLS::LedEffectType::RGB,
    VLS::LedEffectType::StroboWave,
    VLS::LedEffectType::StroboEyes
};

static const char* g_zoneNames[] = {
    "Front Windshield",
    "Exterior Body",
    "Headlight",
    "Taillight",
    "Interior",
    "Front Up Windshield",
    "Roof"
};

static const VLS::LedZone g_zoneTypes[] = {
    VLS::LedZone::Windshield,
    VLS::LedZone::ExteriorBody,
    VLS::LedZone::Headlight,
    VLS::LedZone::Taillight,
    VLS::LedZone::Interior,
    VLS::LedZone::FrontUpWindshield,
    VLS::LedZone::Roof
};

static const char* g_directionNames[] = {
    "Left to Right",
    "Right to Left",
    "Top to Bottom",
    "Bottom to Top",
    "Custom Angle"
};

static const VLS::LedDirection g_directionTypes[] = {
    VLS::LedDirection::LeftToRight,
    VLS::LedDirection::RightToLeft,
    VLS::LedDirection::TopToBottom,
    VLS::LedDirection::BottomToTop,
    VLS::LedDirection::CustomAngle
};

static const char* g_animationModeNames[] = {
    "Manual",
    "Automatic Motion",
    "Random Motion",
    "Sequential Motion",
    "Custom Motion (Reserved)"
};

static const VLS::AnimationMode g_animationModeTypes[] = {
    VLS::AnimationMode::Manual,
    VLS::AnimationMode::Automatic,
    VLS::AnimationMode::Random,
    VLS::AnimationMode::Sequential,
    VLS::AnimationMode::Custom
};

static int GetPatternIndex(VLS::LedEffectType type) {
    for (int i = 0; i < 5; ++i) {
        if (g_patternTypes[i] == type)
            return i;
    }

    return 0;
}

static int GetZoneIndex(VLS::LedZone zone) {
    for (int i = 0; i < 7; ++i) {
        if (g_zoneTypes[i] == zone)
            return i;
    }

    return 0;
}

static int GetDirectionIndex(VLS::LedDirection direction) {
    for (int i = 0; i < 5; ++i) {
        if (g_directionTypes[i] == direction)
            return i;
    }

    return 0;
}

static int GetAnimationModeIndex(VLS::AnimationMode mode) {
    for (int i = 0; i < 5; ++i) {
        if (g_animationModeTypes[i] == mode)
            return i;
    }

    return 0;
}

static bool DrawMotionPatternSelector(
    const char* familyLabel,
    const char* variantLabel,
    VLS::LedMotionPattern& selectedPattern,
    const char* const* patternNames,
    int patternCount
) {
    static const char* familyNames[] = {
        "Directional", "Zoom / Fade", "Wave / Flow", "Collision / Burst",
        "Radial / Orbit", "Ladder / Segmented", "Legacy / Retired",
        "Progressive / Pixel", "Laser / Scanner", "Special Effects", "New Motion Patterns"
    };
    const auto isUnavailablePattern = [](VLS::LedMotionPattern pattern) {
        switch (pattern) {
        case VLS::LedMotionPattern::FadeIn:
        case VLS::LedMotionPattern::FadeOut:
        case VLS::LedMotionPattern::LaserWeld:
        case VLS::LedMotionPattern::FlameFlicker:
        case VLS::LedMotionPattern::AccumulateLeftToRight:
        case VLS::LedMotionPattern::AccumulateRightToLeft:
        case VLS::LedMotionPattern::AccumulateCenterOut:
        case VLS::LedMotionPattern::AccumulateEdgesToCenter:
        case VLS::LedMotionPattern::TetrisDrop:
        case VLS::LedMotionPattern::CellularPulse:
        case VLS::LedMotionPattern::Heartbeat:
        case VLS::LedMotionPattern::PrismPulse:
        case VLS::LedMotionPattern::TriangleConverge:
        case VLS::LedMotionPattern::CometOrbit:
        case VLS::LedMotionPattern::TwinStreamSerpentine:
        case VLS::LedMotionPattern::QuadStreamSerpentine:
        case VLS::LedMotionPattern::TwinStreamCurvedPull:
        case VLS::LedMotionPattern::QuadStreamCurvedPull:
        case VLS::LedMotionPattern::ChevronCascade:
        case VLS::LedMotionPattern::ChevronDoubleRunner:
        case VLS::LedMotionPattern::ChevronTripleRunner:
        case VLS::LedMotionPattern::ChevronDoubleOpposingPair:
        case VLS::LedMotionPattern::ChevronTripleOpposingPair:
        case VLS::LedMotionPattern::ChevronFadeTrail:
        case VLS::LedMotionPattern::ChevronDelayedCascade:
        case VLS::LedMotionPattern::ChevronSpiralVortex:
        case VLS::LedMotionPattern::ChevronTeleportBurst:
        case VLS::LedMotionPattern::Rolling:
        case VLS::LedMotionPattern::AlternateRows:
        case VLS::LedMotionPattern::AlternateColumns:
        case VLS::LedMotionPattern::MultiAxisCenterBurst:
        case VLS::LedMotionPattern::MirrorDiagonalDiverge:
        case VLS::LedMotionPattern::WSlide:
        case VLS::LedMotionPattern::WScroll:
        case VLS::LedMotionPattern::WMirror:
        case VLS::LedMotionPattern::BracketSlide:
        case VLS::LedMotionPattern::BracketScroll:
        case VLS::LedMotionPattern::BracketMirror:
        case VLS::LedMotionPattern::FrameSlide:
        case VLS::LedMotionPattern::FrameScroll:
        case VLS::LedMotionPattern::FrameMirror:
        case VLS::LedMotionPattern::DiamondSlide:
        case VLS::LedMotionPattern::DiamondScroll:
        case VLS::LedMotionPattern::DiamondMirror:
        case VLS::LedMotionPattern::RetiredAdvancedMotionSlot:
        // Keep patterns hidden until their individual geometry evaluators land.
            return true;
        default:
            return false;
        }
    };
    const bool sanitizedSelection = isUnavailablePattern(selectedPattern);
    if (sanitizedSelection)
        selectedPattern = VLS::LedMotionPattern::LeftToRight;
    // Stable enum IDs are intentionally retained. This table changes only
    // how existing patterns are grouped in the editor; saved profiles and
    // renderer dispatch continue using the original LedMotionPattern values.
    static const uint8_t familyForPattern[] = {
        0,0,0,0,1,1,1,1,9,2,2,2,2,2,9,9,2,4,4,4,8,8,0,0,0,0,0,3,3,3,
        3,3,3,3,0,0,2,3,3,0,0,3,0,3,3,4,4,8,8,8,9,2,9,9,2,4,2,4,0,1,
        1,1,1,4,4,5,5,5,3,2,1,7,7,7,7,7,7,7,7,7,7,7,7,7,5,5,5,5,5,
        5,5,5,2,2,2,2,2,2,2,4,4,3,2,2,2,2,2,2,2,2,2,9,3,3,6,6,6,6,
        6,6,6,4,4,4,4,2,2,2,2,4,6
        ,3,4,9,9,7,4,2,9,9,9,9,9,9
    };
    const auto patternFamily = [&](int index) -> int {
        switch (index) {
        case static_cast<int>(VLS::LedMotionPattern::LadderSweepPulse):
        case static_cast<int>(VLS::LedMotionPattern::LadderSweep):
        case static_cast<int>(VLS::LedMotionPattern::LadderSweepReverse):
        case static_cast<int>(VLS::LedMotionPattern::LadderSweepCenterOut):
        case static_cast<int>(VLS::LedMotionPattern::LadderSweepCenterIn):
        case static_cast<int>(VLS::LedMotionPattern::LadderSweepDoubleRunner):
        case static_cast<int>(VLS::LedMotionPattern::LadderSweepDiagonal):
        case static_cast<int>(VLS::LedMotionPattern::LadderSweepVertical):
        case static_cast<int>(VLS::LedMotionPattern::LadderSweepAlternating):
            return 5;
        case static_cast<int>(VLS::LedMotionPattern::SinglePanelFlutterWave):
        case static_cast<int>(VLS::LedMotionPattern::PairPanelFlutterWave):
        case static_cast<int>(VLS::LedMotionPattern::PrismKaleidoMatrix):
        case static_cast<int>(VLS::LedMotionPattern::MirrorFacetCascade):
        case static_cast<int>(VLS::LedMotionPattern::InfiniteMirrorRecursion):
        case static_cast<int>(VLS::LedMotionPattern::KaleidoMirrorFolding):
        case static_cast<int>(VLS::LedMotionPattern::HolographicTessellation):
        case static_cast<int>(VLS::LedMotionPattern::GeometricFractalBloom):
        case static_cast<int>(VLS::LedMotionPattern::TwinCrescentSweep):
        case static_cast<int>(VLS::LedMotionPattern::SpiralFreeMirrorFlip):
        case static_cast<int>(VLS::LedMotionPattern::DiamondChainRelay):
        case static_cast<int>(VLS::LedMotionPattern::ShutterBloom):
        case static_cast<int>(VLS::LedMotionPattern::WaveformBridge):
        case static_cast<int>(VLS::LedMotionPattern::WSlide):
        case static_cast<int>(VLS::LedMotionPattern::WScroll):
        case static_cast<int>(VLS::LedMotionPattern::WWipe):
        case static_cast<int>(VLS::LedMotionPattern::WMirror):
        case static_cast<int>(VLS::LedMotionPattern::BracketSlide):
        case static_cast<int>(VLS::LedMotionPattern::BracketScroll):
        case static_cast<int>(VLS::LedMotionPattern::BracketWipe):
        case static_cast<int>(VLS::LedMotionPattern::BracketMirror):
        case static_cast<int>(VLS::LedMotionPattern::FrameSlide):
        case static_cast<int>(VLS::LedMotionPattern::FrameScroll):
        case static_cast<int>(VLS::LedMotionPattern::FrameWipe):
        case static_cast<int>(VLS::LedMotionPattern::FrameMirror):
        case static_cast<int>(VLS::LedMotionPattern::DiamondSlide):
        case static_cast<int>(VLS::LedMotionPattern::DiamondScroll):
        case static_cast<int>(VLS::LedMotionPattern::DiamondWipe):
        case static_cast<int>(VLS::LedMotionPattern::DiamondMirror):
        case static_cast<int>(VLS::LedMotionPattern::DiamondRipple):
        case static_cast<int>(VLS::LedMotionPattern::WRipple):
        case static_cast<int>(VLS::LedMotionPattern::RippleTopHalfCircle):
        case static_cast<int>(VLS::LedMotionPattern::RippleBottomHalfCircle):
        case static_cast<int>(VLS::LedMotionPattern::RippleLeftHalfCircle):
        case static_cast<int>(VLS::LedMotionPattern::RippleRightHalfCircle):
        case static_cast<int>(VLS::LedMotionPattern::RocketWipe):
        case static_cast<int>(VLS::LedMotionPattern::RocketBounce):
        case static_cast<int>(VLS::LedMotionPattern::RocketChase):
        case static_cast<int>(VLS::LedMotionPattern::RocketConvoy):
        case static_cast<int>(VLS::LedMotionPattern::MultiSourceRipple):
        case static_cast<int>(VLS::LedMotionPattern::RectangularRipple):
        case static_cast<int>(VLS::LedMotionPattern::DiagonalInterference):
        case static_cast<int>(VLS::LedMotionPattern::ParallelRippleTrain):
        case static_cast<int>(VLS::LedMotionPattern::CrossRipple):
        case static_cast<int>(VLS::LedMotionPattern::BoundaryReboundRipple):
        case static_cast<int>(VLS::LedMotionPattern::CascadingRippleField):
        case static_cast<int>(VLS::LedMotionPattern::AccordionFold):
        case static_cast<int>(VLS::LedMotionPattern::BookFold):
        case static_cast<int>(VLS::LedMotionPattern::DiagonalHingeFold):
        case static_cast<int>(VLS::LedMotionPattern::AlternatingTileFold):
        case static_cast<int>(VLS::LedMotionPattern::ZipperFold):
        case static_cast<int>(VLS::LedMotionPattern::PleatedFold):
        case static_cast<int>(VLS::LedMotionPattern::RibbonSweepTransit):
        case static_cast<int>(VLS::LedMotionPattern::SineCrossingCurrents):
        case static_cast<int>(VLS::LedMotionPattern::PixelStaircaseMarch):
        case static_cast<int>(VLS::LedMotionPattern::OrbitBeaconRelay):
        case static_cast<int>(VLS::LedMotionPattern::TwinGatePassage):
        case static_cast<int>(VLS::LedMotionPattern::DiagonalFlipCurrent):
            return 10;
        default:
            return index >= 0 && index < IM_ARRAYSIZE(familyForPattern)
                ? familyForPattern[index] : 9;
        }
    };
    static std::vector<const char*> variantNames;
    static std::vector<VLS::LedMotionPattern> variantPatterns;
    if (variantNames.capacity() < 140) variantNames.reserve(140);
    if (variantPatterns.capacity() < 140) variantPatterns.reserve(140);

    const int rawPattern = static_cast<int>(selectedPattern);
    int family = rawPattern >= 0 && rawPattern < patternCount
        ? patternFamily(rawPattern) : 9;
    const bool familyChanged =
        ImGui::Combo(familyLabel, &family, familyNames, IM_ARRAYSIZE(familyNames));
    if (familyChanged) {
        for (int i = 0; i < patternCount; ++i) {
            const VLS::LedMotionPattern candidate =
                static_cast<VLS::LedMotionPattern>(i);
            if (patternFamily(i) == family && !isUnavailablePattern(candidate)) {
                selectedPattern = candidate;
                break;
            }
        }
    }

    variantNames.clear();
    variantPatterns.clear();
    int selectedVariant = 0;
    for (int i = 0; i < patternCount; ++i) {
        const VLS::LedMotionPattern candidate =
            static_cast<VLS::LedMotionPattern>(i);
        if (patternFamily(i) != family || isUnavailablePattern(candidate))
            continue;
        if (i >= 0 && i < patternCount)
            variantNames.push_back(patternNames[i]);
        variantPatterns.push_back(candidate);
        if (candidate == selectedPattern)
            selectedVariant = static_cast<int>(variantPatterns.size()) - 1;
    }
    if (variantPatterns.empty())
        return familyChanged;
    if (ImGui::Combo(variantLabel, &selectedVariant, variantNames.data(),
                     static_cast<int>(variantNames.size()))) {
        selectedVariant = std::max(0, std::min(
            selectedVariant, static_cast<int>(variantPatterns.size()) - 1));
        selectedPattern = variantPatterns[static_cast<size_t>(selectedVariant)];
        return true;
    }
    return familyChanged || sanitizedSelection;
}


// ---------------------------------------------------------
// Animation controller helpers
// ---------------------------------------------------------

static void SetAnimationMode(VLS::AnimationMode mode) {
    if (g_animationMode == mode)
        return;

    g_animationMode = mode;

    g_animationController.SetMode(mode);
    g_animationController.SetIntervalMs(
        g_animationIntervalMs
    );

    ResetSequenceRuntime();

    logger->Info(
        "VLS animation mode changed: %d",
        static_cast<int>(mode)
    );
}

static void UpdateAnimationController() {
    if (g_currentProfile == nullptr)
        return;
    const uint32_t nowMs = CTimer::GetTimeMS();
    for (const VLS::LedPlacement& placement : g_currentProfile->placements) {
        auto inserted = g_placementControllers.emplace(placement.id, VLS::AnimationController());
        VLS::AnimationController& controller = inserted.first->second;
        if (inserted.second)
            controller.SetRandomSeed(static_cast<uint32_t>(g_currentProfile->modelId * 2654435761u) ^ (placement.id * 2246822519u));
        controller.SetMode(static_cast<VLS::AnimationMode>(placement.animationMode));
        controller.SetIntervalMs(placement.animationIntervalMs);
        controller.SetManualSelection(placement.id, placement.activeEffectIndex);
        controller.Update(placement, nowMs);
    }
}


// ---------------------------------------------------------
// ImGui launcher and editor
// ---------------------------------------------------------

static bool DrawSpacedFloatControl(
    const char* label, float* value, float minValue, float maxValue, float step
) {
    bool changed = false;
    const int scaleMode = g_adjustmentScaleMode < 0 ? 0 :
        (g_adjustmentScaleMode > 3 ? 3 : g_adjustmentScaleMode);
    step *= g_adjustmentScaleValues[scaleMode];
    ImGui::PushID(label);
    ImGui::Text("%s", label);
    ImGui::SameLine();
    if (ImGui::Button("-", ImVec2(76.0f, 40.0f))) {
        *value -= step;
        if (*value < minValue) *value = minValue;
        changed = true;
    }
    ImGui::SameLine();
    ImGui::Text("%.3f", *value);
    ImGui::SameLine();
    if (ImGui::Button("+", ImVec2(76.0f, 40.0f))) {
        *value += step;
        if (*value > maxValue) *value = maxValue;
        changed = true;
    }
    ImGui::PopID();
    ImGui::Dummy(ImVec2(0.0f, 7.0f));
    return changed;
}

static bool g_touchKeyboardUppercase = false;

static void DrawTouchKeyboard(
    char* buffer,
    size_t capacity,
    std::string& destination,
    bool& changed
) {
    if (!buffer || capacity == 0)
        return;

    ImGui::Separator();
    ImGui::TextWrapped("VLS Virtual Keyboard - tap keys to enter text.");
    const char* rows[] = {"qwertyuiop", "asdfghjkl", "zxcvbnm", "1234567890"};
    const float keyWidth = 32.0f;
    for (const char* row : rows) {
        for (const char* key = row; *key; ++key) {
            char label[2] = {
                static_cast<char>(g_touchKeyboardUppercase
                    ? (*key >= 'a' && *key <= 'z' ? *key - 'a' + 'A' : *key)
                    : *key),
                '\0'
            };
            if (ImGui::Button(label, ImVec2(keyWidth, 38.0f))) {
                const size_t len = std::strlen(buffer);
                if (len + 1 < capacity) {
                    buffer[len] = label[0];
                    buffer[len + 1] = '\0';
                    destination = buffer;
                    changed = true;
                }
            }
            if (key[1]) ImGui::SameLine();
        }
    }

    if (ImGui::Button(g_touchKeyboardUppercase ? "ABC" : "abc", ImVec2(62.0f, 38.0f)))
        g_touchKeyboardUppercase = !g_touchKeyboardUppercase;
    ImGui::SameLine();
    if (ImGui::Button("_", ImVec2(38.0f, 38.0f))) {
        const size_t len = std::strlen(buffer);
        if (len + 1 < capacity) {
            buffer[len] = '_';
            buffer[len + 1] = '\0';
            destination = buffer;
            changed = true;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("SPACE", ImVec2(82.0f, 38.0f))) {
        const size_t len = std::strlen(buffer);
        if (len + 1 < capacity) {
            buffer[len] = ' ';
            buffer[len + 1] = '\0';
            destination = buffer;
            changed = true;
        }
    }

    if (ImGui::Button("BACKSPACE", ImVec2(104.0f, 38.0f))) {
        size_t len = std::strlen(buffer);
        if (len > 0) {
            buffer[len - 1] = '\0';
            destination = buffer;
            changed = true;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("CLEAR", ImVec2(70.0f, 38.0f))) {
        buffer[0] = '\0';
        destination.clear();
        changed = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("DONE", ImVec2(62.0f, 38.0f))) {
        g_runningTextKeyboardOpen = false;
        g_touchKeyboardUppercase = false;
    }
}

static void DrawVLSRecoveryButton() {
    // Keep the recovery control in the free HUD gap immediately to the right
    // of the fixed VLS launcher (x=290, width about 172), below the map HUD
    // and before the Giroflex siren icon. Do not place it over the weapon HUD.
    const float buttonWidth = 124.0f;
    const float buttonHeight = 58.0f;
    const float x = 470.0f;
    const float y = 50.0f;

    // This is a separate window, independent of the launcher and editor-open
    // state, so it can restore the editor if the launcher itself disappears.
    ImGui::SetNextWindowPos(ImVec2(x, y), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(buttonWidth, buttonHeight), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.88f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6.0f, 6.0f));

    const ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoFocusOnAppearing;

    if (ImGui::Begin("VLS Recovery###VLSRecoveryButton", nullptr, flags)) {
        if (ImGui::Button("VLS RECOVER", ImVec2(112.0f, 42.0f))) {
            const bool wasOpen = g_editorOpen;
            g_editorOpen = true;
            if (!wasOpen) {
                g_vlsWindowXSliderActive = false;
                g_vlsWindowXAppliedValid = false;
            }
            LogVLSUiDiagnostic("recovery-button-pressed", g_vehicleManager.GetCurrentModelId());
            logger->Info("[VLS-UI-RECOVERY] editor activation requested; existing ImGui client/context retained.");
        }
    }
    ImGui::End();
    ImGui::PopStyleVar();
}

static void RenderEditor() {
    // VLS dark navy + cyan accent theme; apply directly to the shared ImGui style
    // so both launcher and editor keep the same palette without style-stack leaks.
    ImGuiStyle& vlsStyle = ImGui::GetStyle();
    vlsStyle.ScrollbarSize = 42.0f;
    vlsStyle.Colors[ImGuiCol_WindowBg]          = ImVec4(g_imguiWindowRed, g_imguiWindowGreen, g_imguiWindowBlue, 0.94f);
    vlsStyle.Colors[ImGuiCol_ChildBg]           = ImVec4(g_imguiWindowRed * 0.85f, g_imguiWindowGreen * 0.85f, g_imguiWindowBlue * 0.85f, 0.88f);
    vlsStyle.Colors[ImGuiCol_Border]            = ImVec4(g_imguiMenuRed, g_imguiMenuGreen, g_imguiMenuBlue, 0.78f);
    vlsStyle.Colors[ImGuiCol_FrameBg]           = ImVec4(g_imguiMenuRed * 0.30f, g_imguiMenuGreen * 0.42f, g_imguiMenuBlue * 0.48f, 0.95f);
    vlsStyle.Colors[ImGuiCol_FrameBgHovered]    = ImVec4(g_imguiMenuRed * 0.65f, g_imguiMenuGreen * 0.75f, g_imguiMenuBlue * 0.82f, 0.98f);
    vlsStyle.Colors[ImGuiCol_FrameBgActive]     = ImVec4(g_imguiMenuRed, g_imguiMenuGreen, g_imguiMenuBlue, 1.00f);
    vlsStyle.Colors[ImGuiCol_TitleBg]           = ImVec4(g_imguiMenuRed * 0.55f, g_imguiMenuGreen * 0.55f, g_imguiMenuBlue * 0.55f, 1.00f);
    vlsStyle.Colors[ImGuiCol_TitleBgActive]     = ImVec4(g_imguiMenuRed * 0.85f, g_imguiMenuGreen * 0.85f, g_imguiMenuBlue * 0.85f, 1.00f);
    vlsStyle.Colors[ImGuiCol_Button]             = ImVec4(g_imguiMenuRed, g_imguiMenuGreen, g_imguiMenuBlue, 0.96f);
    vlsStyle.Colors[ImGuiCol_ButtonHovered]      = ImVec4(std::min(1.0f, g_imguiMenuRed * 1.25f), std::min(1.0f, g_imguiMenuGreen * 1.25f), std::min(1.0f, g_imguiMenuBlue * 1.25f), 1.00f);
    vlsStyle.Colors[ImGuiCol_ButtonActive]       = ImVec4(std::min(1.0f, g_imguiMenuRed * 1.5f), std::min(1.0f, g_imguiMenuGreen * 1.5f), std::min(1.0f, g_imguiMenuBlue * 1.5f), 1.00f);
    vlsStyle.Colors[ImGuiCol_Header]              = ImVec4(g_imguiMenuRed * 0.85f, g_imguiMenuGreen * 0.85f, g_imguiMenuBlue * 0.85f, 0.88f);
    vlsStyle.Colors[ImGuiCol_HeaderHovered]       = ImVec4(std::min(1.0f, g_imguiMenuRed * 1.2f), std::min(1.0f, g_imguiMenuGreen * 1.2f), std::min(1.0f, g_imguiMenuBlue * 1.2f), 0.95f);
    vlsStyle.Colors[ImGuiCol_HeaderActive]        = ImVec4(std::min(1.0f, g_imguiMenuRed * 1.4f), std::min(1.0f, g_imguiMenuGreen * 1.4f), std::min(1.0f, g_imguiMenuBlue * 1.4f), 1.00f);
    vlsStyle.Colors[ImGuiCol_ScrollbarBg]         = ImVec4(0.015f, 0.035f, 0.055f, 0.82f);
    vlsStyle.Colors[ImGuiCol_ScrollbarGrab]       = ImVec4(0.10f, 0.34f, 0.43f, 0.92f);
    vlsStyle.Colors[ImGuiCol_ScrollbarGrabHovered]= ImVec4(0.12f, 0.52f, 0.62f, 1.00f);
    vlsStyle.Colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.16f, 0.66f, 0.75f, 1.00f);
    ++g_uiDiagRenderFrames;
    const uint32_t diagNow = CTimer::GetTimeMS();
    const int diagModelId = g_vehicleManager.GetCurrentModelId();
    if (g_editorOpen != g_uiDiagLastEditorOpen ||
        g_imguiInitialized != g_uiDiagLastImguiInitialized) {
        LogVLSUiDiagnostic("state-transition", diagModelId);
        g_uiDiagLastEditorOpen = g_editorOpen;
        g_uiDiagLastImguiInitialized = g_imguiInitialized;
    }
    if (diagNow - g_uiDiagLastPeriodicMs >= 2000u) {
        g_uiDiagLastPeriodicMs = diagNow;
        const ImGuiIO& diagIo = ImGui::GetIO();
        logger->Info(
            "[VLS-UI-DIAG] heartbeat frame=%u display=%.0fx%.0f "
            "model=%d imgui=%d editor=%d captureMouse=%d captureKeys=%d",
            g_uiDiagRenderFrames, diagIo.DisplaySize.x, diagIo.DisplaySize.y,
            diagModelId, g_imguiInitialized ? 1 : 0, g_editorOpen ? 1 : 0,
            diagIo.WantCaptureMouse ? 1 : 0, diagIo.WantCaptureKeyboard ? 1 : 0
        );
    }


    // Engage capture immediately on frames where the editor is already open.

    // One opacity setting applies to both the launcher and the configuration window.
    // RAII guarantees the ImGui style stack is restored on every early return.
    struct ScopedVLSOpacity {
        ScopedVLSOpacity() {
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, g_uiOpacityPercent / 100.0f);
        }
        ~ScopedVLSOpacity() {
            ImGui::PopStyleVar();
        }
    } scopedOpacity;

    // Launcher remains fixed; only the VLS editor window is user-adjustable.
    ImGui::SetNextWindowPos(
        ImVec2(290.0f, 50.0f),
        ImGuiCond_Always
    );

    const ImGuiWindowFlags launcherFlags =
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_AlwaysAutoResize |
        ImGuiWindowFlags_NoSavedSettings;

    const bool launcherBeginVisible = ImGui::Begin(
        "VLS Launcher",
        nullptr,
        launcherFlags
    );

    const bool launcherPressed = ImGui::Button(
        g_editorOpen ? "LED Editor: OPEN" : "LED",
        ImVec2(110.0f, 42.0f)
    );
    const ImVec2 launcherMin = ImGui::GetItemRectMin();
    const ImVec2 launcherMax = ImGui::GetItemRectMax();
    const bool launcherHovered = ImGui::IsItemHovered();
    const bool launcherActive = ImGui::IsItemActive();
    if (launcherPressed)
        g_editorOpen = !g_editorOpen;

    ImGui::SameLine();
    const bool launcherClosePressed = ImGui::Button("X", ImVec2(38.0f, 42.0f));
    if (launcherClosePressed) {
        g_editorOpen = false;
        g_vlsWindowXSliderActive = false;
        g_vlsWindowXAppliedValid = false;
    }

    if (launcherPressed)
        LogVLSUiDiagnostic("launcher-pressed", diagModelId);
    if (launcherClosePressed)
        LogVLSUiDiagnostic("launcher-close-pressed", diagModelId);
    if (!launcherBeginVisible)
        logger->Info("[VLS-UI-DIAG] launcher Begin returned false.");
    ImGui::End();

    if (!g_editorOpen) {
        g_vlsWindowXSliderActive = false;
        g_vlsWindowXAppliedValid = false;
        DrawVLSRecoveryButton();
        return;
    }

    EnsureVLSWindowConfig();
    const ImGuiIO& editorIo = ImGui::GetIO();
    const float minWindowWidth = 320.0f;
    const float minWindowHeight = 260.0f;
    const float maxWindowWidth = std::max(minWindowWidth, editorIo.DisplaySize.x - 16.0f);
    const float maxWindowHeight = std::max(minWindowHeight, editorIo.DisplaySize.y - 16.0f);
    float windowWidth = std::clamp(
        g_pVLSWindowWidth ? g_pVLSWindowWidth->GetFloat() : 460.0f,
        minWindowWidth, maxWindowWidth);
    float windowHeight = std::clamp(
        g_pVLSWindowHeight ? g_pVLSWindowHeight->GetFloat() : 580.0f,
        minWindowHeight, maxWindowHeight);
    const float maxWindowX = std::max(0.0f, editorIo.DisplaySize.x - windowWidth);
    const float maxWindowY = std::max(0.0f, editorIo.DisplaySize.y - windowHeight);
    float windowX = g_pVLSWindowPosX ? g_pVLSWindowPosX->GetFloat() : -1.0f;
    float windowY = g_pVLSWindowPosY ? g_pVLSWindowPosY->GetFloat() : -1.0f;
    if (windowX < 0.0f) windowX = maxWindowX * 0.5f;
    if (windowY < 0.0f) windowY = maxWindowY * 0.5f;
    windowX = std::clamp(windowX, 0.0f, maxWindowX);
    windowY = std::clamp(windowY, 0.0f, maxWindowY);
    if (g_pVLSWindowPosX) g_pVLSWindowPosX->SetFloat(windowX);
    if (g_pVLSWindowPosY) g_pVLSWindowPosY->SetFloat(windowY);

    if (!g_vlsWindowXAppliedValid) {
        g_vlsWindowXApplied = windowX;
        g_vlsWindowXAppliedValid = true;
    }
    if (!g_vlsWindowXSliderActive)
        g_vlsWindowXApplied = windowX;

    // Do not move the window underneath the active X slider. Otherwise its
    // hitbox moves relative to the finger and causes reversed/bouncing input.
    const float appliedWindowX = g_vlsWindowXSliderActive
        ? g_vlsWindowXApplied : windowX;
    ImGui::SetNextWindowPos(ImVec2(appliedWindowX, windowY), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(windowWidth, windowHeight), ImGuiCond_Always);
    ImGui::SetNextWindowSizeConstraints(
        ImVec2(minWindowWidth, minWindowHeight),
        ImVec2(maxWindowWidth, maxWindowHeight));

    // Position and size are controlled by visible sliders in the editor.
    // Keep drag/resize disabled so touch gestures cannot move the window accidentally.
    const ImGuiWindowFlags editorFlags =
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoCollapse;

    // The editor can be closed either from its title-bar X or from the
    // launcher's explicit X button. The launcher remains available to reopen it.
    const bool editorBeginVisible = ImGui::Begin(
        "Vehicle LED System",
        &g_editorOpen,
        editorFlags
    );
    if (!g_editorOpen || !editorBeginVisible) {
        if (!g_editorOpen) {
            g_vlsWindowXSliderActive = false;
            g_vlsWindowXAppliedValid = false;
            LogVLSUiDiagnostic("editor-close-pressed", diagModelId);
        } else {
            LogVLSUiDiagnostic("editor-window-not-visible", diagModelId);
        }
        ImGui::End();
        DrawVLSRecoveryButton();
        return;
    }

    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 42.0f);
    if (ImGui::CollapsingHeader("Window Position & Size", ImGuiTreeNodeFlags_DefaultOpen)) {
        const float positionStep = 10.0f;
        bool windowConfigChanged = false;
        const bool windowXChanged =
            ImGui::SliderFloat("Window X", &windowX, 0.0f, maxWindowX, "%.0f px");
        const bool windowXIsActive = ImGui::IsItemActive();
        if (windowXIsActive) {
            g_vlsWindowXSliderActive = true;
        } else if (g_vlsWindowXSliderActive) {
            // Finger released: commit the final slider value as the new window position.
            g_vlsWindowXSliderActive = false;
            g_vlsWindowXApplied = windowX;
        }
        windowConfigChanged |= windowXChanged;
        windowConfigChanged |= ImGui::SliderFloat("Window Y", &windowY, 0.0f, maxWindowY, "%.0f px");
        windowConfigChanged |= ImGui::SliderFloat("Window Width", &windowWidth, minWindowWidth, maxWindowWidth, "%.0f px");
        windowConfigChanged |= ImGui::SliderFloat("Window Height", &windowHeight, minWindowHeight, maxWindowHeight, "%.0f px");
        if (ImGui::Button("X -", ImVec2(72.0f, 36.0f))) { windowX = std::max(0.0f, windowX - positionStep); windowConfigChanged = true; }
        ImGui::SameLine();
        if (ImGui::Button("X +", ImVec2(72.0f, 36.0f))) { windowX = std::min(maxWindowX, windowX + positionStep); windowConfigChanged = true; }
        ImGui::SameLine();
        if (ImGui::Button("Y -", ImVec2(72.0f, 36.0f))) { windowY = std::max(0.0f, windowY - positionStep); windowConfigChanged = true; }
        ImGui::SameLine();
        if (ImGui::Button("Y +", ImVec2(72.0f, 36.0f))) { windowY = std::min(maxWindowY, windowY + positionStep); windowConfigChanged = true; }
        if (ImGui::Button("Reset Window", ImVec2(-1.0f, 36.0f))) {
            windowWidth = std::clamp(460.0f, minWindowWidth, maxWindowWidth);
            windowHeight = std::clamp(580.0f, minWindowHeight, maxWindowHeight);
            windowX = std::max(0.0f, (editorIo.DisplaySize.x - windowWidth) * 0.5f);
            windowY = std::max(0.0f, (editorIo.DisplaySize.y - windowHeight) * 0.5f);
            windowConfigChanged = true;
        }
        if (windowConfigChanged) {
            if (g_pVLSWindowPosX) g_pVLSWindowPosX->SetFloat(windowX);
            if (g_pVLSWindowPosY) g_pVLSWindowPosY->SetFloat(windowY);
            if (g_pVLSWindowWidth) g_pVLSWindowWidth->SetFloat(windowWidth);
            if (g_pVLSWindowHeight) g_pVLSWindowHeight->SetFloat(windowHeight);
            if (cfg) cfg->Save();
        }
        ImGui::Separator();
    }
    ImGui::BeginChild("VLSContent", ImVec2(0.0f, 0.0f), false, ImGuiWindowFlags_AlwaysVerticalScrollbar);

    // Touch scrolling follows the finger directly in the content area. Active
    // controls (sliders, buttons, inputs) retain their own gestures.
    const ImGuiIO& contentIo = ImGui::GetIO();
    if (!ImGui::IsAnyItemActive() &&
        ImGui::IsWindowHovered() &&
        ImGui::IsMouseDragging(0, 3.0f) &&
        std::isfinite(contentIo.MouseDelta.y) &&
        std::fabs(contentIo.MouseDelta.y) > 0.01f) {
        ImGui::SetScrollY(ImGui::GetScrollY() - contentIo.MouseDelta.y);
    }

    ImGui::Text("Vehicle LED System");
    if (ImGui::Button("Scroll Up Fast", ImVec2(180.0f, 38.0f)))
        ImGui::SetScrollY(ImGui::GetScrollY() - 300.0f);
    ImGui::SameLine();
    if (ImGui::Button("Scroll Down Fast", ImVec2(180.0f, 38.0f)))
        ImGui::SetScrollY(ImGui::GetScrollY() + 300.0f);
    ImGui::Separator();

    ImGui::Checkbox(
        "LED System Enabled",
        &g_enabled
    );

    ImGui::SliderFloat(
        "UI Transparency",
        &g_uiOpacityPercent,
        10.0f,
        100.0f,
        "%.0f%%"
    );

    if (ImGui::CollapsingHeader("ImGui Menu Color")) {
        bool menuColorChanged = false;
        menuColorChanged |= ImGui::SliderFloat("Menu Red", &g_imguiMenuRed, 0.0f, 1.0f, "%.2f");
        menuColorChanged |= ImGui::SliderFloat("Menu Green", &g_imguiMenuGreen, 0.0f, 1.0f, "%.2f");
        menuColorChanged |= ImGui::SliderFloat("Menu Blue", &g_imguiMenuBlue, 0.0f, 1.0f, "%.2f");
        ImGui::Text("Menu RGB: %.2f, %.2f, %.2f", g_imguiMenuRed, g_imguiMenuGreen, g_imguiMenuBlue);
        if (menuColorChanged && cfg) {
            if (g_pImguiMenuRed) g_pImguiMenuRed->SetFloat(g_imguiMenuRed);
            if (g_pImguiMenuGreen) g_pImguiMenuGreen->SetFloat(g_imguiMenuGreen);
            if (g_pImguiMenuBlue) g_pImguiMenuBlue->SetFloat(g_imguiMenuBlue);
            cfg->Save();
        }
    }

    if (ImGui::CollapsingHeader("ImGui Window Background Color")) {
        bool windowColorChanged = false;
        windowColorChanged |= ImGui::SliderFloat("Window Red", &g_imguiWindowRed, 0.0f, 1.0f, "%.2f");
        windowColorChanged |= ImGui::SliderFloat("Window Green", &g_imguiWindowGreen, 0.0f, 1.0f, "%.2f");
        windowColorChanged |= ImGui::SliderFloat("Window Blue", &g_imguiWindowBlue, 0.0f, 1.0f, "%.2f");
        ImGui::Text("Background RGB: %.2f, %.2f, %.2f", g_imguiWindowRed, g_imguiWindowGreen, g_imguiWindowBlue);
        if (windowColorChanged && cfg) {
            if (g_pImguiWindowRed) g_pImguiWindowRed->SetFloat(g_imguiWindowRed);
            if (g_pImguiWindowGreen) g_pImguiWindowGreen->SetFloat(g_imguiWindowGreen);
            if (g_pImguiWindowBlue) g_pImguiWindowBlue->SetFloat(g_imguiWindowBlue);
            cfg->Save();
        }
    }

    const int modelId =
        g_vehicleManager.GetCurrentModelId();

    if (modelId < 0) {
        LogVLSUiDiagnostic("editor-return-no-vehicle", modelId);
        ImGui::Spacing();
        ImGui::Text(
            "Enter a vehicle to edit its profile."
        );

        ImGui::EndChild();
    ImGui::PopStyleVar();
        ImGui::End();
        DrawVLSRecoveryButton();
        return;
    }

    ImGui::Text(
        "Vehicle Model ID: %d",
        modelId
    );

    VLS::VehicleProfile* profile =
        EnsureEditorProfile(modelId);

    if (profile == nullptr) {
        LogVLSUiDiagnostic("editor-return-profile-null", modelId, profile);
        ImGui::Text("Vehicle profile could not be initialized.");
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::End();
        DrawVLSRecoveryButton();
        return;
    }

    const bool profileBlocked = g_profileManager.IsLoadBlocked(modelId);
    const unsigned int placementCount = static_cast<unsigned int>(profile->placements.size());
    if (modelId != g_uiDiagLastProfileModel ||
        profile != g_uiDiagLastProfile ||
        placementCount != g_uiDiagLastPlacementCount ||
        profileBlocked != g_uiDiagLastProfileBlocked) {
        LogVLSUiDiagnostic("editor-profile-state-change", modelId, profile);
        g_uiDiagLastProfileModel = modelId;
        g_uiDiagLastProfile = profile;
        g_uiDiagLastPlacementCount = placementCount;
        g_uiDiagLastProfileBlocked = profileBlocked;
    }
    if (profileBlocked) {
        ImGui::TextWrapped(
            "WARNING: Saved profile could not be read. VLS controls are available "
            "using temporary defaults, but changes cannot be saved until the "
            "original profile file is repaired. The existing file is protected."
        );
    }

    ImGui::Separator();
    ImGui::Text("Native Vehicle Lighting");
    bool nativeLightsChanged = false;
    ImGui::TextWrapped(
        "Native RGB scans only the active player vehicle for dedicated "
        "rgb_light_front, rgb_light_rear and rgb_light_interior DFF nodes. "
        "Other VLS effects do not use vehicle geometry scanning."
    );
    nativeLightsChanged |= ImGui::Checkbox("High Beam", &profile->nativeLights.highBeamEnabled);
    if (profile->nativeLights.highBeamEnabled) {
        nativeLightsChanged |= ImGui::SliderFloat("High Beam Range", &profile->nativeLights.highBeamRange, 10.0f, 500.0f);
        nativeLightsChanged |= ImGui::SliderFloat("High Beam Intensity", &profile->nativeLights.highBeamIntensity, 0.1f, 4.0f);
        ImGui::TextWrapped("Adds forward illumination while keeping the game's original low beam behavior.");
    }
    nativeLightsChanged |= ImGui::Checkbox("RGB Headlights", &profile->nativeLights.rgbHeadlightsEnabled);
    nativeLightsChanged |= ImGui::Checkbox("RGB Taillights", &profile->nativeLights.rgbTaillightsEnabled);
    nativeLightsChanged |= ImGui::Checkbox("RGB Interior", &profile->nativeLights.rgbInteriorEnabled);
    if (profile->nativeLights.rgbHeadlightsEnabled || profile->nativeLights.rgbTaillightsEnabled || profile->nativeLights.rgbInteriorEnabled) {
        static const char* nativeRgbColorNames[] = { "Solid Colour", "Rainbow" };
        static const char* nativeRgbDirectionNames[] = {
            "Left to Right", "Right to Left", "Top to Bottom", "Bottom to Top",
            "Diagonal Down", "Diagonal Up", "Center to Out", "Out to Center",
            "Rotate Clockwise", "Rotate Counterclockwise",
            "Front to Back", "Back to Front"
        };
        auto drawNativeRgbControls = [&](const char* label, VLS::NativeRgbColorMode& mode,
                                         VLS::LedColorDirection& direction,
                                         uint8_t& red, uint8_t& green, uint8_t& blue,
                                         float& speed, float& saturation) {
            ImGui::Separator(); ImGui::Text("%s", label);
            int colorMode = static_cast<int>(mode);
            const std::string modeLabel = std::string(label) + " Colour Mode";
            if (ImGui::Combo(modeLabel.c_str(), &colorMode, nativeRgbColorNames, IM_ARRAYSIZE(nativeRgbColorNames))) {
                mode = static_cast<VLS::NativeRgbColorMode>(colorMode); nativeLightsChanged = true;
            }
            if (mode == VLS::NativeRgbColorMode::Solid) {
                int rr = red, gg = green, bb = blue;
                const std::string rLabel = std::string(label) + " Red";
                const std::string gLabel = std::string(label) + " Green";
                const std::string bLabel = std::string(label) + " Blue";
                if (ImGui::SliderInt(rLabel.c_str(), &rr, 0, 255) |
                    ImGui::SliderInt(gLabel.c_str(), &gg, 0, 255) |
                    ImGui::SliderInt(bLabel.c_str(), &bb, 0, 255)) {
                    red = static_cast<uint8_t>(rr); green = static_cast<uint8_t>(gg); blue = static_cast<uint8_t>(bb);
                    nativeLightsChanged = true;
                }
            }
            if (mode == VLS::NativeRgbColorMode::Rainbow) {
                int dir = static_cast<int>(direction);
                const std::string dirLabel = std::string(label) + " Direction";
                if (ImGui::Combo(dirLabel.c_str(), &dir, nativeRgbDirectionNames, IM_ARRAYSIZE(nativeRgbDirectionNames))) {
                    direction = static_cast<VLS::LedColorDirection>(dir); nativeLightsChanged = true;
                }
            }
            const std::string speedLabel = std::string(label) + " Speed";
            const std::string satLabel = std::string(label) + " Saturation";
            nativeLightsChanged |= ImGui::SliderFloat(speedLabel.c_str(), &speed, 0.1f, 4.0f);
            nativeLightsChanged |= ImGui::SliderFloat(satLabel.c_str(), &saturation, 0.0f, 1.0f);
        };
        if (profile->nativeLights.rgbHeadlightsEnabled)
            drawNativeRgbControls("RGB Headlight", profile->nativeLights.headColorMode, profile->nativeLights.headDirection,
                profile->nativeLights.headRed, profile->nativeLights.headGreen, profile->nativeLights.headBlue,
                profile->nativeLights.headSpeed, profile->nativeLights.headSaturation);
        if (profile->nativeLights.rgbTaillightsEnabled)
            drawNativeRgbControls("RGB Taillight", profile->nativeLights.tailColorMode, profile->nativeLights.tailDirection,
                profile->nativeLights.tailRed, profile->nativeLights.tailGreen, profile->nativeLights.tailBlue,
                profile->nativeLights.tailSpeed, profile->nativeLights.tailSaturation);
        if (profile->nativeLights.rgbInteriorEnabled)
            drawNativeRgbControls("RGB Interior", profile->nativeLights.interiorColorMode, profile->nativeLights.interiorDirection,
                profile->nativeLights.interiorRed, profile->nativeLights.interiorGreen, profile->nativeLights.interiorBlue,
                profile->nativeLights.interiorSpeed, profile->nativeLights.interiorSaturation);
        static const char* numberedRgbGroupNames[] = { "1", "2", "3", "4", "5", "6", "7" };
        static int selectedHeadGroup=0, selectedTailGroup=0, selectedInteriorGroup=0;
        if(profile->nativeLights.rgbHeadlightsEnabled){ImGui::Separator();ImGui::Text("RGB Headlight Numbered Groups");nativeLightsChanged|=ImGui::Combo("Head Group",&selectedHeadGroup,numberedRgbGroupNames,IM_ARRAYSIZE(numberedRgbGroupNames));auto& g=profile->nativeLights.headGroups[selectedHeadGroup];nativeLightsChanged|=ImGui::Checkbox("Enable Selected Head Group",&g.enabled);if(g.enabled){char label[48];std::snprintf(label,sizeof(label),"RGB Head Group %d",selectedHeadGroup+1);drawNativeRgbControls(label,g.colorMode,g.direction,g.red,g.green,g.blue,g.speed,g.saturation);}}
        if(profile->nativeLights.rgbTaillightsEnabled){ImGui::Separator();ImGui::Text("RGB Taillight Numbered Groups");nativeLightsChanged|=ImGui::Combo("Tail Group",&selectedTailGroup,numberedRgbGroupNames,IM_ARRAYSIZE(numberedRgbGroupNames));auto& g=profile->nativeLights.tailGroups[selectedTailGroup];nativeLightsChanged|=ImGui::Checkbox("Enable Selected Tail Group",&g.enabled);if(g.enabled){char label[48];std::snprintf(label,sizeof(label),"RGB Tail Group %d",selectedTailGroup+1);drawNativeRgbControls(label,g.colorMode,g.direction,g.red,g.green,g.blue,g.speed,g.saturation);}}
        if(profile->nativeLights.rgbInteriorEnabled){ImGui::Separator();ImGui::Text("RGB Interior Numbered Groups");nativeLightsChanged|=ImGui::Combo("Interior Group",&selectedInteriorGroup,numberedRgbGroupNames,IM_ARRAYSIZE(numberedRgbGroupNames));auto& g=profile->nativeLights.interiorGroups[selectedInteriorGroup];nativeLightsChanged|=ImGui::Checkbox("Enable Selected Interior Group",&g.enabled);if(g.enabled){char label[48];std::snprintf(label,sizeof(label),"RGB Interior Group %d",selectedInteriorGroup+1);drawNativeRgbControls(label,g.colorMode,g.direction,g.red,g.green,g.blue,g.speed,g.saturation);}}
        if (profile->nativeLights.rgbHeadlightsEnabled) {
            ImGui::Separator();
            ImGui::Text("RGB Headlight Visual Adjustment");
            nativeLightsChanged |= ImGui::SliderFloat("Headlight Width Scale", &profile->nativeLights.headWidthScale, 0.5f, 2.5f);
            nativeLightsChanged |= ImGui::SliderFloat("Headlight Height Scale", &profile->nativeLights.headHeightScale, 0.5f, 2.5f);
            nativeLightsChanged |= ImGui::SliderFloat("Headlight Surface Offset", &profile->nativeLights.headSurfaceOffset, 0.0f, 0.15f);
            ImGui::TextWrapped("Surface Offset moves the complete RGB overlay outward. It does not resize the DFF node.");
        }
        if (profile->nativeLights.rgbTaillightsEnabled) {
            ImGui::Separator();
            ImGui::Text("RGB Taillight Visual Adjustment");
            nativeLightsChanged |= ImGui::SliderFloat("Taillight Width Scale", &profile->nativeLights.tailWidthScale, 0.5f, 2.5f);
            nativeLightsChanged |= ImGui::SliderFloat("Taillight Height Scale", &profile->nativeLights.tailHeightScale, 0.5f, 2.5f);
            nativeLightsChanged |= ImGui::SliderFloat("Taillight Surface Offset", &profile->nativeLights.tailSurfaceOffset, 0.0f, 0.15f);
        }
        nativeLightsChanged |= ImGui::SliderFloat("Native Light RGB Intensity", &profile->nativeLights.rgbFlowIntensity, 0.1f, 2.0f);
        static const char* nativeRgbBlendModeNames[] = { "Alpha", "Additive" };
        int nativeRgbBlendMode = static_cast<int>(profile->nativeLights.blendMode);
        if (ImGui::Combo("Native RGB Blend Mode", &nativeRgbBlendMode,
                         nativeRgbBlendModeNames, IM_ARRAYSIZE(nativeRgbBlendModeNames))) {
            if (nativeRgbBlendMode < 0) nativeRgbBlendMode = 0;
            if (nativeRgbBlendMode > static_cast<int>(VLS::LedLayerBlendMode::Additive))
                nativeRgbBlendMode = static_cast<int>(VLS::LedLayerBlendMode::Additive);
            profile->nativeLights.blendMode =
                static_cast<VLS::LedLayerBlendMode>(nativeRgbBlendMode);
            nativeLightsChanged = true;
        }
        ImGui::TextWrapped("Native RGB is rendered as the vehicle lighting base layer; placement layers are composited above it.");
    }
    if (nativeLightsChanged)
        g_profileManager.MarkDirty(modelId);

    // -----------------------------------------------------
    // Programmable custom sequence and transition editor
    // -----------------------------------------------------
    ImGui::Separator();
    ImGui::Text("Custom Effect Sequence");
    if (profile->sequences.empty()) {
        if (ImGui::Button("Create Custom Sequence", ImVec2(240.0f, 42.0f))) {
            VLS::EffectSequence sequence;
            sequence.enabled = true;
            sequence.loop = true;
            if (!profile->placements.empty() &&
                !profile->placements[0].effects.empty()) {
                VLS::EffectSequenceStep step;
                step.placementId = profile->placements[0].id;
                step.effectIndex = profile->placements[0].activeEffectIndex;
                step.durationMs = 1000;
                sequence.steps.push_back(step);
            }
            profile->sequences.push_back(sequence);
            ResetSequenceRuntime();
            g_profileManager.MarkDirty(modelId);
        }
        ImGui::TextWrapped("Build a timed sequence from LED effects. Each step can target a different placement and effect.");
    } else {
        VLS::EffectSequence& sequence = profile->sequences[0];
        bool sequenceChanged = false;
        sequenceChanged |= ImGui::Checkbox("Sequence Enabled", &sequence.enabled);
        sequenceChanged |= ImGui::Checkbox("Loop Sequence", &sequence.loop);
        static const char* transitionNames[] = {
            "Crossfade", "Wipe", "Shutter", "Radial", "Pixel Dissolve"
        };
        int transitionMode = static_cast<int>(sequence.transitionMode);
        if (ImGui::Combo("Transition Mode", &transitionMode, transitionNames, IM_ARRAYSIZE(transitionNames))) {
            if (transitionMode < 0) transitionMode = 0;
            if (transitionMode > 4) transitionMode = 4;
            sequence.transitionMode = static_cast<VLS::EffectTransitionMode>(transitionMode);
            sequenceChanged = true;
        }
        static const char* transitionDirectionNames[] = {
            "Left to Right", "Right to Left", "Top to Bottom",
            "Bottom to Top", "Center Out", "Edge to Center"
        };
        int transitionDirection = static_cast<int>(sequence.transitionDirection);
        if (ImGui::Combo("Transition Direction", &transitionDirection,
                         transitionDirectionNames, IM_ARRAYSIZE(transitionDirectionNames))) {
            if (transitionDirection < 0) transitionDirection = 0;
            if (transitionDirection > 5) transitionDirection = 5;
            sequence.transitionDirection = static_cast<VLS::EffectTransitionDirection>(transitionDirection);
            sequenceChanged = true;
        }
        ImGui::Text("Sequence steps: %d / 64", static_cast<int>(sequence.steps.size()));
        if (ImGui::Button("Add Current LED Effect to Sequence", ImVec2(300.0f, 40.0f))) {
            if (sequence.steps.size() < 64 && !profile->placements.empty()) {
                const VLS::LedPlacement& target = profile->placements[
                    static_cast<size_t>(std::max(0, std::min(g_selectedPlacement,
                        static_cast<int>(profile->placements.size()) - 1)))
                ];
                if (!target.effects.empty()) {
                    VLS::EffectSequenceStep step;
                    step.placementId = target.id;
                    step.effectIndex = static_cast<uint32_t>(std::max(0, std::min(g_selectedEffect,
                        static_cast<int>(target.effects.size()) - 1)));
                    step.durationMs = 1000;
                    sequence.steps.push_back(step);
                    sequenceChanged = true;
                }
            }
        }
        if (!sequence.steps.empty()) {
            VLS::EffectSequenceStep& lastStep = sequence.steps.back();
            int duration = static_cast<int>(lastStep.durationMs);
            if (ImGui::SliderInt("Last Step Duration (ms)", &duration, 100, 30000)) {
                lastStep.durationMs = static_cast<uint32_t>(duration);
                sequenceChanged = true;
            }
            if (ImGui::Button("Remove Last Sequence Step", ImVec2(240.0f, 38.0f))) {
                sequence.steps.pop_back();
                sequenceChanged = true;
            }
        }
        if (sequenceChanged) {
            ResetSequenceRuntime();
            g_profileManager.MarkDirty(modelId);
        }
    }

    if (profile->placements.empty()) {
        ImGui::Text("No LED placements yet. Add an LED placement to configure strips.");
        ImGui::EndChild();
    ImGui::PopStyleVar();
        ImGui::End();
        DrawVLSRecoveryButton();
        return;
    }

    if (g_selectedPlacement < 0)
        g_selectedPlacement = 0;
    if (g_selectedPlacement >= static_cast<int>(profile->placements.size()))
        g_selectedPlacement = static_cast<int>(profile->placements.size()) - 1;

    if (g_editorPage == 0) {
    auto nextPlacementId = [&]() {
        uint32_t nextId = 1;
        for (const VLS::LedPlacement& existing : profile->placements)
            if (existing.id >= nextId) nextId = existing.id + 1;
        return nextId;
    };

    if (ImGui::Button("Add LED", ImVec2(112.0f, 40.0f))) {
        VLS::LedPlacement added;
        added.id = nextPlacementId();
        added.zone = VLS::LedZone::Windshield;
        added.transform.width = 1.0f;
        added.transform.height = 0.12f;
        VLS::LedEffectConfig newEffect;
        newEffect.type = VLS::LedEffectType::RunningLED;
        newEffect.enabled = true;
        newEffect.red = 0;
        newEffect.green = 180;
        newEffect.blue = 255;
        newEffect.brightness = 1.0f;
        newEffect.speed = 1.0f;
        added.effects.push_back(newEffect);
        profile->placements.push_back(added);
        g_selectedPlacement = static_cast<int>(profile->placements.size()) - 1;
        g_profileManager.MarkDirty(modelId);
    }
    ImGui::SameLine();
    if (ImGui::Button("Copy LED", ImVec2(112.0f, 40.0f))) {
        VLS::LedPlacement copied = profile->placements[g_selectedPlacement];
        copied.id = nextPlacementId();
        profile->placements.push_back(copied);
        g_selectedPlacement = static_cast<int>(profile->placements.size()) - 1;
        g_profileManager.MarkDirty(modelId);
    }
    ImGui::SameLine();
    if (ImGui::Button("Delete LED", ImVec2(112.0f, 40.0f))) {
        if (profile->placements.size() > 1) {
            profile->placements.erase(profile->placements.begin() + g_selectedPlacement);
            if (g_selectedPlacement >= static_cast<int>(profile->placements.size()))
                g_selectedPlacement = static_cast<int>(profile->placements.size()) - 1;
            g_profileManager.MarkDirty(modelId);
        }
    }
    ImGui::Text("LED placements: %d (copy duplicates position + effects)", static_cast<int>(profile->placements.size()));
    ImGui::Dummy(ImVec2(0.0f, 8.0f));
    }

    if (profile->placements.size() > 1) {
        if (ImGui::Button("<< LED", ImVec2(90.0f, 32.0f))) {
            if (g_selectedPlacement > 0) --g_selectedPlacement;
        }
        ImGui::SameLine();
        ImGui::Text("Placement %d / %d", g_selectedPlacement + 1,
            static_cast<int>(profile->placements.size()));
        ImGui::SameLine();
        if (ImGui::Button("LED >>", ImVec2(90.0f, 32.0f))) {
            if (g_selectedPlacement + 1 < static_cast<int>(profile->placements.size()))
                ++g_selectedPlacement;
        }
    }

    VLS::LedPlacement& placement =
        profile->placements[g_selectedPlacement];

    if (ImGui::Checkbox("LED Placement Always On", &placement.enabled))
        g_profileManager.MarkDirty(modelId);

    bool changed = false;

    if (g_effectEditorPlacementId != placement.id) {
        g_effectEditorPlacementId = placement.id;
        g_selectedEffect = static_cast<int>(placement.activeEffectIndex);
    }
    if (g_selectedEffect < 0) g_selectedEffect = 0;
    if (g_selectedEffect >= static_cast<int>(placement.effects.size()))
        g_selectedEffect = placement.effects.empty() ? 0 : static_cast<int>(placement.effects.size()) - 1;

    if (ImGui::Button("Add Effect", ImVec2(125.0f, 38.0f))) {
        VLS::LedEffectConfig addedEffect;
        addedEffect.type = VLS::LedEffectType::RunningLED;
        addedEffect.red = 0; addedEffect.green = 180; addedEffect.blue = 255;
        placement.effects.push_back(addedEffect);
        g_selectedEffect = static_cast<int>(placement.effects.size()) - 1;
        placement.activeEffectIndex = static_cast<uint32_t>(g_selectedEffect);
        changed = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Copy Effect", ImVec2(125.0f, 38.0f)) && !placement.effects.empty()) {
        placement.effects.push_back(placement.effects[g_selectedEffect]);
        g_selectedEffect = static_cast<int>(placement.effects.size()) - 1;
        placement.activeEffectIndex = static_cast<uint32_t>(g_selectedEffect);
        changed = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Delete Effect", ImVec2(125.0f, 38.0f)) && placement.effects.size() > 1) {
        placement.effects.erase(placement.effects.begin() + g_selectedEffect);
        if (g_selectedEffect >= static_cast<int>(placement.effects.size()))
            g_selectedEffect = static_cast<int>(placement.effects.size()) - 1;
        placement.activeEffectIndex = static_cast<uint32_t>(g_selectedEffect);
        changed = true;
    }

    if (placement.effects.empty()) {
        ImGui::TextWrapped("Add an effect to this LED placement to begin.");
        ImGui::EndChild(); ImGui::PopStyleVar(); ImGui::End();
        DrawVLSRecoveryButton();
        return;
    }
    ImGui::Text("Effects on this LED: %d", static_cast<int>(placement.effects.size()));
    if (ImGui::SliderInt("Selected Effect", &g_selectedEffect, 0, static_cast<int>(placement.effects.size()) - 1)) {
        placement.activeEffectIndex = static_cast<uint32_t>(g_selectedEffect);
        changed = true;
    }
    if (ImGui::Button("Move Effect Up", ImVec2(145.0f, 34.0f)) && g_selectedEffect > 0) {
        std::swap(placement.effects[g_selectedEffect], placement.effects[g_selectedEffect - 1]);
        --g_selectedEffect;
        placement.activeEffectIndex = static_cast<uint32_t>(g_selectedEffect);
        changed = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Move Effect Down", ImVec2(145.0f, 34.0f)) &&
        g_selectedEffect + 1 < static_cast<int>(placement.effects.size())) {
        std::swap(placement.effects[g_selectedEffect], placement.effects[g_selectedEffect + 1]);
        ++g_selectedEffect;
        placement.activeEffectIndex = static_cast<uint32_t>(g_selectedEffect);
        changed = true;
    }
    VLS::LedEffectConfig& effect = placement.effects[g_selectedEffect];

    if (ImGui::Button("LED & EFFECT", ImVec2(190.0f, 36.0f)))
        g_editorPage = 0;
    ImGui::SameLine();
    if (ImGui::Button("POSITION", ImVec2(190.0f, 36.0f)))
        g_editorPage = 1;
    ImGui::Separator();

    if (g_editorPage == 0) {
    // -----------------------------------------------------
    // General effects use the placement-level motion controller.
    if (effect.type != VLS::LedEffectType::StroboEyes &&
        effect.type != VLS::LedEffectType::RunningText) {
    ImGui::Separator();
    ImGui::Text("Motion Pattern Controller - This LED Only");
    int modeIndex = static_cast<int>(placement.animationMode);
    if (ImGui::Combo("Motion Mode", &modeIndex, g_animationModeNames, 5)) {
        if (modeIndex < 0) modeIndex = 0;
        if (modeIndex > 4) modeIndex = 4;
        placement.animationMode = static_cast<uint8_t>(modeIndex);
        g_placementControllers[placement.id].Reset();
        changed = true;
    }
    int interval = static_cast<int>(placement.animationIntervalMs);
    if (ImGui::SliderInt("Motion Pattern Interval (ms)", &interval, 500, 30000)) {
        placement.animationIntervalMs = static_cast<uint32_t>(interval);
        g_placementControllers[placement.id].Reset();
        changed = true;
    }
    if (placement.animationMode == static_cast<uint8_t>(VLS::AnimationMode::Manual))
        ImGui::TextWrapped("Manual: keeps the selected Motion Pattern and selected LED effect.");
    else if (placement.animationMode == static_cast<uint8_t>(VLS::AnimationMode::Automatic))
        ImGui::TextWrapped("Automatic: cycles a curated Motion Pattern sequence. The selected LED effect never changes.");
    else if (placement.animationMode == static_cast<uint8_t>(VLS::AnimationMode::Random))
        ImGui::TextWrapped("Random: chooses a new Motion Pattern at each interval. The selected LED effect never changes.");
    else if (placement.animationMode == static_cast<uint8_t>(VLS::AnimationMode::Sequential))
        ImGui::TextWrapped("Sequential: steps through every Motion Pattern in order. The selected LED effect never changes.");
    else {
        ImGui::TextWrapped("Custom Motion Sequence will be added in a later stage. The selected LED effect remains fixed.");
    }
    } else if (effect.type == VLS::LedEffectType::StroboEyes) {
        ImGui::TextWrapped("Strobo Eyes supports six required transparent PNG layers plus one optional highlight layer, with three selectable geometric masks.");
    } else {
        ImGui::TextWrapped("Running Text uses its dedicated direction, bounce, font, and texture controls.");
    }

        // LED Zone
    // -----------------------------------------------------

    ImGui::Separator();
    ImGui::Text("LED Zone");

    int zoneIndex = GetZoneIndex(placement.zone);

    if (ImGui::Combo(
            "Placement Zone",
            &zoneIndex,
            g_zoneNames,
            7
        )) {
        placement.zone = g_zoneTypes[zoneIndex];
        changed = true;
    }

    ImGui::Separator();
    ImGui::Text("LED Position");
    ImGui::TextWrapped("Atur posisi LED melalui sumbu X, Y, dan Z pada halaman Position.");
    if (ImGui::Button("Edit Position (X / Y / Z)", ImVec2(250.0f, 40.0f)))
        g_editorPage = 1;

    }

    if (g_editorPage == 1) {
    // -----------------------------------------------------
    // Placement
    // -----------------------------------------------------

    ImGui::Separator();
    ImGui::Text("LED Placement");

    ImGui::Text("Position adjustment speed");
    ImGui::Combo("Adjustment Speed", &g_adjustmentScaleMode, g_adjustmentScaleNames, 4);
    ImGui::Text("Very Fine = 0.1x | Normal = 1x | Fast = 5x | Very Fast = 20x");
    ImGui::Dummy(ImVec2(0.0f, 5.0f));
    changed |= DrawSpacedFloatControl("Position X", &placement.transform.x, -10.0f, 10.0f, 0.01f);
    changed |= DrawSpacedFloatControl("Position Y", &placement.transform.y, -10.0f, 10.0f, 0.01f);
    changed |= DrawSpacedFloatControl("Position Z", &placement.transform.z, -10.0f, 10.0f, 0.01f);

    ImGui::Text("Size");
    ImGui::Dummy(ImVec2(0.0f, 5.0f));
    changed |= DrawSpacedFloatControl("Width", &placement.transform.width, 0.1f, 6.0f, 0.01f);
    changed |= DrawSpacedFloatControl("Height", &placement.transform.height, 0.02f, 1.0f, 0.005f);

    ImGui::Separator();
    ImGui::Text("Orientation & Stretch");
    ImGui::Dummy(ImVec2(0.0f, 5.0f));
    changed |= DrawSpacedFloatControl("Rotation X", &placement.transform.rotationX, -180.0f, 180.0f, 0.5f);
    changed |= DrawSpacedFloatControl("Rotation Y", &placement.transform.rotationY, -180.0f, 180.0f, 0.5f);
    changed |= DrawSpacedFloatControl("Rotation Z", &placement.transform.rotationZ, -180.0f, 180.0f, 0.5f);
    ImGui::Separator();
    ImGui::Text("Mirror / Flip");
    changed |= ImGui::Checkbox("Mirror Horizontal", &placement.transform.mirrorHorizontal);
    changed |= ImGui::Checkbox("Mirror Vertical", &placement.transform.mirrorVertical);
    ImGui::TextWrapped("Flip the LED placement across its local horizontal or vertical axis. This is independent of Rotation X / Y / Z.");
    ImGui::Separator();
    ImGui::Text("Curvature / Bend");
    changed |= DrawSpacedFloatControl("Curve Depth", &placement.transform.curvature, -1.5f, 1.5f, 0.01f);
    ImGui::Text("Facing Direction / POV");
    changed |= DrawSpacedFloatControl("POV Yaw", &placement.transform.facingYaw, -90.0f, 90.0f, 0.5f);
    changed |= DrawSpacedFloatControl("POV Pitch", &placement.transform.facingPitch, -90.0f, 90.0f, 0.5f);
    changed |= DrawSpacedFloatControl("Stretch X", &placement.transform.stretchX, 0.1f, 4.0f, 0.01f);
    changed |= DrawSpacedFloatControl("Stretch Y", &placement.transform.stretchY, 0.1f, 4.0f, 0.01f);

    }

    if (g_editorPage == 0) {
    // -----------------------------------------------------
    // Effect
    // -----------------------------------------------------

    ImGui::Separator();
    ImGui::Text("LED Effect");

    changed |= ImGui::Checkbox(
        "Effect Enabled",
        &effect.enabled
    );

    int patternIndex =
        GetPatternIndex(effect.type);

    if (ImGui::Combo(
            "Pattern",
            &patternIndex,
            g_patternNames,
            5
        )) {
        effect.type = g_patternTypes[patternIndex];
        if (effect.type == VLS::LedEffectType::RunningText ||
            effect.type == VLS::LedEffectType::StroboEyes) {
            effect.matrix.enabled = true;
            if (effect.matrix.rows < 7)
                effect.matrix.rows = 7;
            if (effect.matrix.columns < 24)
                effect.matrix.columns = 24;
            SyncMatrixPixels(effect);
        } else if (effect.type == VLS::LedEffectType::StroboWave) {
            effect.stroboPanelStackEnabled = true;
            VLS::InitializeStroboWavePanelDefaults(effect);
            effect.stroboPanelCount = 5;
            effect.stroboPanelColumns = 21;
            effect.stroboPanelRows = 7;
            effect.stroboPanelGapRows = 2;
            effect.matrix.enabled = true;
            effect.matrix.columns = 21;
            effect.matrix.rows = 39;
            effect.matrix.canvasEnabled = true;
            effect.matrix.canvasColumns = 21;
            effect.matrix.canvasRows = 39;
            effect.matrix.canvasOffsetColumn = 0;
            effect.matrix.canvasOffsetRow = 0;
            SyncMatrixPixels(effect);
        }
        changed = true;
    }

    if (effect.type == VLS::LedEffectType::RunningText) {
        if (g_runningTextBufferEffect != &effect) {
            std::memset(g_runningTextBuffer, 0, sizeof(g_runningTextBuffer));
            std::strncpy(g_runningTextBuffer, effect.text.c_str(), sizeof(g_runningTextBuffer) - 1);
            g_runningTextBufferEffect = &effect;
        }
        ImGui::TextWrapped("Current message: %s", g_runningTextBuffer[0] ? g_runningTextBuffer : "(empty)");
        if (ImGui::Button(g_runningTextKeyboardOpen ? "Hide Virtual Keyboard" : "Open Virtual Keyboard", ImVec2(230.0f, 44.0f)))
            g_runningTextKeyboardOpen = !g_runningTextKeyboardOpen;
        if (g_runningTextKeyboardOpen)
            DrawTouchKeyboard(g_runningTextBuffer, sizeof(g_runningTextBuffer), effect.text, changed);
        if (ImGui::Button("Add Current Text to Playlist") &&
            !effect.text.empty() && effect.textPlaylist.size() < 24) {
            effect.textPlaylist.push_back(effect.text);
            effect.textPlaylistIndex = static_cast<uint8_t>(effect.textPlaylist.size() - 1u);
            changed = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Remove Selected") &&
            !effect.textPlaylist.empty() && effect.textPlaylistIndex < effect.textPlaylist.size()) {
            effect.textPlaylist.erase(effect.textPlaylist.begin() + effect.textPlaylistIndex);
            if (effect.textPlaylistIndex >= effect.textPlaylist.size())
                effect.textPlaylistIndex = effect.textPlaylist.empty() ? 0 :
                    static_cast<uint8_t>(effect.textPlaylist.size() - 1u);
            changed = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Clear Playlist") && !effect.textPlaylist.empty()) {
            effect.textPlaylist.clear();
            effect.textPlaylistIndex = 0;
            changed = true;
        }
        ImGui::Text("Playlist: %u / 24", static_cast<unsigned>(effect.textPlaylist.size()));
        static const char* textPlaybackNames[] = {"Manual", "Automatic", "Sequence"};
        int textPlayback = static_cast<int>(effect.textPlayback);
        if (ImGui::Combo("Text Playback", &textPlayback, textPlaybackNames,
                         IM_ARRAYSIZE(textPlaybackNames))) {
            effect.textPlayback = static_cast<VLS::RunningTextPlaybackMode>(textPlayback);
            changed = true;
        }
        if (!effect.textPlaylist.empty()) {
            int playlistIndex = effect.textPlaylistIndex;
            if (ImGui::SliderInt("Manual Playlist Item", &playlistIndex, 0,
                                 static_cast<int>(effect.textPlaylist.size() - 1u))) {
                effect.textPlaylistIndex = static_cast<uint8_t>(playlistIndex);
                changed = true;
            }
        }
        int textInterval = static_cast<int>(effect.textSequenceIntervalMs);
        if (ImGui::SliderInt("Text Change Interval (ms)", &textInterval, 500, 30000)) {
            effect.textSequenceIntervalMs = static_cast<uint32_t>(textInterval);
            changed = true;
        }
        ImGui::TextWrapped("Each Running Text effect layer has its own text, playlist, font, color, speed and matrix. Add another Running Text effect layer to display independent messages together.");
        changed |= ImGui::SliderFloat("Text Spacing", &effect.textSpacing, 0.25f, 3.0f);
        changed |= ImGui::SliderFloat("Font Size", &effect.textScale, 0.35f, 2.0f);
        ImGui::TextWrapped("For clear small text, keep Font Size around 0.65 or higher. Very small glyphs merge because each LED is one physical pixel; increase Matrix Columns for finer detail.");
        if (g_runningFontBufferEffect != &effect) {
            std::memset(g_runningFontBuffer, 0, sizeof(g_runningFontBuffer));
            std::strncpy(g_runningFontBuffer, effect.fontName.c_str(), sizeof(g_runningFontBuffer) - 1);
            g_runningFontBufferEffect = &effect;
        }
        static const char* fontChoices[] = {
            "Default", "Bold", "Italic", "Condensed", "Outline", "Wide",
            "Custom Bitmap (.vlsfont)", "TrueType (.ttf)"
        };
        static const char* fontIds[] = {
            "default", "bold", "italic", "condensed", "outline", "wide"
        };
        int fontChoice = 6;
        if (effect.fontName.size() > 4 && effect.fontName.compare(0, 4, "ttf_") == 0) {
            fontChoice = 7;
            std::strncpy(g_runningFontBuffer, effect.fontName.c_str() + 4,
                         sizeof(g_runningFontBuffer) - 1);
        } else {
            for (int i = 0; i < 6; ++i) {
                if (effect.fontName == fontIds[i]) { fontChoice = i; break; }
            }
        }
        if (ImGui::Combo("Bitmap Font", &fontChoice, fontChoices, IM_ARRAYSIZE(fontChoices))) {
            if (fontChoice >= 0 && fontChoice < 6) {
                effect.fontName = fontIds[fontChoice];
            } else if (fontChoice == 6) {
                bool wasBuiltIn = false;
                for (int i = 0; i < 6; ++i)
                    wasBuiltIn = wasBuiltIn || effect.fontName == fontIds[i];
                if (wasBuiltIn || effect.fontName.compare(0, 4, "ttf_") == 0)
                    effect.fontName.clear();
            } else if (fontChoice == 7) {
                effect.fontName = "ttf_custom";
            }
            g_runningFontBufferEffect = nullptr;
            changed = true;
        }

        if (fontChoice == 6) {
            if (g_runningFontBufferEffect != &effect) {
                std::memset(g_runningFontBuffer, 0, sizeof(g_runningFontBuffer));
                std::strncpy(g_runningFontBuffer, effect.fontName.c_str(),
                             sizeof(g_runningFontBuffer) - 1);
                g_runningFontBufferEffect = &effect;
            }
            if (ImGui::InputText("Custom Bitmap Font Name", g_runningFontBuffer,
                                 sizeof(g_runningFontBuffer))) {
                effect.fontName = g_runningFontBuffer;
                changed = true;
            }
        } else if (fontChoice == 7) {
            std::vector<std::string> availableFonts;
            if (VLS::ProfileStorage::ListFontTrueType(availableFonts) &&
                !availableFonts.empty()) {
                std::vector<const char*> fontItems;
                fontItems.reserve(availableFonts.size());
                int selectedFont = 0;
                const std::string activeName =
                    effect.fontName.size() > 4 && effect.fontName.compare(0, 4, "ttf_") == 0
                        ? effect.fontName.substr(4) : std::string();
                bool activeFontFound = false;
                for (size_t i = 0; i < availableFonts.size(); ++i) {
                    fontItems.push_back(availableFonts[i].c_str());
                    if (availableFonts[i] == activeName) {
                        selectedFont = static_cast<int>(i);
                        activeFontFound = true;
                    }
                }
                if (!activeFontFound) {
                    effect.fontName = std::string("ttf_") + availableFonts[0];
                    changed = true;
                }
                if (ImGui::Combo("Installed TTF Font", &selectedFont,
                                 fontItems.data(), static_cast<int>(fontItems.size()))) {
                    if (selectedFont >= 0 &&
                        static_cast<size_t>(selectedFont) < availableFonts.size()) {
                        effect.fontName = std::string("ttf_") + availableFonts[selectedFont];
                        changed = true;
                    }
                }
                ImGui::TextWrapped("Font files are read directly from VehicleLEDSystem/fonts/. No import or path typing is needed.");
            } else {
                ImGui::TextWrapped("No valid .ttf files found. Put your .ttf files directly inside VehicleLEDSystem/fonts/, then reopen this menu.");
            }
        }
        ImGui::TextWrapped("Built-in bitmap styles, custom .vlsfont and installed .ttf fonts are supported.");

        if (g_runningTextureBufferEffect != &effect) {
            std::memset(g_runningTextureBuffer, 0, sizeof(g_runningTextureBuffer));
            std::strncpy(g_runningTextureBuffer, effect.textureName.c_str(), sizeof(g_runningTextureBuffer) - 1);
            g_runningTextureCustomSelection =
                !effect.textureName.empty() && effect.textureName != "demo";
            g_runningTextureBufferEffect = &effect;
        }
        static const char* textureChoices[] = {"(No Texture)", "demo", "Custom..."};
        int textureChoice = g_runningTextureCustomSelection ? 2 :
            (effect.textureName.empty() ? 0 : (effect.textureName == "demo" ? 1 : 2));
        if (ImGui::Combo("Matrix Texture", &textureChoice, textureChoices, IM_ARRAYSIZE(textureChoices))) {
            if (textureChoice == 0) {
                effect.textureName.clear();
                g_runningTextureCustomSelection = false;
            } else if (textureChoice == 1) {
                effect.textureName = "demo";
                g_runningTextureCustomSelection = false;
            } else {
                effect.textureName.clear();
                g_runningTextureCustomSelection = true;
            }
            g_runningTextureBufferEffect = nullptr;
            changed = true;
        }
        if (g_runningTextureCustomSelection) {
            if (g_runningTextureBufferEffect != &effect) {
                std::memset(g_runningTextureBuffer, 0, sizeof(g_runningTextureBuffer));
                std::strncpy(g_runningTextureBuffer, effect.textureName.c_str(), sizeof(g_runningTextureBuffer) - 1);
                g_runningTextureBufferEffect = &effect;
            }
            if (ImGui::InputText("Custom Texture Name", g_runningTextureBuffer, sizeof(g_runningTextureBuffer))) {
                effect.textureName = g_runningTextureBuffer;
                changed = true;
            }
        }
        ImGui::TextWrapped("Bundled choice: demo.ppm. Custom P3 PPM files belong in VehicleLEDSystem/textures/.");
        static const char* textMotionNames[] = {"Scroll Left", "Scroll Right", "Bounce Horizontal", "Scroll Up", "Scroll Down", "Bounce Vertical", "Static / Center"};
        int textMotionIndex = static_cast<int>(effect.textMotion);
        if (ImGui::Combo("Text Motion", &textMotionIndex, textMotionNames, 7)) {
            if (textMotionIndex < 0) textMotionIndex = 0;
            if (textMotionIndex > 6) textMotionIndex = 6;
            effect.textMotion = static_cast<VLS::RunningTextMotion>(textMotionIndex);
            changed = true;
        }
        ImGui::TextWrapped("Choose Pattern > Running Text, open the touch keyboard, type your message, then tap DONE and Save Profile.");
        static const char* textLaserNames[] = {"Off", "Laser Write", "Laser Weld"};
        int textLaserIndex = effect.motionPattern == VLS::LedMotionPattern::LaserWrite ? 1 :
            (effect.motionPattern == VLS::LedMotionPattern::LaserWeld ? 2 : 0);
        if (ImGui::Combo("Text Laser Effect", &textLaserIndex, textLaserNames, 3)) {
            effect.motionPattern = textLaserIndex == 1
                ? VLS::LedMotionPattern::LaserWrite
                : (textLaserIndex == 2 ? VLS::LedMotionPattern::LaserWeld
                                       : VLS::LedMotionPattern::LeftToRight);
            changed = true;
        }
        ImGui::TextWrapped("Laser Write reveals the moving text with a bright beam; Laser Weld adds a hotter head and a fading spark trail.");
    }

    if (effect.type == VLS::LedEffectType::RunningText ||
        effect.type == VLS::LedEffectType::StroboEyes) {
        if (!effect.matrix.enabled) {
            effect.matrix.enabled = true;
            changed = true;
        }
        const uint16_t minimumRows =
            effect.type == VLS::LedEffectType::StroboEyes ? 12u : 7u;
        const uint16_t minimumColumns =
            effect.type == VLS::LedEffectType::StroboEyes ? 32u : 24u;
        if (effect.matrix.rows < minimumRows) {
            effect.matrix.rows = minimumRows;
            changed = true;
        }
        if (effect.matrix.columns < minimumColumns) {
            effect.matrix.columns = minimumColumns;
            changed = true;
        }
        const size_t expectedPixels =
            static_cast<size_t>(effect.matrix.columns) * effect.matrix.rows;
        if (effect.matrix.pixels.size() != expectedPixels) {
            SyncMatrixPixels(effect);
            changed = true;
        }
    }

    if (effect.type != VLS::LedEffectType::StroboEyes &&
        effect.type != VLS::LedEffectType::RunningText) {
        static const char* motionNames[] = {
            "Left to Right", "Right to Left", "Center Out", "Edges to Center",
            "Zoom In", "Zoom Out", "Fade In", "Fade Out", "Rolling",
            "Flow", "Wave", "Diagonal", "Ripple", "Pulse",
            "Alternate Rows", "Alternate Columns", "Checkerboard",
            "Windmill", "Spiral", "Starburst", "Laser Write", "Laser Weld",
            "Horizontal Sweep - Left", "Horizontal Sweep - Right",
            "Vertical Sweep - Up", "Vertical Sweep - Down", "Opposing Sweep Fronts",
            "Center Collision", "Center Burst", "Diagonal + Collision", "Diagonal + Center Burst",
            "Multi Collision", "Cross Burst", "Radial Burst", "Ping-Pong",
            "Mirror Reflection", "Reflective Wave", "Collision Rebound", "Center Split",
            "Dual Flow", "Mirror Diagonal - Basic", "Double Rebound",
            "Vertical Sweep", "Side Collision", "Corner Burst",
            "Twin Spiral", "Orbit Ring",
            "Meteor Shower", "Comet Chase", "Knight Scanner", "Heartbeat",
            "Aurora Flow", "Prism Pulse", "Flame Flicker", "Waterfall",
            "Vortex", "Single Panel Flutter Wave",
            "Orbiting Beacons", "Curved Sweep", "Square Expand", "Square Collapse",
            "Circle Expand", "Circle Collapse", "Triangle Converge", "Comet Orbit",
            "Ladder Switch - Smooth Transit", "Chevron Cascade", "Ladder Switch - Runner",
            "Multi-Axis Center Burst", "Mirror Diagonal - Triple Wave", "Segmented Center Expand",
            "Accumulate Left to Right", "Accumulate Right to Left",
            "Accumulate Center Out", "Accumulate Edges to Center",
            "Side Anchored - Center Slider", "Center Anchored - Side Sliders",
            "Tetris Drop", "DNA Helix", "Morse Signal", "Glyph Morph",
            "Pixel Shuffle", "Equalizer Bars", "Cellular Pulse",
            "Ladder Switch - Reverse", "Ladder Switch - Center Out",
            "Ladder Switch - Center In", "Ladder Switch - Dual Runner",
            "Gatling Gun", "Ladder Switch - Diagonal Relay",
            "Ladder Switch - Vertical Relay", "Ladder Switch - Alternating Relay",
            "Mirror Diagonal - Cross", "Mirror Diagonal - Converge",
            "Mirror Diagonal - Diverge", "Segmented Flutter Wave",
            "Mirror Diagonal - Reverse", "Mirror Diagonal - Double",
            "Mirror Diagonal - Diamond", "Bullet Barrage",
            "Dual Counter-Rotating Windmills", "Dual Bar Converge & Return",
            "Double Segmented Flutter Wave", "Triple Segmented Flutter Wave",
            "Five Dragons - Sequential Assault", "Five Dragons - Teleport Return",
            "Panel Flutter Wave (3 / 5 / 7)", "Paired Panel Flutter (6 / 10 / 14)",
            "Paired Flutter V2 - Center Gap",
            "Paired Flutter V3 - Traveling Center LED",
            "Paired Flutter V4 - Quad Pair (12 / 20 / 28)",
            "Reserved", "Box Crossfire", "Box Split Burst",
            "Chevron Double Runner", "Chevron Triple Runner",
            "Chevron Double Opposing Pair", "Chevron Triple Opposing Pair",
            "Chevron Fade Trail", "Chevron Delayed Cascade",
            "Chevron Teleport Burst", "Chevron Spiral Vortex",
            "Dot Spiral", "Twin Dot Vortex", "Diamond Expansion Pulse",
            "Twin-Stream Serpentine", "Quad-Stream Serpentine",
            "Twin-Stream Curved Pull", "Quad-Stream Curved Pull", "Nested Frame Breathing", "Dragon Orbit Flutter",
            "Pinball Ricochet", "Starburst Folding", "Mechanical Iris",
            "Holographic Dimension", "Holographic Kaleidoscope", "Diamond Wave Cascade",
            "Pair Panel Flutter Wave",
            "Ribbon Exchange", "Crossing Currents",
            "Tilted Ribbon", "Rolling Panel",
            "Depth-Shift Window Layers", "Folded Sweep",
            "Twin-Front Sweep Bounce", "Staggered Rainfall Cascade", "Mirror Split Passage",
            "Shutter Bloom", "Sliding Panel Exchange",
            "W - Slide", "W - Scroll", "W - Wipe", "W - Mirror",
            "X - Slide", "X - Scroll", "X - Wipe", "X - Mirror",
            "[] - Slide", "[] - Scroll", "[] - Wipe", "[] - Mirror",
            "◇ - Slide", "◇ - Scroll", "◇ - Wipe", "◇ - Mirror",
            "Diamond Ripple", "W Ripple",
            "Ripple - Top Half Circle", "Ripple - Bottom Half Circle",
            "Ripple - Left Half Circle", "Ripple - Right Half Circle",
            "Rocket - Wipe", "Rocket - Bounce", "Rocket - Chase", "Rocket - Convoy",
            "Multi-Source Ripple", "Rectangular Ripple", "Diagonal Interference",
            "Traveling Wavefront Lanes", "Cross Ripple", "Boundary Rebound Ripple",
            "Cascading Ripple Field", "Continuous Pleat Transit", "Book Fold",
            "Diagonal Hinge Fold", "Retired Matrix Slot", "Zipper Fold",
            "Pleated Fold",
            "Pixel Waterwheel", "Fractal Tree Growth", "Pixel Tidal Current",
            "Molecular Bond Exchange", "Knight's Tour March", "Falling Leaf Drift",
        };
        changed |= DrawMotionPatternSelector(
            "Motion Family", "Motion Variant", effect.motionPattern,
            motionNames, IM_ARRAYSIZE(motionNames));
        ImGui::TextWrapped("Matrix slot retired: legacy saved profiles now display Ribbon Sweep Transit instead.");
        ImGui::TextWrapped("Pixel Waterwheel: six broad LED paddles rotate around a fixed axle in one continuous, seamless cycle.");
        ImGui::TextWrapped("Fractal Tree Growth: the trunk grows into four branching tiers, then retracts in reverse order with eased endpoints.");
        ImGui::TextWrapped("Pixel Tidal Current: three broad curved current lanes flow in alternating directions, with crests passing continuously across the shared canvas.");
        ImGui::TextWrapped("Molecular Bond Exchange: seven bright atoms remain visible while ring bonds and cross-links smoothly exchange strength.");
        ImGui::TextWrapped("Knight's Tour March: one bright pixel follows a closed 64-square chess-knight route, with smooth L-turns and a short fading trail.");
        ImGui::TextWrapped("Falling Leaf Drift: three tapered leaves float down curved paths and fade invisibly at the loop seam before reappearing.");
        ImGui::TextWrapped("Diamond Expansion Pulse: one broad diamond outline expands from the center to the canvas edges, then contracts smoothly along the same path.");
        ImGui::TextWrapped("Starburst Folding: eight blades are assembled from hub to tip cell by cell; alternating blades lag, extend, then fold back toward the hub.");
        ImGui::TextWrapped("Nested Frame Breathing: four rectangular frames are traced by matrix cells in sequence, expand to the edges, then contract inward.");
        ImGui::TextWrapped("Diamond Wave Cascade: four clear diamond contours expand and contract in a staggered sequence, creating a flowing outward wave.");
        ImGui::TextWrapped("Ribbon Exchange: two broad curved ribbons slide through each other, exchanging curvature and vertical positions.");
        ImGui::TextWrapped("Crossing Currents: two broad flowing fronts travel in opposite directions, with a continuously drifting crossing point.");
        ImGui::TextWrapped("Tilted Ribbon: one wide ribbon translates diagonally while its tilt and curvature change together in a closed loop.");
        ImGui::TextWrapped("Rolling Panel: one broad frame rolls along an elliptical path while its width and height trade proportions.");
        ImGui::TextWrapped("Parallax Windows: four nested frames drift on linked elliptical paths, with depth offsets and gentle breathing.");
        ImGui::TextWrapped("Folded Sweep: a wide travelling fold moves diagonally, exchanging crest and trough with a softer lagging fold.");
        ImGui::TextWrapped("Twin-Front Sweep Bounce: two broad curved fronts approach, pass through the center, then exchange sides with a smooth continuous bounce.");
        ImGui::TextWrapped("Staggered Rainfall Cascade: crisp rectangular Sliding Panel Exchange blocks in the 3/5/7 segments of both side columns; the center shows two opposing diagonal rainfall streams, then a pair of mirrored moving diamond outlines. Side exchange remains active throughout.");
        ImGui::TextWrapped("Mirror Split Passage: mirrored polygon walls open a central corridor, drift diagonally, then glide back together with a soft elastic return.");
        ImGui::TextWrapped("Shutter Bloom: four broad shutter leaves open in multiple stages, vary their diagonal emphasis, then close with a smooth elastic return.");
        ImGui::TextWrapped("Sliding Panel Exchange: two broad rectangular panels glide on linked diagonal paths, exchange upper/lower positions and return in a seamless loop.");
        ImGui::TextWrapped("W / X / [] / ◇ Slide: broad geometry travels horizontally with a soft vertical bow and delayed echoes. Scroll sends a continuous diagonal procession of repeated forms. Wipe traces each geometry along its own sweep axis with a visible moving front. Mirror splits the shape into synchronized opposing copies that separate, tilt and return.");
        ImGui::TextWrapped("Diamond Ripple expands and contracts three staggered diamond contours from the center. W Ripple does the same with three nested W-shaped contours. Both use a shared canvas clock and smooth, seamless breathing cycles.");
        ImGui::TextWrapped("Checkerboard Mountain Rise now builds a filled mountain silhouette with four moving checkerboard terraces, a visible summit and mirrored upward/downward travel.");
        ImGui::TextWrapped("Dragon Orbit Flutter divides each panel into three virtual columns: opposing vertical dragons on the sides and two counter-rotating, fading spiral dragons emerging from the center.");
        ImGui::TextWrapped("Chevron family: bare > / < glyphs physically travel. Double/triple runners, opposing pairs, fading trails and delayed launches are per-panel.");
        ImGui::TextWrapped("Box Crossfire sends two compact rectangular frames across one another with short, capped trails. Box Split Burst expands a centered rectangular frame toward both sides.");
        ImGui::TextWrapped("Collision / Burst: Multi Collision, Cross Burst and Radial Burst add intersecting or expanding fronts. Rebound patterns bounce after impact; Reflection patterns reverse or mirror their wave direction.");
        ImGui::TextWrapped("Laser Write draws a moving beam with a fading trace. Laser Weld adds a hot core and spark-like trail. Color Style controls the beam palette.");
        ImGui::TextWrapped("Orbiting Beacons sends three light points around a ring. Curved Sweep bends its travelling front; Square / Circle Expand and Collapse move frames between center and edges.");
        ImGui::TextWrapped("Gatling Gun remains a per-panel effect. Bullet Barrage is a separate slow rotating spiral across Shared Canvas.");
        ImGui::TextWrapped("Segmented Flutter Wave v1 is the approved single serpentine sweep. Double and Triple add two or three undulating passes. Panel Flutter Wave creates one coordinated wave per selected panel; Paired Panel Flutter mirrors two waves left/right. Paired V2 adds a clear center gap; V3 sends a circular LED beacon vertically through that gap; V4 creates two wave lanes on each side (12 / 20 / 28 total for 3 / 5 / 7 panels). All paired variants follow the selected panel count on Shared Canvas. Five Dragons patterns retain their staggered paired-lane behavior.");
        ImGui::TextWrapped("Anchored sliders keep the selected anchor points lit while the remaining element(s) slide between or away from them.");
        ImGui::TextWrapped("Additional visual behaviors: DNA Helix keeps two interwoven rails; Morse Signal flashes a timed dot/dash code; Glyph Morph transforms a large geometric symbol; Pixel Shuffle lights cells in a randomized permutation; Equalizer Bars animate independent bar heights.");

        if (effect.type == VLS::LedEffectType::StroboWave) {
            ImGui::Separator();
            ImGui::Text("STROBO WAVE - MULTI PANEL STACK");
            effect.stroboPanelStackEnabled = true;
            static const char* countNames[] = {"3 Panels", "5 Panels", "7 Panels"};
            int countChoice = effect.stroboPanelCount == 3 ? 0 :
                (effect.stroboPanelCount == 7 ? 2 : 1);
            if (ImGui::Combo("Strobo Panel Count", &countChoice,
                             countNames, IM_ARRAYSIZE(countNames))) {
                effect.stroboPanelCount = countChoice == 0 ? 3 :
                    (countChoice == 2 ? 7 : 5);
                changed = true;
            }
            int panelColumns = effect.stroboPanelColumns;
            int panelRows = effect.stroboPanelRows;
            int panelGap = effect.stroboPanelGapRows;
            if (ImGui::SliderInt("Panel Width (Columns)", &panelColumns, 3, 64)) changed = true;
            if (ImGui::SliderInt("Panel Height (Rows)", &panelRows, 3, 24)) changed = true;
            if (ImGui::SliderInt("Panel Gap (Rows)", &panelGap, 0, 8)) changed = true;
            // Keep the full logical grid under the 4096-pixel safety budget.
            while (static_cast<uint32_t>(panelColumns) *
                    (static_cast<uint32_t>(effect.stroboPanelCount) * panelRows +
                     static_cast<uint32_t>(effect.stroboPanelCount - 1) * panelGap) > 4096u) {
                if (panelGap > 0) --panelGap;
                else if (panelRows > 3) --panelRows;
                else if (panelColumns > 3) --panelColumns;
                else break;
            }
            effect.stroboPanelColumns = static_cast<uint16_t>(panelColumns);
            effect.stroboPanelRows = static_cast<uint16_t>(panelRows);
            effect.stroboPanelGapRows = static_cast<uint8_t>(panelGap);
            if (ImGui::Checkbox("Optional Strobe Flash", &effect.stroboFlashEnabled))
                changed = true;
            ImGui::TextWrapped("Off by default: motion patterns run continuously without an imposed on/off pulse. Enable this only when a classic blinking strobe is desired.");
            if (effect.stroboFlashEnabled) {
                int flashPeriod = static_cast<int>(effect.stroboFlashPeriodMs);
                if (ImGui::SliderInt("Flash Period (ms)", &flashPeriod, 100, 2000))
                    changed = true;
                effect.stroboFlashPeriodMs = static_cast<uint32_t>(flashPeriod);
            }

            const uint32_t totalRows =
                effect.stroboPanelCount * effect.stroboPanelRows +
                (effect.stroboPanelCount - 1u) * effect.stroboPanelGapRows;
            effect.matrix.enabled = true;
            effect.matrix.columns = effect.stroboPanelColumns;
            effect.matrix.rows = static_cast<uint16_t>(totalRows);
            effect.matrix.canvasEnabled = true;
            effect.matrix.canvasColumns = effect.stroboPanelColumns;
            effect.matrix.canvasRows = static_cast<uint16_t>(totalRows);
            effect.matrix.canvasOffsetColumn = 0;
            effect.matrix.canvasOffsetRow = 0;
            ImGui::Text("Stack: %d separate panels | %d x %d pixels each | total grid %d x %d",
                static_cast<int>(effect.stroboPanelCount),
                static_cast<int>(effect.stroboPanelColumns),
                static_cast<int>(effect.stroboPanelRows),
                static_cast<int>(effect.matrix.columns),
                static_cast<int>(effect.matrix.rows));
            static const char* compositionNames[] = {
                "Unified Motion", "Coordinate Motion", "Custom / Independent Motion"
            };
            // Composition is a persistent player choice. Shared Canvas is
            // selected by the active motion pattern at runtime; it must not
            // overwrite or hide the panel composition mode.
            // Ordinary Gatling Gun defaults to coordinated per-panel motion.
            if (effect.motionPattern == VLS::LedMotionPattern::GatlingGun &&
                effect.stroboCompositionMode == VLS::PanelMotionCompositionMode::UnifiedGeometry) {
                effect.stroboCompositionMode = VLS::PanelMotionCompositionMode::CoordinatedMotion;
                changed = true;
            }
            int compositionMode = static_cast<int>(effect.stroboCompositionMode);
            if (ImGui::Combo("Panel Motion Composition", &compositionMode,
                             compositionNames, IM_ARRAYSIZE(compositionNames))) {
                effect.stroboCompositionMode =
                    static_cast<VLS::PanelMotionCompositionMode>(compositionMode);
                changed = true;
            }
            if (effect.stroboCompositionMode ==
                VLS::PanelMotionCompositionMode::UnifiedGeometry) {
                ImGui::TextWrapped("Unified Motion: all panels follow the active main pattern on one shared phase and continuous canvas. Per-panel overrides, direction, density and phase offsets are bypassed for this mode.");
            } else if (effect.stroboCompositionMode ==
                       VLS::PanelMotionCompositionMode::CoordinatedMotion) {
                ImGui::TextWrapped("Coordinate Motion: control follows the active pattern group. Per-panel patterns use their own panel coordinates and settings; when a Shared Canvas pattern becomes active, it temporarily takes control of the complete canvas and per-panel motion pauses. When the sequence returns to a per-panel pattern, each panel resumes its own motion settings automatically.");
            } else {
                ImGui::TextWrapped("Custom / Independent Motion: each panel uses its own local pattern, direction, density and phase without forcing one continuous global shape.");
            }
            if (effect.matrix.pixels.size() !=
                static_cast<size_t>(effect.matrix.columns) * effect.matrix.rows) {
                SyncMatrixPixels(effect);
                changed = true;
            }

            static const char* motionNames[] = {
                "Left to Right", "Right to Left", "Center Out", "Edges to Center",
                "Zoom In", "Zoom Out", "Fade In", "Fade Out", "Rolling", "Flow",
                "Wave", "Diagonal", "Ripple", "Pulse", "Alternate Rows",
                "Alternate Columns", "Checkerboard", "Windmill", "Spiral",
                "Starburst", "Laser Write", "Laser Weld", "Chevron Runner - Left", "Chevron Runner - Right",
                "Chevron Runner - Up", "Chevron Runner - Down", "Chevron Opposing Pair", "Center Collision",
                "Center Burst", "Diagonal + Collision", "Diagonal + Center Burst",
                "Multi Collision", "Cross Burst", "Radial Burst", "Ping-Pong",
                "Mirror Reflection", "Reflective Wave", "Collision Rebound",
                "Center Split", "Dual Flow", "Mirrored Diagonal", "Double Rebound",
                "Vertical Sweep", "Side Collision", "Corner Burst", "Twin Spiral",
                "Orbit Ring", "Meteor Shower", "Comet Chase", "Knight Scanner",
                "Heartbeat", "Aurora Flow", "Prism Pulse", "Flame Flicker", "Waterfall",
                "Vortex", "Single Flutter Wave (Per Panel)", "Orbiting Beacons", "Curved Sweep",
                "Square Expand", "Square Collapse", "Circle Expand", "Circle Collapse",
                "Triangle Converge", "Comet Orbit", "Ladder Switch - Pulse Rungs",
                "Chevron Cascade", "Ladder Switch - Runner", "Multi-Axis Center Burst",
                "Triple Mirror Wave", "Segmented Center Expand",
                "Accumulate Left to Right", "Accumulate Right to Left",
                "Accumulate Center Out", "Accumulate Edges to Center",
                "Side Anchored - Center Slider", "Center Anchored - Side Sliders"
            };
            static const char* directionNames[] = {
                "Left to Right", "Right to Left", "Top to Bottom", "Bottom to Top",
                "Diagonal Down", "Diagonal Up", "Center Out", "Edges to Center"
            };
            static const char* densityNames[] = {"Adaptive", "Fixed", "Scalable", "Custom"};
            static const char* panelNames[] = {
                "Panel 1", "Panel 2", "Panel 3", "Panel 4",
                "Panel 5", "Panel 6", "Panel 7"
            };
            static int selectedPanel = 0;
            selectedPanel = std::max(0, std::min(
                selectedPanel, static_cast<int>(effect.stroboPanelCount) - 1));
            if (ImGui::Combo("Configure Panel", &selectedPanel,
                             panelNames, effect.stroboPanelCount)) {
                changed = true;
            }
            VLS::StroboWavePanelConfig& panel =
                effect.stroboPanels[static_cast<size_t>(selectedPanel)];
            changed |= ImGui::Checkbox("Panel Enabled", &panel.enabled);
            const bool coordinatedMode = effect.stroboCompositionMode ==
                VLS::PanelMotionCompositionMode::CoordinatedMotion;
            const bool independentMode = effect.stroboCompositionMode ==
                VLS::PanelMotionCompositionMode::IndependentMotion;
            if (coordinatedMode) {
                changed |= ImGui::Checkbox("Override Main Motion Pattern",
                    &panel.useCustomMotionPattern);
                if (!panel.useCustomMotionPattern) {
                    ImGui::TextWrapped("This panel inherits the main Motion Pattern. Enable Override to edit its pattern, direction, density, phase and mirror orientation.");
                }
            }
            if (independentMode || (coordinatedMode && panel.useCustomMotionPattern)) {
                ImGui::Separator();
                ImGui::Text("Panel Override - Mirror");
                changed |= ImGui::Checkbox("Mirror Horizontal##panel", &panel.mirrorHorizontal);
                changed |= ImGui::Checkbox("Mirror Vertical##panel", &panel.mirrorVertical);
            }
            if (independentMode || (coordinatedMode && panel.useCustomMotionPattern)) {
                changed |= DrawMotionPatternSelector(
                    "Panel Motion Family", "Panel Motion Variant",
                    panel.motionPattern, motionNames, IM_ARRAYSIZE(motionNames));
                int panelDirection = static_cast<int>(panel.direction);
                if (ImGui::Combo("Panel Direction", &panelDirection,
                                 directionNames, IM_ARRAYSIZE(directionNames))) {
                    panel.direction = static_cast<VLS::LedColorDirection>(panelDirection);
                    changed = true;
                }
                int densityMode = static_cast<int>(panel.densityMode);
                if (ImGui::Combo("Panel Density Mode", &densityMode,
                                 densityNames, IM_ARRAYSIZE(densityNames))) {
                    panel.densityMode = static_cast<VLS::MotionDensityMode>(densityMode);
                    changed = true;
                }
                changed |= ImGui::SliderFloat("Panel Density X", &panel.densityX, 0.25f, 4.0f);
                changed |= ImGui::SliderFloat("Panel Density Y", &panel.densityY, 0.25f, 4.0f);
            }
            if (independentMode || (coordinatedMode && panel.useCustomMotionPattern)) {
                changed |= ImGui::SliderFloat("Panel Phase Offset", &panel.phaseOffset, -1.0f, 1.0f);
            }
        }
    } else if (effect.type == VLS::LedEffectType::StroboEyes) {
        ImGui::Separator();
        ImGui::Text("STROBO EYES - Texture-Based Renderer");

        static const char* eyeShapeNames[] = {
            "Original / Default / Normal", "Round", "Sleepy", "Angry", "Half-Circle"
        };
        int eyeShape = static_cast<int>(effect.eyeShape);
        if (ImGui::Combo("Eye Shape", &eyeShape,
                         eyeShapeNames, IM_ARRAYSIZE(eyeShapeNames))) {
            effect.eyeShape = static_cast<VLS::EyeShape>(eyeShape);
            changed = true;
        }

        static const char* eyeMotionNames[] = {
            "Idle / Natural", "Look Left", "Look Right", "Look Up", "Look Down",
            "Look Up-Left", "Look Up-Right", "Look Down-Left", "Look Down-Right",
            "Scan", "Shake", "Wink"
        };
        int eyeMotion = static_cast<int>(effect.eyeMotion);
        if (ImGui::Combo("Eye Movement", &eyeMotion, eyeMotionNames,
                         IM_ARRAYSIZE(eyeMotionNames))) {
            effect.eyeMotion = static_cast<VLS::EyeMotion>(eyeMotion);
            changed = true;
        }
        static const char* eyePlaybackNames[] = {
            "Manual", "Automatic", "Sequential", "Random"
        };
        int eyePlayback = static_cast<int>(effect.eyeMotionPlayback);
        if (ImGui::Combo("Movement Playback", &eyePlayback, eyePlaybackNames, 4)) {
            effect.eyeMotionPlayback = static_cast<VLS::MotionPlaybackMode>(eyePlayback);
            changed = true;
        }
        if (effect.eyeMotionPlayback != VLS::MotionPlaybackMode::Manual) {
            int movementInterval = static_cast<int>(effect.eyeMotionIntervalMs);
            if (ImGui::SliderInt("Movement Interval (ms)", &movementInterval, 500, 15000)) {
                effect.eyeMotionIntervalMs = static_cast<uint32_t>(movementInterval);
                changed = true;
            }
        }
        int blinkInterval = static_cast<int>(effect.eyeBlinkIntervalMs);
        if (ImGui::SliderInt("Blink Interval (ms)", &blinkInterval, 500, 8000)) {
            effect.eyeBlinkIntervalMs = static_cast<uint32_t>(blinkInterval);
            changed = true;
        }
        ImGui::Separator();
        ImGui::Text("IRIS ROTATION");
        changed |= ImGui::Checkbox("Enable Iris Rotation", &effect.eyeIrisRotationEnabled);
        static const char* irisRotationDirections[] = {
            "Clockwise", "Counter-Clockwise"
        };
        int irisRotationDirection = effect.eyeIrisRotationClockwise ? 0 : 1;
        if (ImGui::Combo("Iris Rotation Direction", &irisRotationDirection,
                         irisRotationDirections, IM_ARRAYSIZE(irisRotationDirections))) {
            effect.eyeIrisRotationClockwise = irisRotationDirection == 0;
            changed = true;
        }
        changed |= ImGui::Checkbox(
            "Opposite Rotation: Left / Right Eyes",
            &effect.eyeIrisRotationOppositeEyes);
        ImGui::TextWrapped("When enabled, the right iris rotates in the opposite direction to the left iris. Disabled keeps both irises synchronized.");
        changed |= ImGui::SliderFloat(
            "Iris Rotation Speed (deg/sec)", &effect.eyeIrisRotationSpeed,
            1.0f, 720.0f, "%.0f");
        if (ImGui::Button("Reset Iris Rotation", ImVec2(220.0f, 36.0f))) {
            effect.eyeIrisRotationEnabled = false;
            effect.eyeIrisRotationClockwise = true;
            effect.eyeIrisRotationOppositeEyes = false;
            effect.eyeIrisRotationSpeed = 90.0f;
            changed = true;
        }
        ImGui::TextWrapped("Rotates only the iris artwork around its own center. Pupil, gaze movement and blink remain independent.");

        ImGui::Separator();
        ImGui::Text("PAIRED EYEBROWS");
        changed |= ImGui::Checkbox("Enable Eyebrows", &effect.eyeEyebrowsEnabled);
        ImGui::TextWrapped("Use one transparent PNG containing both eyebrows side-by-side: textures/strobo_eyes/custom/eyebrows.png. Left half = left eyebrow; right half = right eyebrow.");
        static std::string eyebrowPngStatus;
        if (ImGui::Button("Load / Reload Paired Eyebrows PNG", ImVec2(300.0f, 42.0f))) {
            std::string eyebrowPng;
            if (!VLS::ProfileStorage::LoadEyeBrowsPng(eyebrowPng)) {
                eyebrowPngStatus = "eyebrows.png not found or could not be read.";
            } else if (eyebrowPng.size() < 24 ||
                static_cast<unsigned char>(eyebrowPng[0]) != 137u ||
                eyebrowPng.compare(1, 3, "PNG") != 0 ||
                eyebrowPng.compare(12, 4, "IHDR") != 0) {
                eyebrowPngStatus = "Invalid PNG header.";
            } else {
                const unsigned char* p = reinterpret_cast<const unsigned char*>(eyebrowPng.data());
                const uint32_t w = (static_cast<uint32_t>(p[16]) << 24) |
                    (static_cast<uint32_t>(p[17]) << 16) |
                    (static_cast<uint32_t>(p[18]) << 8) | p[19];
                const uint32_t h = (static_cast<uint32_t>(p[20]) << 24) |
                    (static_cast<uint32_t>(p[21]) << 16) |
                    (static_cast<uint32_t>(p[22]) << 8) | p[23];
                if (w < 2u || h < 2u || w > 1024u || h > 1024u || (w % 2u) != 0u) {
                    eyebrowPngStatus = "Use an even-width transparent PNG, maximum 1024x1024.";
                } else {
                    VLS::ProfileRenderer::InvalidateEyeTextureCache();
                    eyebrowPngStatus = "Paired eyebrows PNG loaded. GPU texture cache will refresh on the next frame.";
                }
            }
        }
        if (!eyebrowPngStatus.empty())
            ImGui::TextWrapped("%s", eyebrowPngStatus.c_str());
        ImGui::TextWrapped("Atur posisi alis relatif terhadap kanvas LED. Gunakan kontrol Both untuk menggeser kedua alis bersamaan.");
        ImGui::Separator();
        ImGui::Text("SIZE");
        changed |= ImGui::SliderFloat("Width", &effect.eyeEyebrowWidthScale, 0.25f, 4.0f, "%.2fx");
        changed |= ImGui::SliderFloat("Thickness", &effect.eyeEyebrowHeightScale, 0.5f, 6.0f, "%.2fx");

        ImGui::Separator();
        ImGui::Text("POSITION");
        changed |= ImGui::SliderFloat("X - Left", &effect.eyeEyebrowLeftOffsetX, -1.0f, 1.0f);
        changed |= ImGui::SliderFloat("X - Right", &effect.eyeEyebrowRightOffsetX, -1.0f, 1.0f);
        float bothRaise = (effect.eyeEyebrowLeftRaise + effect.eyeEyebrowRightRaise) * 0.5f;
        if (ImGui::SliderFloat("Y - Both (Up / Down)", &bothRaise, -1.0f, 1.0f)) {
            effect.eyeEyebrowLeftRaise = bothRaise;
            effect.eyeEyebrowRightRaise = bothRaise;
            changed = true;
        }
        changed |= ImGui::SliderFloat("Y - Left", &effect.eyeEyebrowLeftRaise, -1.0f, 1.0f);
        changed |= ImGui::SliderFloat("Y - Right", &effect.eyeEyebrowRightRaise, -1.0f, 1.0f);
        changed |= ImGui::SliderFloat("Z - Left", &effect.eyeEyebrowLeftOffsetZ, -1.0f, 1.0f);
        changed |= ImGui::SliderFloat("Z - Right", &effect.eyeEyebrowRightOffsetZ, -1.0f, 1.0f);
        if (ImGui::Button("Reset Position", ImVec2(190.0f, 40.0f))) {
            effect.eyeEyebrowLeftOffsetX = 0.0f;
            effect.eyeEyebrowRightOffsetX = 0.0f;
            effect.eyeEyebrowLeftOffsetZ = 0.0f;
            effect.eyeEyebrowRightOffsetZ = 0.0f;
            effect.eyeEyebrowLeftRaise = 0.0f;
            effect.eyeEyebrowRightRaise = 0.0f;
            effect.eyeEyebrowLeftTilt = 0.0f;
            effect.eyeEyebrowRightTilt = 0.0f;
            changed = true;
        }

        ImGui::Separator();
        ImGui::Text("MOTION");
        changed |= ImGui::SliderFloat("Tilt - Left", &effect.eyeEyebrowLeftTilt, -45.0f, 45.0f);
        changed |= ImGui::SliderFloat("Tilt - Right", &effect.eyeEyebrowRightTilt, -45.0f, 45.0f);
        static const char* eyebrowMotionNames[] = {
            "Off", "Wiper", "Synchronized", "Alternating", "Opposite",
            "Wave", "Tilt Pulse", "Expressive"
        };
        int eyebrowMotion = static_cast<int>(effect.eyeEyebrowMotion);
        if (effect.eyeEyebrowMotion == VLS::EyebrowMotion::Off &&
            effect.eyeEyebrowAutoMotion)
            eyebrowMotion = static_cast<int>(VLS::EyebrowMotion::Wiper);
        if (ImGui::Combo("Motion Style", &eyebrowMotion, eyebrowMotionNames,
                         IM_ARRAYSIZE(eyebrowMotionNames))) {
            if (eyebrowMotion < 0) eyebrowMotion = 0;
            if (eyebrowMotion >= IM_ARRAYSIZE(eyebrowMotionNames))
                eyebrowMotion = IM_ARRAYSIZE(eyebrowMotionNames) - 1;
            effect.eyeEyebrowMotion = static_cast<VLS::EyebrowMotion>(eyebrowMotion);
            effect.eyeEyebrowAutoMotion = eyebrowMotion != 0;
            changed = true;
        }
        changed |= ImGui::SliderFloat("Speed", &effect.eyeEyebrowSpeed, 0.1f, 4.0f, "%.2f");


        ImGui::Separator();
        ImGui::Text("IRIS / PUPIL SOURCE");
        bool useCustomEyePng = effect.customEyeTextureEnabled;
        if (ImGui::Checkbox("Use Custom PNG Iris/Pupil", &useCustomEyePng)) {
            effect.customEyeTextureEnabled = useCustomEyePng;
            VLS::MatrixAnimationEngine::InvalidateCustomTextureCache();
            VLS::ProfileRenderer::InvalidateEyeTextureCache();
            changed = true;
        }
        ImGui::TextWrapped(effect.customEyeTextureEnabled
            ? "Custom PNG mode active."
            : "Built-in mode active. PNG files remain saved; enable this option to use them again.");

        // Numbered custom iris/pupil pairs. Each pair uses irisN.png + pupilN.png.
        ImGui::Separator();
        ImGui::Text("CUSTOM IRIS / PUPIL PAIRS");
        ImGui::TextWrapped("Place one centered iris and one centered pupil in separate transparent 512x512 PNGs: textures/strobo_eyes/custom/iris1.png and pupil1.png, then iris2.png and pupil2.png, etc. The same pair is mirrored to both eyes by the engine.");
        int pairCount = static_cast<int>(effect.eyeTextures.size());
        if (pairCount < 1) {
            pairCount = 1;
            effect.eyeTextures.resize(1);
            VLS::EyeTextureDesign& firstPair = effect.eyeTextures[0];
            firstPair.name = "Iris/Pupil 1";
            firstPair.textureName = "pair1";
            firstPair.mappingConfigured = false;
            effect.textureName.clear();
            changed = true;
        }
        if (pairCount > 32) pairCount = 32;
        if (ImGui::SliderInt("Available Iris/Pupil Pairs", &pairCount, 1, 32)) {
            effect.eyeTextures.resize(static_cast<size_t>(pairCount));
            for (int i = 0; i < pairCount; ++i) {
                VLS::EyeTextureDesign& pair = effect.eyeTextures[static_cast<size_t>(i)];
                char pairName[16], label[24];
                std::snprintf(pairName, sizeof(pairName), "pair%d", i + 1);
                std::snprintf(label, sizeof(label), "Iris/Pupil %d", i + 1);
                pair.name = label;
                pair.textureName = pairName;
                pair.mappingConfigured = false;
            }
            if (effect.eyeTextureIndex >= effect.eyeTextures.size())
                effect.eyeTextureIndex = static_cast<uint8_t>(effect.eyeTextures.size() - 1);
            effect.eyeTextureSequence.clear();
            changed = true;
        }
        // Ensure old profiles migrate to the new fixed pair naming convention.
        for (size_t i = 0; i < effect.eyeTextures.size(); ++i) {
            char pairName[16], label[24];
            std::snprintf(pairName, sizeof(pairName), "pair%u", static_cast<unsigned int>(i + 1));
            std::snprintf(label, sizeof(label), "Iris/Pupil %u", static_cast<unsigned int>(i + 1));
            if (effect.eyeTextures[i].textureName != pairName ||
                effect.eyeTextures[i].name != label ||
                effect.eyeTextures[i].mappingConfigured) {
                effect.eyeTextures[i].textureName = pairName;
                effect.eyeTextures[i].name = label;
                effect.eyeTextures[i].mappingConfigured = false;
                changed = true;
            }
        }
        static const char* texturePlaybackNames[] = { "Manual", "Automatic", "Sequence" };
        int texturePlayback = static_cast<int>(effect.eyeTexturePlayback);
        if (texturePlayback > 2) {
            texturePlayback = 1;
            effect.eyeTexturePlayback = VLS::EyeTexturePlaybackMode::Automatic;
            changed = true;
        }
        if (!effect.eyeTextureSequence.empty()) {
            effect.eyeTextureSequence.clear();
            changed = true;
        }
        if (ImGui::Combo("Iris/Pupil Playback", &texturePlayback,
                         texturePlaybackNames, IM_ARRAYSIZE(texturePlaybackNames))) {
            effect.eyeTexturePlayback =
                static_cast<VLS::EyeTexturePlaybackMode>(texturePlayback);
            changed = true;
        }
        int textureInterval = static_cast<int>(effect.eyeTextureIntervalMs);
        if (ImGui::SliderInt("Iris/Pupil Change Interval (ms)",
                             &textureInterval, 500, 30000)) {
            effect.eyeTextureIntervalMs = static_cast<uint32_t>(textureInterval);
            changed = true;
        }
        int selectedPair = effect.eyeTextureIndex < effect.eyeTextures.size()
            ? static_cast<int>(effect.eyeTextureIndex) + 1 : 1;
        if (effect.eyeTexturePlayback == VLS::EyeTexturePlaybackMode::Manual) {
            if (ImGui::SliderInt("Manual Iris/Pupil Pair", &selectedPair,
                                 1, static_cast<int>(effect.eyeTextures.size()))) {
                effect.eyeTextureIndex = static_cast<uint8_t>(selectedPair - 1);
                changed = true;
            }
        } else if (effect.eyeTexturePlayback == VLS::EyeTexturePlaybackMode::Sequence) {
            ImGui::TextWrapped("Sequence automatically plays pair 1, 2, 3 ... up to the available pair count, then repeats.");
        } else {
            ImGui::TextWrapped("Automatic mode changes the active pair at the selected interval.");
        }

        static std::string eyePngLoadStatus;
        if (ImGui::Button("Load / Reload Selected Iris-Pupil PNG", ImVec2(300.0f, 42.0f))) {
            std::string irisPng, pupilPng;
            const uint8_t pairNumber = static_cast<uint8_t>(selectedPair);
            const bool irisRead = VLS::ProfileStorage::LoadEyePairPng(pairNumber, false, irisPng);
            const bool pupilRead = VLS::ProfileStorage::LoadEyePairPng(pairNumber, true, pupilPng);
            const auto pngDimensions = [](const std::string& data, uint32_t& width, uint32_t& height) {
                static const unsigned char signature[8] = {137, 80, 78, 71, 13, 10, 26, 10};
                if (data.size() < 24 ||
                    std::memcmp(data.data(), signature, 8) != 0 ||
                    std::memcmp(data.data() + 12, "IHDR", 4) != 0)
                    return false;
                const unsigned char* p = reinterpret_cast<const unsigned char*>(data.data());
                width = (static_cast<uint32_t>(p[16]) << 24) |
                        (static_cast<uint32_t>(p[17]) << 16) |
                        (static_cast<uint32_t>(p[18]) << 8) | p[19];
                height = (static_cast<uint32_t>(p[20]) << 24) |
                         (static_cast<uint32_t>(p[21]) << 16) |
                         (static_cast<uint32_t>(p[22]) << 8) | p[23];
                return width > 0 && height > 0 && width <= 1024 && height <= 1024;
            };
            uint32_t irisWidth = 0, irisHeight = 0, pupilWidth = 0, pupilHeight = 0;
            if (!irisRead || !pupilRead) {
                eyePngLoadStatus = std::string("Pair ") + std::to_string(selectedPair) +
                    ": file missing or could not be read. Check iris" +
                    std::to_string(selectedPair) + ".png and pupil" +
                    std::to_string(selectedPair) + ".png.";
            } else if (!pngDimensions(irisPng, irisWidth, irisHeight) ||
                       !pngDimensions(pupilPng, pupilWidth, pupilHeight)) {
                eyePngLoadStatus = "Invalid PNG header or dimensions. Use valid RGBA PNG files up to 1024x1024.";
            } else if (irisWidth != pupilWidth || irisHeight != pupilHeight) {
                eyePngLoadStatus = "Iris and pupil PNG dimensions do not match.";
            } else {
                VLS::MatrixAnimationEngine::InvalidateCustomTextureCache();
                VLS::ProfileRenderer::InvalidateEyeTextureCache();
                eyePngLoadStatus = std::string("Pair ") + std::to_string(selectedPair) +
                    " files read (" + std::to_string(irisWidth) + "x" +
                    std::to_string(irisHeight) +
                    "). Renderer cache cleared; pair will be decoded on next frame.";
            }
        }
        if (!eyePngLoadStatus.empty())
            ImGui::TextWrapped("%s", eyePngLoadStatus.c_str());

        ImGui::Separator();
        ImGui::Text("IRIS / PUPIL ADJUSTMENT");
        ImGui::TextWrapped("These controls work on the built-in procedural eye AND on custom PNG artwork. PNG files are optional. Position 0.50 is centered; size defaults preserve the original built-in eye proportions.");
        changed |= ImGui::SliderFloat("Iris Size X", &effect.eyeTextureIrisRadiusX, 0.02f, 0.50f);
        changed |= ImGui::SliderFloat("Iris Size Y", &effect.eyeTextureIrisRadiusY, 0.02f, 0.50f);
        changed |= ImGui::SliderFloat("Iris Position X", &effect.eyeTextureIrisCenterX, 0.0f, 1.0f);
        changed |= ImGui::SliderFloat("Iris Position Y", &effect.eyeTextureIrisCenterY, 0.0f, 1.0f);
        changed |= ImGui::SliderFloat("Pupil Size X", &effect.eyeTexturePupilRadiusX, 0.01f, 0.30f);
        changed |= ImGui::SliderFloat("Pupil Size Y", &effect.eyeTexturePupilRadiusY, 0.01f, 0.30f);
        changed |= ImGui::SliderFloat("Pupil Position X", &effect.eyeTexturePupilCenterX, 0.0f, 1.0f);
        changed |= ImGui::SliderFloat("Pupil Position Y", &effect.eyeTexturePupilCenterY, 0.0f, 1.0f);
        if (ImGui::Button("Reset Iris / Pupil Adjustment", ImVec2(250.0f, 38.0f))) {
            effect.eyeTextureIrisRadiusX = 0.25f;
            effect.eyeTextureIrisRadiusY = 0.30f;
            effect.eyeTextureIrisCenterX = 0.50f;
            effect.eyeTextureIrisCenterY = 0.50f;
            effect.eyeTexturePupilRadiusX = 0.10f;
            effect.eyeTexturePupilRadiusY = 0.14f;
            effect.eyeTexturePupilCenterX = 0.50f;
            effect.eyeTexturePupilCenterY = 0.50f;
            changed = true;
        }
        float irisColor[3] = {
            effect.eyeIrisRed / 255.0f, effect.eyeIrisGreen / 255.0f,
            effect.eyeIrisBlue / 255.0f
        };
        if (ImGui::ColorEdit3("Iris Tint", irisColor)) {
            effect.eyeIrisRed = static_cast<uint8_t>(irisColor[0] * 255.0f);
            effect.eyeIrisGreen = static_cast<uint8_t>(irisColor[1] * 255.0f);
            effect.eyeIrisBlue = static_cast<uint8_t>(irisColor[2] * 255.0f);
            changed = true;
        }
        float pupilColor[3] = {
            effect.eyePupilRed / 255.0f, effect.eyePupilGreen / 255.0f,
            effect.eyePupilBlue / 255.0f
        };
        if (ImGui::ColorEdit3("Pupil Tint", pupilColor)) {
            effect.eyePupilRed = static_cast<uint8_t>(pupilColor[0] * 255.0f);
            effect.eyePupilGreen = static_cast<uint8_t>(pupilColor[1] * 255.0f);
            effect.eyePupilBlue = static_cast<uint8_t>(pupilColor[2] * 255.0f);
            changed = true;
        }
        ImGui::Separator();
        ImGui::Text("CLOSED EYELID");
        ImGui::TextWrapped("Color fills the complete eye silhouette while blinking or winking. Default is black.");
        float closedEyeColor[3] = {
            effect.eyeClosedRed / 255.0f,
            effect.eyeClosedGreen / 255.0f,
            effect.eyeClosedBlue / 255.0f
        };
        if (ImGui::ColorEdit3("Closed Eye / Eyelid Color", closedEyeColor)) {
            effect.eyeClosedRed = static_cast<uint8_t>(closedEyeColor[0] * 255.0f);
            effect.eyeClosedGreen = static_cast<uint8_t>(closedEyeColor[1] * 255.0f);
            effect.eyeClosedBlue = static_cast<uint8_t>(closedEyeColor[2] * 255.0f);
            changed = true;
        }
        if (ImGui::Button("Reset Closed Eye Color (Black)", ImVec2(260.0f, 38.0f))) {
            effect.eyeClosedRed = 0;
            effect.eyeClosedGreen = 0;
            effect.eyeClosedBlue = 0;
            changed = true;
        }
    } else if (effect.type == VLS::LedEffectType::RunningText) {
        ImGui::TextWrapped("Text scrolling, transitions and text patterns use dedicated text controls, separate from general LED motion patterns.");
    }

    if (effect.matrix.enabled &&
        ImGui::Checkbox("Transparent Matrix Background", &effect.transparentMatrixBackground)) {
        changed = true;
    }
    ImGui::TextWrapped("When enabled, dim/off matrix cells are skipped so the black inner background becomes transparent.");

    float opacity = effect.opacity;
    if (ImGui::SliderFloat("LED Transparency (0=hidden, 1=solid)", &opacity, 0.0f, 1.0f)) {
        effect.opacity = opacity;
        changed = true;
    }

    ImGui::Separator();
    ImGui::Text("LED Element Shape");
    static const char* elementShapeNames[] = {
        "Square", "Circle Filled", "Circle Outline", "Diamond",
        "Triangle", "Hexagon", "Octagon"
    };
    int elementShape = static_cast<int>(effect.elementShape);
    if (ImGui::Combo("Element Shape", &elementShape,
                     elementShapeNames, IM_ARRAYSIZE(elementShapeNames))) {
        if (elementShape < 0 || elementShape > static_cast<int>(VLS::LedElementShape::Octagon))
            elementShape = static_cast<int>(VLS::LedElementShape::Square);
        effect.elementShape = static_cast<VLS::LedElementShape>(elementShape);
        changed = true;
    }
    ImGui::TextWrapped("Changes the physical outline of each LED/pixel. The placement panel remains rectangular.");

    ImGui::Separator();
    ImGui::Text("Per-Effect Lighting (independent for this effect)");
    changed |= ImGui::Checkbox("Corona##effectLighting", &effect.coronaEnabled);
    changed |= ImGui::Checkbox("Glow##effectLighting", &effect.glowEnabled);
    changed |= ImGui::Checkbox("Light Spread##effectLighting", &effect.lightSpreadEnabled);
    if (effect.coronaEnabled) {
        float value = effect.coronaIntensity;
        if (ImGui::SliderFloat("Corona Intensity", &value, 0.0f, 2.0f)) {
            effect.coronaIntensity = value;
            changed = true;
        }
    }
    if (effect.glowEnabled) {
        float value = effect.glowIntensity;
        if (ImGui::SliderFloat("Glow Intensity", &value, 0.0f, 2.0f)) {
            effect.glowIntensity = value;
            changed = true;
        }
    }
    if (effect.lightSpreadEnabled) {
        float value = effect.lightSpreadIntensity;
        if (ImGui::SliderFloat("Light Spread Intensity", &value, 0.0f, 2.0f)) {
            effect.lightSpreadIntensity = value;
            changed = true;
        }
    }
    ImGui::TextWrapped("Each effect/layer has independent switches. Disabled effects generate no extra lighting geometry.");

    ImGui::Separator();
    ImGui::Text("Layer Composition");
    int layerOrder = effect.layerOrder;
    if (ImGui::SliderInt("Layer Order", &layerOrder, 0, 255)) {
        effect.layerOrder = static_cast<uint8_t>(layerOrder);
        changed = true;
    }
    const char* blendModes[] = {"Alpha", "Additive"};
    int blendMode = static_cast<int>(effect.blendMode);
    if (ImGui::Combo("Layer Blend Mode", &blendMode, blendModes, 2)) {
        effect.blendMode = static_cast<VLS::LedLayerBlendMode>(blendMode);
        changed = true;
    }
    ImGui::TextWrapped("Lower layer order is drawn first. Alpha overlays preserve normal transparency; Additive layers accumulate light for glow and multi-effect combinations.");
    ImGui::TextWrapped("Each enabled layer now runs its own selected motion pattern and timing independently. Select another effect in this placement to configure its motion.");

    const bool supportsPalette =
        effect.type == VLS::LedEffectType::RunningLED ||
        effect.type == VLS::LedEffectType::RunningText ||
        effect.type == VLS::LedEffectType::StroboWave ||
        effect.type == VLS::LedEffectType::StroboEyes;
    if (supportsPalette) {
        const char* manualColorModeNames[] = {
            "Solid Color", "Two-Color Gradient", "Rainbow",
            "Three-Color Gradient", "Color Cycle", "Color Wave",
            "Color Pulse", "Alternating Colors"
        };
        const char* automaticColorModeNames[] = { "Rainbow", "Color Cycle" };
        const bool cyclingColors = effect.colorPlayback != VLS::ColorPlaybackMode::Manual;
        if (cyclingColors) {
            int selected = 0;
            selected = effect.colorMode == VLS::LedColorMode::ColorCycle ? 1 : 0;
            if (ImGui::Combo("Color Style Pool / Sequence Start", &selected,
                    automaticColorModeNames, IM_ARRAYSIZE(automaticColorModeNames))) {
                static const VLS::LedColorMode modes[] = {
                    VLS::LedColorMode::Rainbow, VLS::LedColorMode::ColorCycle
                };
                effect.colorMode = modes[selected];
                changed = true;
            }
        } else {
            int colorMode = static_cast<int>(effect.colorMode);
            if (ImGui::Combo("Color Style", &colorMode, manualColorModeNames, IM_ARRAYSIZE(manualColorModeNames))) {
                effect.colorMode = static_cast<VLS::LedColorMode>(colorMode);
                changed = true;
            }
        }
        const char* colorPlaybackNames[] = { "Manual", "Automatic", "Sequence", "Random" };
        int colorPlayback = static_cast<int>(effect.colorPlayback);
        if (ImGui::Combo("Color Playback", &colorPlayback, colorPlaybackNames, IM_ARRAYSIZE(colorPlaybackNames))) {
            effect.colorPlayback = static_cast<VLS::ColorPlaybackMode>(colorPlayback);
            changed = true;
        }
        if (effect.colorPlayback != VLS::ColorPlaybackMode::Manual) {
            int interval = static_cast<int>(effect.colorIntervalMs);
            if (ImGui::SliderInt("Color Change Interval (ms)", &interval, 500, 30000)) {
                effect.colorIntervalMs = static_cast<uint32_t>(interval);
                changed = true;
            }
        }

        if (effect.type == VLS::LedEffectType::StroboEyes &&
            effect.colorMode == VLS::LedColorMode::Solid) {
            float solidEyeColor[3] = {
                effect.red / 255.0f,
                effect.green / 255.0f,
                effect.blue / 255.0f
            };
            if (ImGui::ColorEdit3("Solid Eye Color", solidEyeColor)) {
                effect.red = static_cast<uint8_t>(solidEyeColor[0] * 255.0f);
                effect.green = static_cast<uint8_t>(solidEyeColor[1] * 255.0f);
                effect.blue = static_cast<uint8_t>(solidEyeColor[2] * 255.0f);
                changed = true;
            }
        }


        if (cyclingColors ||
            effect.colorMode == VLS::LedColorMode::Gradient ||
            effect.colorMode == VLS::LedColorMode::ThreeColorGradient ||
            effect.colorMode == VLS::LedColorMode::ColorPulse ||
            effect.colorMode == VLS::LedColorMode::Alternating) {
            float secondaryColor[3] = {
                effect.secondaryRed / 255.0f,
                effect.secondaryGreen / 255.0f,
                effect.secondaryBlue / 255.0f
            };
            if (ImGui::ColorEdit3("Secondary Color", secondaryColor)) {
                effect.secondaryRed = static_cast<uint8_t>(secondaryColor[0] * 255.0f);
                effect.secondaryGreen = static_cast<uint8_t>(secondaryColor[1] * 255.0f);
                effect.secondaryBlue = static_cast<uint8_t>(secondaryColor[2] * 255.0f);
                changed = true;
            }
        }
        if (cyclingColors || effect.colorMode == VLS::LedColorMode::ThreeColorGradient) {
            float tertiaryColor[3] = {
                effect.tertiaryRed / 255.0f,
                effect.tertiaryGreen / 255.0f,
                effect.tertiaryBlue / 255.0f
            };
            if (ImGui::ColorEdit3("Third Gradient Color", tertiaryColor)) {
                effect.tertiaryRed = static_cast<uint8_t>(tertiaryColor[0] * 255.0f);
                effect.tertiaryGreen = static_cast<uint8_t>(tertiaryColor[1] * 255.0f);
                effect.tertiaryBlue = static_cast<uint8_t>(tertiaryColor[2] * 255.0f);
                changed = true;
            }
        }
        if (cyclingColors ||
            effect.colorMode == VLS::LedColorMode::Rainbow ||
            effect.colorMode == VLS::LedColorMode::Gradient ||
            effect.colorMode == VLS::LedColorMode::ThreeColorGradient) {
            const char* colorDirectionNames[] = {
                "Left to Right", "Right to Left", "Top to Bottom", "Bottom to Top",
                "Diagonal Down", "Diagonal Up", "Center Out", "Edges to Center",
                "Front to Back", "Back to Front"
            };
            static const VLS::LedColorDirection colorDirections[] = {
                VLS::LedColorDirection::LeftToRight, VLS::LedColorDirection::RightToLeft,
                VLS::LedColorDirection::TopToBottom, VLS::LedColorDirection::BottomToTop,
                VLS::LedColorDirection::DiagonalDown, VLS::LedColorDirection::DiagonalUp,
                VLS::LedColorDirection::CenterOut, VLS::LedColorDirection::EdgeToCenter,
                VLS::LedColorDirection::FrontToBack, VLS::LedColorDirection::BackToFront
            };
            int direction = 0;
            for (int i = 0; i < IM_ARRAYSIZE(colorDirections); ++i)
                if (colorDirections[i] == effect.colorDirection) direction = i;
            if (ImGui::Combo("Color Direction", &direction, colorDirectionNames, IM_ARRAYSIZE(colorDirectionNames))) {
                effect.colorDirection = colorDirections[direction];
                changed = true;
            }
            const char* colorDirectionPlaybackNames[] = { "Manual", "Automatic", "Sequence", "Random" };
            int directionPlayback = static_cast<int>(effect.colorDirectionPlayback);
            if (ImGui::Combo("Color Direction Playback", &directionPlayback,
                    colorDirectionPlaybackNames, IM_ARRAYSIZE(colorDirectionPlaybackNames))) {
                effect.colorDirectionPlayback = static_cast<VLS::ColorDirectionPlayback>(directionPlayback);
                changed = true;
            }
            float spread = effect.colorSpread;
            if (ImGui::SliderFloat("Color Spread", &spread, 0.25f, 4.0f)) {
                effect.colorSpread = spread;
                changed = true;
            }
        }
        ImGui::TextWrapped("Color direction and spread are independent from the LED motion pattern. RGB keeps its own animated spectrum.");
    } else if (effect.type == VLS::LedEffectType::RGB) {
        const char* colorDirectionNames[] = {
            "Left to Right", "Right to Left", "Top to Bottom", "Bottom to Top",
            "Diagonal Down", "Diagonal Up", "Center Out", "Edges to Center"
        };
        int direction = static_cast<int>(effect.colorDirection);
        if (ImGui::Combo("RGB Color Direction", &direction, colorDirectionNames, 8)) {
            effect.colorDirection = static_cast<VLS::LedColorDirection>(direction);
            changed = true;
        }
        const char* rgbDirectionPlaybackNames[] = { "Manual", "Automatic", "Sequence", "Random" };
        int rgbDirectionPlayback = static_cast<int>(effect.colorDirectionPlayback);
        if (ImGui::Combo("RGB Color Direction Playback", &rgbDirectionPlayback,
                rgbDirectionPlaybackNames, IM_ARRAYSIZE(rgbDirectionPlaybackNames))) {
            effect.colorDirectionPlayback = static_cast<VLS::ColorDirectionPlayback>(rgbDirectionPlayback);
            changed = true;
        }
        float spread = effect.colorSpread;
        if (ImGui::SliderFloat("RGB Color Spread", &spread, 0.25f, 4.0f)) {
            effect.colorSpread = spread;
            changed = true;
        }
    }

    float brightness = effect.brightness;

    if (ImGui::SliderFloat(
            "Brightness",
            &brightness,
            0.0f,
            1.0f
        )) {
        effect.brightness = brightness;
        changed = true;
    }

    float speed = effect.speed;

    if (ImGui::SliderFloat(
            "Speed",
            &speed,
            0.1f,
            10.0f
        )) {
        effect.speed = speed;
        changed = true;
    }

    if (effect.type != VLS::LedEffectType::StroboEyes) {
        float effectColor[3] = {
            effect.red / 255.0f,
            effect.green / 255.0f,
            effect.blue / 255.0f
        };
        if (ImGui::ColorEdit3("Effect Color", effectColor)) {
            effect.red = static_cast<uint8_t>(effectColor[0] * 255.0f);
            effect.green = static_cast<uint8_t>(effectColor[1] * 255.0f);
            effect.blue = static_cast<uint8_t>(effectColor[2] * 255.0f);
            changed = true;
        }
    }

    // Shared logical canvas is independent of Matrix mode. Strip-based
    // Running LED, RGB and Strobo Wave can therefore join the same field.
    ImGui::Separator();
    ImGui::Text("Shared Animation Canvas");
    changed |= ImGui::Checkbox("Use Shared Canvas", &effect.matrix.canvasEnabled);
    if (effect.matrix.canvasEnabled) {
        int canvasColumns = effect.matrix.canvasColumns;
        int canvasRows = effect.matrix.canvasRows;
        int offsetColumn = effect.matrix.canvasOffsetColumn;
        int offsetRow = effect.matrix.canvasOffsetRow;
        const int regionColumns = effect.matrix.enabled
            ? static_cast<int>(effect.matrix.columns) : 12;
        const int regionRows = effect.matrix.enabled
            ? static_cast<int>(effect.matrix.rows) : 1;

        // Touch-friendly steppers replace the narrow ImGui sliders on mobile.
        // Canvas dimensions use +/-; region offsets use directional controls.
        auto drawCanvasStepper = [&](const char* label, const char* id,
                                     int& value, int minimum, int maximum,
                                     const char* decrement,
                                     const char* increment) {
            ImGui::PushID(id);
            ImGui::Text("%s: %d", label, value);
            if (ImGui::Button(decrement, ImVec2(52.0f, 42.0f))) {
                value = std::max(minimum, value - 1);
                changed = true;
            }
            ImGui::SameLine();
            ImGui::Text(" %d ", value);
            ImGui::SameLine();
            if (ImGui::Button(increment, ImVec2(52.0f, 42.0f))) {
                value = std::min(maximum, value + 1);
                changed = true;
            }
            ImGui::PopID();
        };

        // Quick layout helper for physically stacked LED panels.
        // Each placement selects its own vertical slot while sharing one
        // virtual canvas. Unequal panel dimensions remain configurable below.
        ImGui::Separator();
        ImGui::Text("Vertical Panel Stack (3-7 Panels)");
        int stackPanelCount = regionRows > 0
            ? canvasRows / regionRows : 3;
        if (stackPanelCount < 3 || stackPanelCount > 7)
            stackPanelCount = 3;
        const char* stackPanelCountNames[] = {
            "3 Panels", "4 Panels", "5 Panels", "6 Panels", "7 Panels"
        };
        int stackPanelCountChoice = stackPanelCount - 3;
        if (ImGui::Combo("Stack Size", &stackPanelCountChoice,
                         stackPanelCountNames, IM_ARRAYSIZE(stackPanelCountNames))) {
            stackPanelCount = stackPanelCountChoice + 3;
            canvasRows = std::min(256, regionRows * stackPanelCount);
            changed = true;
        }
        int stackPanelIndex = regionRows > 0 ? offsetRow / regionRows : 0;
        stackPanelIndex = std::max(0, std::min(stackPanelIndex, stackPanelCount - 1));
        const char* stackPositionNames[] = {
            "Panel 1 (Top)", "Panel 2", "Panel 3", "Panel 4",
            "Panel 5", "Panel 6", "Panel 7 (Bottom)"
        };
        if (ImGui::Combo("This Placement", &stackPanelIndex,
                         stackPositionNames, stackPanelCount)) {
            offsetRow = stackPanelIndex * regionRows;
            changed = true;
        }
        ImGui::TextWrapped("Use the same Stack Size on every participating placement. Select a different This Placement value for each physical panel. Each panel keeps its own vehicle position and dimensions.");
        ImGui::Separator();

        drawCanvasStepper("Canvas Columns", "CanvasColumns",
                          canvasColumns, regionColumns, 256, "-", "+");
        drawCanvasStepper("Canvas Rows", "CanvasRows",
                          canvasRows, regionRows, 256, "-", "+");
        drawCanvasStepper("Region X Offset", "RegionXOffset",
                          offsetColumn, 0, 255, "<", ">");
        drawCanvasStepper("Region Y Offset", "RegionYOffset",
                          offsetRow, 0, 255, "-", "+");
        canvasColumns = std::max(canvasColumns, regionColumns);
        canvasRows = std::max(canvasRows, regionRows);
        offsetColumn = std::max(0, std::min(offsetColumn, canvasColumns - regionColumns));
        offsetRow = std::max(0, std::min(offsetRow, canvasRows - regionRows));
        effect.matrix.canvasColumns = static_cast<uint16_t>(canvasColumns);
        effect.matrix.canvasRows = static_cast<uint16_t>(canvasRows);
        effect.matrix.canvasOffsetColumn = static_cast<uint16_t>(offsetColumn);
        effect.matrix.canvasOffsetRow = static_cast<uint16_t>(offsetRow);
        ImGui::TextWrapped("Use identical canvas dimensions on every participating region. Set each region's X/Y offset. Strip effects use a 12x1 local region; matrix effects use their configured columns and rows. All regions sample one continuous animation field.");
    }

    // -----------------------------------------------------
    // Matrix Configuration
    // -----------------------------------------------------

    ImGui::Separator();
    ImGui::Text("LED Matrix");

    if (effect.type == VLS::LedEffectType::StroboEyes) {
        ImGui::TextWrapped("Strobo Eyes source canvas: 512x512 PNG. This is the texture-processing resolution, not 512x512 physical LED cells. Output detail is controlled separately below.");
        ImGui::Text("STROBO EYES OUTPUT DETAIL");
        if (ImGui::Button("Balanced 32 x 16", ImVec2(150.0f, 38.0f))) {
            effect.matrix.columns = 32;
            effect.matrix.rows = 16;
            if (SyncMatrixPixels(effect)) {
                g_selectedPixel = 0;
                changed = true;
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("High 48 x 24", ImVec2(150.0f, 38.0f))) {
            effect.matrix.columns = 48;
            effect.matrix.rows = 24;
            if (SyncMatrixPixels(effect)) {
                g_selectedPixel = 0;
                changed = true;
            }
        }
        if (ImGui::Button("Maximum 64 x 64 (4096)", ImVec2(220.0f, 38.0f))) {
            effect.matrix.columns = 64;
            effect.matrix.rows = 64;
            if (SyncMatrixPixels(effect)) {
                g_selectedPixel = 0;
                changed = true;
            }
        }
        ImGui::TextWrapped("Maximum detail uses 4096 output cells and may reduce performance on low-memory or PowerVR devices. Start with Balanced, then High; use Maximum only for testing.");
    }

    changed |= ImGui::Checkbox(
        "Matrix Enabled",
        &effect.matrix.enabled
    );

    if (effect.matrix.enabled) {

        int columns = effect.matrix.columns;
        int rows = effect.matrix.rows;

        bool dimensionsChanged = false;

        if (ImGui::SliderInt(
                "Matrix Columns",
                &columns,
                1,
                64
            )) {
            dimensionsChanged = true;
        }

        if (ImGui::SliderInt(
                "Matrix Rows",
                &rows,
                1,
                64
            )) {
            dimensionsChanged = true;
        }

        if (dimensionsChanged) {
            if (columns < 1) columns = 1;
            if (rows < 1) rows = 1;

            if (columns * rows >
                static_cast<int>(MAX_MATRIX_PIXELS)) {
                rows =
                    static_cast<int>(MAX_MATRIX_PIXELS) /
                    columns;

                if (rows < 1)
                    rows = 1;
            }

            effect.matrix.columns =
                static_cast<uint16_t>(columns);

            effect.matrix.rows =
                static_cast<uint16_t>(rows);

            if (SyncMatrixPixels(effect)) {
                g_selectedPixel = 0;
                changed = true;
            }
        }

        if (SyncMatrixPixels(effect)) {

            const int pixelCount =
                static_cast<int>(effect.matrix.pixels.size());

            ImGui::Text(
                "Total Matrix Pixels: %d",
                pixelCount
            );

            if (g_selectedPixel >= pixelCount)
                g_selectedPixel = pixelCount - 1;

            if (g_selectedPixel < 0)
                g_selectedPixel = 0;

            ImGui::Separator();
            ImGui::Text("Individual Pixel Editor");

            ImGui::SliderInt(
                "Selected Pixel",
                &g_selectedPixel,
                0,
                pixelCount - 1
            );

            const int pixelColumn =
                g_selectedPixel %
                effect.matrix.columns;

            const int pixelRow =
                g_selectedPixel /
                effect.matrix.columns;

            ImGui::Text(
                "Pixel: %d | Column: %d | Row: %d",
                g_selectedPixel,
                pixelColumn,
                pixelRow
            );

            VLS::LedMatrixPixel& pixel =
                effect.matrix.pixels[g_selectedPixel];

            changed |= ImGui::Checkbox(
                "Pixel Enabled",
                &pixel.enabled
            );

            static const char* pixelShapeNames[] = {
                "Use Effect Shape", "Square", "Circle Filled",
                "Circle Outline", "Diamond", "Triangle", "Hexagon", "Octagon"
            };
            int pixelShapeIndex = pixel.elementShape == VLS::LedElementShape::Inherit
                ? 0 : static_cast<int>(pixel.elementShape) + 1;
            if (ImGui::Combo("Pixel Element Shape", &pixelShapeIndex,
                    pixelShapeNames, 8)) {
                pixel.elementShape = pixelShapeIndex == 0
                    ? VLS::LedElementShape::Inherit
                    : static_cast<VLS::LedElementShape>(pixelShapeIndex - 1);
                changed = true;
            }
            ImGui::TextWrapped("Each matrix cell can override the effect shape, allowing circles, squares and other geometry in one pattern.");

            int directionIndex =
                GetDirectionIndex(pixel.direction);

            if (ImGui::Combo(
                    "Pixel Direction",
                    &directionIndex,
                    g_directionNames,
                    5
                )) {
                pixel.direction =
                    g_directionTypes[directionIndex];

                changed = true;
            }

            if (pixel.direction ==
                VLS::LedDirection::CustomAngle) {

                changed |= ImGui::SliderFloat(
                    "Custom Angle",
                    &pixel.customAngle,
                    0.0f,
                    360.0f
                );
            }

            float pixelColor[3] = {
                pixel.red / 255.0f,
                pixel.green / 255.0f,
                pixel.blue / 255.0f
            };

            if (ImGui::ColorEdit3(
                    "Pixel Color",
                    pixelColor
                )) {
                pixel.red = static_cast<uint8_t>(
                    pixelColor[0] * 255.0f
                );

                pixel.green = static_cast<uint8_t>(
                    pixelColor[1] * 255.0f
                );

                pixel.blue = static_cast<uint8_t>(
                    pixelColor[2] * 255.0f
                );

                changed = true;
            }

            changed |= ImGui::SliderFloat(
                "Pixel Brightness",
                &pixel.brightness,
                0.0f,
                1.0f
            );

            changed |= ImGui::SliderFloat(
                "Pixel Speed",
                &pixel.speed,
                0.1f,
                10.0f
            );

        } else {
            ImGui::Text(
                "Invalid matrix configuration."
            );
        }
    }

    }

    // -----------------------------------------------------
    // Dirty state
    // -----------------------------------------------------

    if (changed)
        g_profileManager.MarkDirty(modelId);

    // -----------------------------------------------------
    // Save
    // -----------------------------------------------------

    ImGui::Separator();

    if (ImGui::Button(
            "Save Profile",
            ImVec2(160.0f, 40.0f)
        )) {
        g_profileManager.MarkDirty(modelId);

        if (g_profileManager.Save(modelId)) {
            logger->Info(
                "Profile saved: Model ID %d",
                modelId
            );
        } else {
            logger->Info(
                "Profile save failed: Model ID %d",
                modelId
            );
        }
    }

    ImGui::SameLine();

    if (g_editorPage == 1) {
        if (ImGui::Button(
                "Reset Position",
                ImVec2(160.0f, 40.0f)
            )) {
            placement.transform.x = 0.0f;
            placement.transform.y = 0.0f;
            placement.transform.z = 0.0f;
            placement.transform.rotationX = 0.0f;
            placement.transform.rotationY = 0.0f;
            placement.transform.rotationZ = 0.0f;
            placement.transform.curvature = 0.0f;
            placement.transform.facingYaw = 0.0f;
            placement.transform.facingPitch = 0.0f;
            placement.transform.mirrorHorizontal = false;
            placement.transform.mirrorVertical = false;
            placement.transform.stretchX = 1.0f;
            placement.transform.stretchY = 1.0f;
            g_profileManager.MarkDirty(modelId);
        }
    }

    ImGui::Spacing();

    ImGui::Text(
        "Changes are applied immediately."
    );

    ImGui::Text(
        "Close this window without disabling LED."
    );

    ImGui::EndChild();
    ImGui::PopStyleVar();
        ImGui::End();
    // Draw last so the recovery control remains tappable above the editor.
    DrawVLSRecoveryButton();
}


// ---------------------------------------------------------
// Vehicle rendering
// ---------------------------------------------------------

static void OnVehicleRender(CVehicle* vehicle) {
    if (!g_enabled || vehicle == nullptr)
        return;

    if (!IsVehiclePointerValid(vehicle))
        return;

    const int modelId = vehicle->m_nModelIndex;

    if (modelId < 0)
        return;

    // Register the player's high-beam point lights before the vehicle render
    // pass. RenderEffects runs after the main scene and is too late for lights
    // that must participate in the current frame's world lighting.
    if (vehicle == g_vehicleManager.GetCurrentVehicle()) {
        const VLS::VehicleProfile* profile = g_profileManager.Find(modelId);
        if (profile != nullptr && profile->enabled &&
            profile->nativeLights.highBeamEnabled) {
            VLS::VehicleLightEngine::AddHighBeam(vehicle, *profile);
        }
    }

    if (g_profileManager.Find(modelId) == nullptr &&
        g_profileLoadAttempted.find(modelId) ==
            g_profileLoadAttempted.end()) {
        g_pendingProfileLoads.insert(modelId);
    }

    if (g_frameVehicleSet.insert(vehicle).second)
        g_frameVehicles.push_back(vehicle);
}

static void OnRenderEffects() {
        if (!g_enabled) {
        g_frameVehicles.clear(); g_frameVehicleSet.clear(); return;
    }
    CVehicle* currentVehicle = g_vehicleManager.GetCurrentVehicle();
    if (currentVehicle == nullptr || !IsVehiclePointerValid(currentVehicle)) {
        g_frameVehicles.clear(); g_frameVehicleSet.clear(); return;
    }
    const int modelId = g_vehicleManager.GetCurrentModelId();
    if (modelId >= 0) {
        const VLS::VehicleProfile* profile = g_profileManager.Find(modelId);
        if (profile != nullptr && profile->enabled) {
            // One immutable timestamp synchronizes Native RGB and all LED layers.
            const uint32_t frameTimeMs = CTimer::GetTimeMS();
            if (g_geometryScanSucceeded &&
                g_geometryScanVehicle == currentVehicle &&
                g_geometryScanModelId == modelId &&
                currentVehicle->m_pRwClump != nullptr &&
                reinterpret_cast<uintptr_t>(
                    currentVehicle->m_pRwClump
                ) == g_geometryScanClumpIdentity &&
                (profile->nativeLights.rgbHeadlightsEnabled ||
                 profile->nativeLights.rgbTaillightsEnabled ||
                 profile->nativeLights.rgbInteriorEnabled)) {
                VLS::NativeLightRenderStats nativeStats;
                const uint32_t renderedPatches =
                    VLS::ProfileRenderer::RenderNativeLights(
                        currentVehicle, *profile, frameTimeMs, &nativeStats
                    );
                if (!g_nativeRgbRenderDiagnosticLogged) {
                    const auto& patches =
                        VLS::VehicleGeometryReader::GetSurfacePatches();
                    uint32_t lightingPatches = 0;
                    uint32_t frontPatches = 0;
                    uint32_t rearPatches = 0;
                    for (const VLS::SurfacePatch& patch : patches) {
                        if (patch.role != VLS::SurfaceRoleCandidate::Lighting)
                            continue;
                        ++lightingPatches;
                        if (patch.centroid.y > 0.25f) ++frontPatches;
                        else if (patch.centroid.y < -0.25f) ++rearPatches;
                    }
                    char diagnostic[1024];
                    const int diagnosticLength = std::snprintf(
                        diagnostic,
                        sizeof(diagnostic),
                        "VLS Native RGB Render Diagnostic\n"
                        "Model ID: %d\n"
                        "Dedicated DFF nodes: %u\n"
                        "Dedicated meshes ready: %u\n"
                        "Dedicated node patches: %u\n"
                        "Dedicated triangles submitted: %u\n"
                        "Dedicated triangles drawn: %u\n"
                        "Dedicated transform failures: %u\n"
                        "Dedicated draw failures: %u\n"
                        "Lighting patches: %u\n"
                        "Front patches: %u\n"
                        "Rear patches: %u\n"
                        "Rendered patches: %u\n"
                        "Unclassified side patches: %u\n"
                        "Side disabled: %u\n"
                        "Missing mesh: %u\n"
                        "Invalid geometry: %u\n"
                        "Missing vehicle matrix: %u\n"
                        "Empty triangle output: %u\n"
                        "Transform failed: %u\n"
                        "Draw failed: %u\n"
                        "Submitted vertices: %u\n"
                        "Submitted indices: %u\n"
                        "Valid triangles: %u\n"
                        "Alpha: %u\n",
                        modelId,
                        static_cast<unsigned int>(nativeStats.dedicatedNodeCount),
                        static_cast<unsigned int>(nativeStats.dedicatedMeshesReady),
                        static_cast<unsigned int>(nativeStats.dedicatedNodePatches),
                        static_cast<unsigned int>(nativeStats.dedicatedTrianglesSubmitted),
                        static_cast<unsigned int>(nativeStats.dedicatedTrianglesDrawn),
                        static_cast<unsigned int>(nativeStats.dedicatedTransformFailed),
                        static_cast<unsigned int>(nativeStats.dedicatedDrawFailed),
                        static_cast<unsigned int>(lightingPatches),
                        static_cast<unsigned int>(frontPatches),
                        static_cast<unsigned int>(rearPatches),
                        static_cast<unsigned int>(renderedPatches),
                        static_cast<unsigned int>(nativeStats.unclassifiedSidePatches),
                        static_cast<unsigned int>(nativeStats.sideDisabled),
                        static_cast<unsigned int>(nativeStats.missingMesh),
                        static_cast<unsigned int>(nativeStats.invalidGeometry),
                        static_cast<unsigned int>(nativeStats.missingVehicleMatrix),
                        static_cast<unsigned int>(nativeStats.emptyTriangleOutput),
                        static_cast<unsigned int>(nativeStats.transformFailed),
                        static_cast<unsigned int>(nativeStats.drawFailed),
                        static_cast<unsigned int>(nativeStats.submittedVertices),
                        static_cast<unsigned int>(nativeStats.submittedIndices),
                        static_cast<unsigned int>(nativeStats.validTriangles),
                        static_cast<unsigned int>(nativeStats.alpha)
                    );
                    if (ENABLE_AUTOMATIC_DIAGNOSTIC_FILES &&
                        diagnosticLength > 0 &&
                        static_cast<size_t>(diagnosticLength) < sizeof(diagnostic)) {
                        char diagnosticFile[64];
                        std::snprintf(
                            diagnosticFile, sizeof(diagnosticFile),
                            "native_rgb_render_%d.txt", modelId
                        );
                        VLS::ProfileStorage::SaveDiagnosticText(
                            diagnosticFile,
                            std::string(diagnostic, static_cast<size_t>(diagnosticLength))
                        );
                    }
                    logger->Info(
                        "VLS native RGB render: patches=%u front=%u rear=%u rendered=%u sideUnknown=%u sideOff=%u noMesh=%u badGeo=%u noMatrix=%u empty=%u transformFail=%u drawFail=%u verts=%u indices=%u triangles=%u alpha=%u",
                        static_cast<unsigned int>(lightingPatches),
                        static_cast<unsigned int>(frontPatches),
                        static_cast<unsigned int>(rearPatches),
                        static_cast<unsigned int>(renderedPatches),
                        static_cast<unsigned int>(nativeStats.unclassifiedSidePatches),
                        static_cast<unsigned int>(nativeStats.sideDisabled),
                        static_cast<unsigned int>(nativeStats.missingMesh),
                        static_cast<unsigned int>(nativeStats.invalidGeometry),
                        static_cast<unsigned int>(nativeStats.missingVehicleMatrix),
                        static_cast<unsigned int>(nativeStats.emptyTriangleOutput),
                        static_cast<unsigned int>(nativeStats.transformFailed),
                        static_cast<unsigned int>(nativeStats.drawFailed),
                        static_cast<unsigned int>(nativeStats.submittedVertices),
                        static_cast<unsigned int>(nativeStats.submittedIndices),
                        static_cast<unsigned int>(nativeStats.validTriangles),
                        static_cast<unsigned int>(nativeStats.alpha)
                    );
                    g_nativeRgbRenderDiagnosticLogged = true;
                }
            }
            const VLS::EffectSequenceStep* activeSequenceStep =
                g_sequenceRuntime.GetCurrentStep(*profile);
            const VLS::EffectSequenceStep* previousSequenceStep =
                g_sequenceRuntime.GetPreviousStep(*profile, frameTimeMs);
            const float sequenceTransitionProgress =
                g_sequenceRuntime.GetTransitionProgress(frameTimeMs);
            const VLS::EffectTransitionMode sequenceTransitionMode =
                g_sequenceRuntime.GetTransitionMode(*profile);
            const VLS::EffectTransitionDirection sequenceTransitionDirection =
                g_sequenceRuntime.GetTransitionDirection(*profile);
            for (CVehicle* vehicle : g_frameVehicles) {
                if (vehicle != currentVehicle || !IsVehiclePointerValid(vehicle))
                    continue;

                // Custom sequence changes crossfade outgoing and incoming
                // effects using the same timestamp as the rest of this frame.
                VLS::ProfileRenderer::RenderVehicleProfile(
                    vehicle, *profile, frameTimeMs, activeSequenceStep,
                    previousSequenceStep, sequenceTransitionProgress,
                    sequenceTransitionMode, sequenceTransitionDirection
                );
            }
        }
    }
    g_frameVehicles.clear(); g_frameVehicleSet.clear();
}


// Vehicle geometry scan
// ---------------------------------------------------------

static void ResetVehicleGeometryScan() {
    // Lepaskan mesh kendaraan sebelumnya.
    VLS::VehicleGeometryReader::Clear();

    g_geometryScanVehicle = nullptr;
    g_geometryScanModelId = -1;
    g_geometryScanSucceeded = false;
    g_geometryScanAttemptComplete = false;
    g_geometryScanClumpUnavailable = false;
    g_geometryScanClumpIdentity = 0;
    g_geometryScanDiagnosticLogged = false;
    g_nativeRgbRenderDiagnosticLogged = false;
}

static void UpdateVehicleGeometryScan() {
    CVehicle* vehicle = g_vehicleManager.GetCurrentVehicle();
    const int modelId = g_vehicleManager.GetCurrentModelId();

    if (vehicle == nullptr ||
        !IsVehiclePointerValid(vehicle) ||
        modelId < 0) {
        ResetVehicleGeometryScan();
        return;
    }

    if (vehicle != g_geometryScanVehicle ||
        modelId != g_geometryScanModelId) {
        VLS::VehicleGeometryReader::Clear();
        g_geometryScanVehicle = vehicle;
        g_geometryScanModelId = modelId;
        g_geometryScanSucceeded = false;
        g_geometryScanAttemptComplete = false;
        g_geometryScanClumpUnavailable = false;
        g_geometryScanDiagnosticLogged = false;
        g_nativeRgbRenderDiagnosticLogged = false;
    }

    // A clump can temporarily disappear during model streaming. Never
    // leave a completed cache active while its source clump is unavailable.
    if (vehicle->m_pRwClump == nullptr) {
        g_geometryScanSucceeded = false;
        if (!g_geometryScanClumpUnavailable) {
            VLS::VehicleGeometryReader::Clear();
            g_geometryScanAttemptComplete = false;
            g_geometryScanClumpUnavailable = true;
            g_geometryScanClumpIdentity = 0;
        }

        return;
    }

    if (g_geometryScanClumpUnavailable) {
        VLS::VehicleGeometryReader::Clear();
        g_geometryScanSucceeded = false;
        g_geometryScanAttemptComplete = false;
        g_geometryScanClumpUnavailable = false;
        g_geometryScanClumpIdentity = 0;
    }

    const uintptr_t currentClumpIdentity =
        reinterpret_cast<uintptr_t>(vehicle->m_pRwClump);
    if (g_geometryScanClumpIdentity != 0 &&
        g_geometryScanClumpIdentity != currentClumpIdentity) {
        VLS::VehicleGeometryReader::Clear();
        g_geometryScanSucceeded = false;
        g_geometryScanAttemptComplete = false;
    }
    g_geometryScanClumpIdentity = currentClumpIdentity;

    // Prefer the explicit DFF-node route. When rgb_light_front/rear/interior
    // nodes exist, synchronously copy only those atomics and bypass the
    // vehicle-wide incremental geometry scanner entirely.
    VLS::VehicleGeometryReader::ScanDedicatedRgbNodes(vehicle, modelId);
    if (!VLS::VehicleGeometryReader::GetDedicatedRgbNodes().empty()) {
        if (g_geometryScanAttemptComplete)
            return;

        VLS::GeometryScanStats dedicatedStats;
        const bool dedicatedSucceeded =
            VLS::VehicleGeometryReader::ScanDedicatedRgbMeshes(
                vehicle, modelId, dedicatedStats
            );
        g_geometryScanAttemptComplete = true;
        g_geometryScanSucceeded = dedicatedSucceeded;
        g_geometryScanDiagnosticLogged = true;
        logger->Info(
            "VLS dedicated RGB DFF path: success=%d nodes=%u meshes=%u vertices=%llu triangles=%llu; generic geometry scan skipped.",
            dedicatedSucceeded ? 1 : 0,
            static_cast<unsigned int>(
                VLS::VehicleGeometryReader::GetDedicatedRgbNodes().size()),
            static_cast<unsigned int>(dedicatedStats.cachedMeshCount),
            static_cast<unsigned long long>(dedicatedStats.cachedVertexCount),
            static_cast<unsigned long long>(dedicatedStats.cachedTriangleCount)
        );
        return;
    }

    // Never fall back to scanning the whole vehicle. Native RGB is limited
    // to explicitly named rgb_light_* DFF nodes. A model without those nodes
    // is skipped safely, without affecting any other VLS feature.
    if (!g_geometryScanAttemptComplete) {
        g_geometryScanAttemptComplete = true;
        g_geometryScanSucceeded = false;
        g_geometryScanDiagnosticLogged = true;
        logger->Info(
            "[VLS] Native RGB: no dedicated rgb_light_* DFF nodes on model %d; "
            "vehicle-wide geometry scan skipped.",
            modelId
        );
    }
    return;
}


static void UpdateSequenceRuntime() {
    if (g_currentProfile == nullptr)
        return;

    // An enabled profile sequence is authoritative; do not require the
    // legacy global animation-mode switch (which is not exposed by the editor).
    const uint32_t nowMs = CTimer::GetTimeMS();

    if (g_sequenceRuntime.IsRunning()) {
        g_sequenceRuntime.Update(
            *g_currentProfile,
            nowMs
        );
        return;
    }

    if (g_sequenceRuntime.IsFinished() ||
        g_sequenceSelectionAttempted)
        return;

    g_sequenceSelectionAttempted = true;

    for (uint32_t i = 0;
         i < g_currentProfile->sequences.size();
         ++i) {

        const VLS::EffectSequence& sequence =
            g_currentProfile->sequences[i];

        if (!sequence.enabled)
            continue;

        if (g_sequenceRuntime.Start(
                *g_currentProfile,
                i,
                nowMs
            )) {
            logger->Info(
                "Vehicle custom sequence started: Index %u",
                static_cast<unsigned int>(i)
            );
            return;
        }
    }
}


// ---------------------------------------------------------
// Game process
// ---------------------------------------------------------

static void OnGameProcess() {
        g_frameVehicles.clear();
    g_frameVehicleSet.clear();

    g_vehicleManager.Update();

    ProcessPendingProfileLoads();

    const int modelId =
        g_vehicleManager.GetCurrentModelId();

    if (modelId != g_lastLoggedModelId) {
        g_lastLoggedModelId = modelId;

        ResetAnimationRuntime();

        if (modelId < 0) {
            g_currentProfile = nullptr;
            ResetVehicleGeometryScan();

            logger->Info(
                "Player is not using a valid vehicle."
            );

            return;
        }

        EnsureProfileLoaded(modelId);
    }

    if (modelId < 0) {
        g_currentProfile = nullptr;
        ResetVehicleGeometryScan();
        return;
    }

    // Automatic gameplay activation is opt-in per vehicle: only a profile
    // that already exists in memory after a successful load may run.
    // Never create a starter profile/placement here. New or unsupported
    // vehicles (motorcycles, bicycles, aircraft, etc.) stay untouched until
    // the player explicitly opens the ImGui editor and creates/saves a profile.
    VLS::VehicleProfile* activeProfile =
        g_profileManager.Find(modelId);

    if (activeProfile == nullptr) {
        g_currentProfile = nullptr;
        VLS::NativeRgbTextureManager::ResetActiveSelection();
        ResetVehicleGeometryScan();
        ResetSequenceRuntime();
        return;
    }

    // A valid saved profile may intentionally have no placements. Keep it
    // loaded, but do not silently inject a default LED placement at runtime.

    const VLS::VehicleProfile& profile = *activeProfile;
    g_currentProfile = activeProfile;

    const bool nativeRgbRequested =
        g_enabled &&
        profile.enabled &&
        (profile.nativeLights.rgbHeadlightsEnabled ||
         profile.nativeLights.rgbTaillightsEnabled ||
         profile.nativeLights.rgbInteriorEnabled);

    // VehicleLights Custom is independent from the RGB effect checkboxes.
    // Its vehicles.ini mapping and OFF/ON PNG pair decide whether the stock
    // lamp atlases are replaced for the selected player vehicle.
    if (g_enabled && profile.enabled) {
        VLS::NativeRgbTextureManager::Update(
            g_vehicleManager.GetCurrentVehicle(), modelId
        );
    } else {
        VLS::NativeRgbTextureManager::ResetActiveSelection();
    }

    // Geometry scanning is still needed only when at least one Native RGB
    // effect is enabled; VehicleLights Custom uses GTA's native lamp path.
    if (nativeRgbRequested) {
        UpdateVehicleGeometryScan();
    } else {
        ResetVehicleGeometryScan();
    }

    UpdateSequenceRuntime();
}


// ---------------------------------------------------------
// Initialization
// ---------------------------------------------------------

void Init() {
    logger->Info(
        "Initializing Vehicle LED System..."
    );

    g_enabled = cfg->GetBool(
        "Enabled",
        true,
        "General"
    );

    g_brightness = cfg->GetInt(
        "Brightness",
        100,
        "Animation"
    );

    g_animationSpeed = cfg->GetFloat(
        "Speed",
        1.0f,
        "Animation"
    );

    if (g_brightness < 0)
        g_brightness = 0;

    if (g_brightness > 100)
        g_brightness = 100;

    if (g_animationSpeed < 0.1f)
        g_animationSpeed = 0.1f;

    if (g_animationSpeed > 10.0f)
        g_animationSpeed = 10.0f;

    g_animationController.SetMode(g_animationMode);
    g_animationController.SetIntervalMs(
        g_animationIntervalMs
    );

    if (!VLS::ProfileStorage::Init()) {
        logger->Info(
            "VLS profile storage initialization failed."
        );
    } else {
        logger->Info(
            "VLS profile storage initialized: %s",
            VLS::ProfileStorage::GetProfilesDirectory()
        );
    }

    const VLS::ProfileLoadResult defaultLoad =
        g_profileManager.LoadDetailed(-1);
    if (defaultLoad == VLS::ProfileLoadResult::Loaded) {
        logger->Info("Default vehicle profile loaded.");
    } else if (defaultLoad == VLS::ProfileLoadResult::Error) {
        logger->Info("Default profile exists but could not be loaded; default profile saving is blocked for safety.");
    }

    if (!ImGui_ImplRenderWare_Init(RenderEditor)) {
        logger->Info(
            "VLS ImGui initialization failed."
        );
    } else {
        g_imguiInitialized = true;
logger->Info(
            "VLS ImGui editor initialized."
        );
    }

    Events::gameProcessEvent += OnGameProcess;
    Events::vehicleRenderEvent += OnVehicleRender;
    Events::renderEffectsEvent += OnRenderEffects;

    // Map dispatcher list addresses from sdk_callevents.h diagnostics to
    // concrete VLS event names. These are addresses only; no callback behavior
    // or event registration order is changed.
    logger->Info("[VLS-EVENT-DIAG] register gameProcess list=%p count=%u",
                 static_cast<void *>(&Events::gameProcessEvent.after.v),
                 static_cast<unsigned int>(Events::gameProcessEvent.after.v.size()));
    logger->Info("[VLS-EVENT-DIAG] register vehicleRender list=%p count=%u",
                 static_cast<void *>(&Events::vehicleRenderEvent.before.v),
                 static_cast<unsigned int>(Events::vehicleRenderEvent.before.v.size()));
    logger->Info("[VLS-EVENT-DIAG] register renderEffects list=%p count=%u",
                 static_cast<void *>(&Events::renderEffectsEvent.after.v),
                 static_cast<unsigned int>(Events::renderEffectsEvent.after.v.size()));

    logger->Info(
        "VLS callbacks registered."
    );
}


// RenderWare can be torn down and initialized again during a game session.
// Shutdown() deliberately saves profiles and releases RW resources; it does
// not re-register gameplay callbacks. Recreate only the ImGui client here so
// the editor/launcher return without duplicating vehicle/effect callbacks.
void OnRenderWareInit() {
    VLS::ProfileStorage::AppendDiagnosticText(
        "ui_lifecycle_trace.log",
        "VLS_UI_EVENT event=LOGIC_RW_REINIT begin=1\n");

    if (g_imguiInitialized) {
        VLS::ProfileStorage::AppendDiagnosticText(
            "ui_lifecycle_trace.log",
            "VLS_UI_EVENT event=LOGIC_RW_REINIT result=already_initialized\n");
        return;
    }

    if (!ImGui_ImplRenderWare_Init(RenderEditor)) {
        logger->Error("VLS_UI_EVENT event=LOGIC_RW_REINIT result=failed");
        VLS::ProfileStorage::AppendDiagnosticText(
            "ui_lifecycle_trace.log",
            "VLS_UI_EVENT event=LOGIC_RW_REINIT result=failed\n");
        return;
    }

    g_imguiInitialized = true;
    logger->Info("VLS_UI_EVENT event=LOGIC_RW_REINIT result=success");
    VLS::ProfileStorage::AppendDiagnosticText(
        "ui_lifecycle_trace.log",
        "VLS_UI_EVENT event=LOGIC_RW_REINIT result=success\n");
}


// ---------------------------------------------------------
// Shutdown
// ---------------------------------------------------------

void Shutdown() {

    char menuShutdownTrace[256];
    const int menuShutdownLength = std::snprintf(
        menuShutdownTrace, sizeof(menuShutdownTrace),
        "VLS_GAME_MENU_AT_SHUTDOWN screen=%d previous=%d inOptions=%u mainMenu=%u currentOption=%d optionProcessing=%d\n",
        static_cast<int>(FrontEndMenuManager->CurrentScreen),
        static_cast<int>(FrontEndMenuManager->PreviousScreen),
        static_cast<unsigned int>(FrontEndMenuManager->InOptionsMenu),
        static_cast<unsigned int>(FrontEndMenuManager->m_MainMenu),
        FrontEndMenuManager->CurrentOption, FrontEndMenuManager->OptionProcessing);
    if (menuShutdownLength > 0 && static_cast<size_t>(menuShutdownLength) < sizeof(menuShutdownTrace))
        VLS::ProfileStorage::AppendDiagnosticText(
            "ui_lifecycle_trace.log",
            std::string(menuShutdownTrace, static_cast<size_t>(menuShutdownLength)));

    VLS::ProfileStorage::AppendDiagnosticText(
        "ui_lifecycle_trace.log",
        "VLS_UI_EVENT event=LOGIC_SHUTDOWN reason=shutdownRwEvent profileSave=about_to_start\n");
    logger->Info("VLS_UI_EVENT event=LOGIC_SHUTDOWN reason=shutdownRwEvent profileSave=about_to_start");

    logger->Info(
        "Saving Vehicle LED System profiles..."
    );

    ResetAnimationRuntime();
    VLS::NativeRgbTextureManager::Shutdown();
    ResetVehicleGeometryScan();

    if (g_profileManager.SaveAll()) {
        logger->Info(
            "VLS profiles saved successfully."
        );
    } else {
        logger->Info(
            "Some VLS profiles could not be saved."
        );
    }

    // Do not destroy the ImGui client here. shutdownRwEvent is registered
    // BEFORE CGame::ShutdownRenderWare. The shared RenderWare provider performs
    // Coordinator::Reset() during the actual shutdown and calls ClientReset()
    // while RenderWare is still alive. ClientReset releases GPU textures but
    // deliberately preserves this client's context and registration so the
    // launcher/editor can resume after initRwEvent.
    if (g_imguiInitialized) {
        VLS::ProfileStorage::AppendDiagnosticText(
            "ui_lifecycle_trace.log",
            "VLS_UI_EVENT event=BACKEND_PRESERVED reason=shutdownRwEvent_waiting_for_coordinator_reset\n");
        logger->Info("VLS_UI_EVENT event=BACKEND_PRESERVED reason=shutdownRwEvent_waiting_for_coordinator_reset");
    }

    g_currentProfile = nullptr;

    g_frameVehicles.clear();
    g_frameVehicleSet.clear();

    g_pendingProfileLoads.clear();
    g_profileLoadAttempted.clear();

    g_lastLoggedModelId = -2;

    logger->Info(
        "Vehicle LED System shutdown completed."
    );
}

const VLS::VehicleProfile* GetCurrentProfile() {
    return g_currentProfile;
}

void OpenStroboEyesEditor() {
    g_editorOpen = true;
    g_editorPage = 0;

    const int modelId = g_vehicleManager.GetCurrentModelId();
    if (modelId < 0) {
        logger->Info("Open Strobo Eyes editor: enter a vehicle first.");
        return;
    }

    VLS::VehicleProfile* profile = EnsureEditorProfile(modelId);
    if (profile == nullptr || profile->placements.empty())
        return;

    // Prefer the currently selected placement, then fall back to the first one.
    if (g_selectedPlacement < 0 ||
        g_selectedPlacement >= static_cast<int>(profile->placements.size()))
        g_selectedPlacement = 0;

    VLS::LedPlacement& placement = profile->placements[g_selectedPlacement];
    int eyeEffectIndex = -1;
    for (size_t i = 0; i < placement.effects.size(); ++i) {
        if (placement.effects[i].type == VLS::LedEffectType::StroboEyes) {
            eyeEffectIndex = static_cast<int>(i);
            break;
        }
    }

    // Create a usable Strobo Eyes effect if this placement does not have one yet.
    if (eyeEffectIndex < 0) {
        VLS::LedEffectConfig effect;
        effect.type = VLS::LedEffectType::StroboEyes;
        effect.enabled = true;
        effect.matrix.enabled = true;
        // Strobo Eyes needs more output samples than the legacy 24x7 grid.
        // The source artwork remains a separate 512x512 PNG texture.
        effect.matrix.columns = 32;
        effect.matrix.rows = 16;
        effect.matrix.canvasEnabled = false;
        SyncMatrixPixels(effect);
        placement.effects.push_back(effect);
        eyeEffectIndex = static_cast<int>(placement.effects.size()) - 1;
    }

    g_selectedEffect = eyeEffectIndex;
    placement.activeEffectIndex = static_cast<uint32_t>(eyeEffectIndex);
    g_effectEditorPlacementId = placement.id;
    g_profileManager.MarkDirty(modelId);
    logger->Info("Strobo Eyes editor opened for model ID %d, placement %u, effect %d.",
                 modelId, static_cast<unsigned int>(placement.id), eyeEffectIndex);
}

} // namespace Logic
