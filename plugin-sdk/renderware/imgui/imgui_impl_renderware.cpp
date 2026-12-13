#include "imgui_impl_renderware.h"
#include "imgui_shared.h"

#include <mod/amlmod.h>
#include <mod/interface.h>
#include <mod/logger.h>
#include <src/profile_storage.h>
#include <plugin-sdk/game_sa/Events.h>
#include <plugin-sdk/game_sa/base/Timer.h>
#include <plugin-sdk/game_sa/engine/RsGlobal.h>
#include <plugin-sdk/game_sa/other/Widgets.h>
#include <plugin-sdk/game_sa/plugin.h>
#include <plugin-sdk/gta_base/Rect.h>
#include <plugin-sdk/renderware/RwImage.h>
#include <plugin-sdk/renderware/RwRaster.h>
#include <plugin-sdk/renderware/RwRender.h>

#include <mod/thirdparty/imgui/imgui_internal.h>

#include <algorithm>
#include <atomic>
#include <array>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <memory>
#include <vector>

namespace {
using DrawIndexedFn = RwBool (*)(i32, RwIm2DVertex *, i32, RwImVertexIndex *, i32);
using ScissorFn = void (*)(CRect &);
using DefinedState2dFn = void (*)();
using IsTouchDownFn = bool (*)(int);
using GetTouchPositionFn = CVector2D (*)(int);
using WidgetVectorQueryFn = bool (*)(int, CVector2D *, int);
using WidgetIndexQueryFn = bool (*)(int, int);
using WidgetDoubleTapQueryFn = bool (*)(int, bool, int);

// NVIDIA NVEvent queue layout (GTA SA Android 2.00). We intercept the queued
// multitouch packet before ProcessEvents converts it into AND_TouchEvent calls.
struct VLS_NVEventMultiTouch {
    int32_t action;
    float x1, y1, x2, y2;
};
struct VLS_NVEvent {
    int32_t type;
    union {
        struct { int32_t action; float x, y; } touch;
        VLS_NVEventMultiTouch multi;
        uint8_t raw[20];
    } data;
};
using NVEventGetNextEventFn = int32_t (*)(VLS_NVEvent *, int);
constexpr int32_t VLS_NV_EVENT_TOUCH = 4;
constexpr int32_t VLS_NV_EVENT_MULTITOUCH = 5;
constexpr int32_t VLS_NV_MULTITOUCH_UP = 1;
constexpr int32_t VLS_NV_MULTITOUCH_DOWN = 2;
constexpr int32_t VLS_NV_MULTITOUCH_MOVE = 3;
constexpr int32_t VLS_NV_MULTITOUCH_CANCEL = 4;


// Client: this plugin's own ImGui context. Every plugin built from this template is a client.
bool g_bInitialized = false;
bool g_bShutdownProtected = false;
ImGuiContext *g_pImGuiContext = nullptr;
ImGui_RenderCallback g_UserRenderCallback = nullptr;
const ImGuiShared::API *g_pSharedAPI = nullptr;
ImGuiShared::Handle g_hClient = 0;

// Provider: used only by the first plugin to initialize; it owns the hooks and cross-plugin focus.
ImGuiShared::Coordinator g_Coordinator;

// Game pointers
DrawIndexedFn g_pfnDrawIndexed = nullptr;
ScissorFn g_pfnSetScissor = nullptr;
DefinedState2dFn g_pfnDefinedState2d = nullptr;
void **g_ppEngine = nullptr;
void **g_ppRenderQueue = nullptr;
float *g_pfNearZ = nullptr;
float *g_pfRecipNearClip = nullptr;

// Hooks (provider only)
void (*orig_MobileMenuRender)(void *) = nullptr;
void (*orig_ShutdownRenderWare)() = nullptr;
IsTouchDownFn g_pfnOriginalIsTouchDown = nullptr;
GetTouchPositionFn g_pfnOriginalGetTouchPosition = nullptr;
NVEventGetNextEventFn g_pfnOriginalNVEventGetNextEvent = nullptr;
std::array<int32_t, 2> g_NVLastAction{VLS_NV_MULTITOUCH_UP, VLS_NV_MULTITOUCH_UP};
std::array<float, 2> g_NVLastX{};
std::array<float, 2> g_NVLastY{};
WidgetVectorQueryFn g_pfnOriginalIsTouched = nullptr;
WidgetVectorQueryFn g_pfnOriginalIsReleased = nullptr;
WidgetVectorQueryFn g_pfnOriginalIsPinchZooming = nullptr;
WidgetIndexQueryFn g_pfnOriginalIsHeldDown = nullptr;
WidgetIndexQueryFn g_pfnOriginalIsSwipedDown = nullptr;
WidgetIndexQueryFn g_pfnOriginalIsSwipedLeft = nullptr;
WidgetIndexQueryFn g_pfnOriginalIsSwipedRight = nullptr;
WidgetIndexQueryFn g_pfnOriginalIsSwipedUp = nullptr;
WidgetDoubleTapQueryFn g_pfnOriginalIsDoubleTapped = nullptr;


uint32_t g_LastRenderTime = 0;
uint32_t g_LastRenderFrame = 0xFFFFFFFF;
std::vector<RwIm2DVertex> g_VertexBuffer;

// Touch-to-scroll state. The coordinator already guarantees that these events belong to this plugin.
bool g_TouchDown = false;
int g_TouchFinger = -1;
float g_LastTouchY = 0.0f;
float g_LastTouchX = 0.0f;
// A vertical swipe that begins on blank, scrollable window content is routed
// to ImGui's wheel channel. Existing widget touches remain ordinary clicks/drags.
bool g_TouchSwipeScrollEligible = false;
bool g_TouchSwipeScrolling = false;
float g_TouchSwipeStartX = 0.0f;
float g_TouchSwipeStartY = 0.0f;
float g_TouchSwipeLastY = 0.0f;
std::array<bool, 2> g_PolledTouchCaptured{};
std::atomic<uint32_t> g_ImGuiButtonTraceCount{0};
std::atomic<uint32_t> g_ImGuiQueueTraceCount{0};
std::atomic<uint32_t> g_ImGuiPollTraceCount{0};
void TraceImGuiButtonState(const char *stage, const ImGuiIO &io) {
    ImGuiContext *ctx = ImGui::GetCurrentContext();
    const int queued = ctx ? ctx->InputEventsQueue.Size : -1;
    if (!g_TouchDown && !io.MouseDown[0] && !io.MouseClicked[0] &&
        !io.MouseReleased[0] && queued <= 0)
        return;
    const uint32_t sequence = g_ImGuiButtonTraceCount.fetch_add(1, std::memory_order_relaxed) + 1;
    if (sequence > 240) return;
    char line[320];
    const int length = std::snprintf(line, sizeof(line),
        "VLS_IMGUI_PIPE_TRACE #%u stage=%s touchDown=%d finger=%d captured=%d/%d mouseDown=%d clicked=%d released=%d queued=%d trickle=%d pos=%.1f,%.1f\n",
        sequence, stage, g_TouchDown ? 1 : 0, g_TouchFinger,
        g_PolledTouchCaptured[0] ? 1 : 0, g_PolledTouchCaptured[1] ? 1 : 0,
        io.MouseDown[0] ? 1 : 0, io.MouseClicked[0] ? 1 : 0, io.MouseReleased[0] ? 1 : 0,
        queued, io.ConfigInputTrickleEventQueue ? 1 : 0, io.MousePos.x, io.MousePos.y);
    if (length > 0 && static_cast<size_t>(length) < sizeof(line))
        VLS::ProfileStorage::AppendDiagnosticText("touch_runtime.log", std::string(line, static_cast<size_t>(length)));
    logger->Info("VLS_IMGUI_PIPE_TRACE #%u stage=%s touchDown=%d finger=%d captured=%d/%d mouseDown=%d clicked=%d released=%d queued=%d trickle=%d pos=%.1f,%.1f",
        sequence, stage, g_TouchDown ? 1 : 0, g_TouchFinger,
        g_PolledTouchCaptured[0] ? 1 : 0, g_PolledTouchCaptured[1] ? 1 : 0,
        io.MouseDown[0] ? 1 : 0, io.MouseClicked[0] ? 1 : 0, io.MouseReleased[0] ? 1 : 0,
        queued, io.ConfigInputTrickleEventQueue ? 1 : 0, io.MousePos.x, io.MousePos.y);
}
void TraceImGuiQueueEvent(const char *stage, int type, int finger, float x, float y, const ImGuiIO &io) {
    const uint32_t sequence = g_ImGuiQueueTraceCount.fetch_add(1, std::memory_order_relaxed) + 1;
    if (sequence > 160) return;
    ImGuiContext *ctx = ImGui::GetCurrentContext();
    char line[256];
    const int length = std::snprintf(line, sizeof(line),
        "VLS_IMGUI_QUEUE_TRACE #%u stage=%s type=%d finger=%d x=%.1f y=%.1f touchDown=%d touchFinger=%d queued=%d\n",
        sequence, stage, type, finger, x, y, g_TouchDown ? 1 : 0, g_TouchFinger,
        ctx ? ctx->InputEventsQueue.Size : -1);
    if (length > 0 && static_cast<size_t>(length) < sizeof(line))
        VLS::ProfileStorage::AppendDiagnosticText("touch_runtime.log", std::string(line, static_cast<size_t>(length)));
    logger->Info("VLS_IMGUI_QUEUE_TRACE #%u stage=%s type=%d finger=%d x=%.1f y=%.1f touchDown=%d touchFinger=%d queued=%d",
        sequence, stage, type, finger, x, y, g_TouchDown ? 1 : 0, g_TouchFinger,
        ctx ? ctx->InputEventsQueue.Size : -1);
}
void TracePolledTouch(int finger, bool down, bool captured, float x, float y) {
    const uint32_t sequence = g_ImGuiPollTraceCount.fetch_add(1, std::memory_order_relaxed) + 1;
    if (sequence > 120) return;
    char line[224];
    const int length = std::snprintf(line, sizeof(line),
        "VLS_IMGUI_POLL_TRACE #%u finger=%d down=%d captured=%d localCaptured=%d touchDown=%d pos=%.1f,%.1f\n",
        sequence, finger, down ? 1 : 0, captured ? 1 : 0,
        g_PolledTouchCaptured[static_cast<size_t>(finger)] ? 1 : 0,
        g_TouchDown ? 1 : 0, x, y);
    if (length > 0 && static_cast<size_t>(length) < sizeof(line))
        VLS::ProfileStorage::AppendDiagnosticText("touch_runtime.log", std::string(line, static_cast<size_t>(length)));
    logger->Info("VLS_IMGUI_POLL_TRACE #%u finger=%d down=%d captured=%d localCaptured=%d touchDown=%d pos=%.1f,%.1f",
        sequence, finger, down ? 1 : 0, captured ? 1 : 0,
        g_PolledTouchCaptured[static_cast<size_t>(finger)] ? 1 : 0,
        g_TouchDown ? 1 : 0, x, y);
}
// Temporary input trace: bounded so logcat remains readable during a short diagnostic session.
CVector2D ToScreenTouchPosition(CVector2D position) {
    const int width = std::max(1, static_cast<int>(RsGlobal.maximumWidth));
    const int height = std::max(1, static_cast<int>(RsGlobal.maximumHeight));
    if (std::isfinite(position.x) && std::isfinite(position.y) &&
        position.x >= 0.0f && position.x <= 1.0f &&
        position.y >= 0.0f && position.y <= 1.0f) {
        position.x *= static_cast<float>(width);
        position.y *= static_cast<float>(height);
    }
    return position;
}
std::atomic<uint32_t> g_TouchTraceCount{0};
void TraceTouch(const char *stage, int finger, int action, float x, float y, bool consumed) {
    const uint32_t sequence = g_TouchTraceCount.fetch_add(1, std::memory_order_relaxed) + 1;
    if (sequence > 400) return;
    char line[256];
    const int length = std::snprintf(line, sizeof(line),
        "VLS_TOUCH_TRACE #%u %s finger=%d action=%d x=%.1f y=%.1f consumed=%d\n",
        sequence, stage, finger, action, x, y, consumed ? 1 : 0);
    if (length > 0 && static_cast<size_t>(length) < sizeof(line))
        VLS::ProfileStorage::AppendDiagnosticText("touch_runtime.log", std::string(line, static_cast<size_t>(length)));
    logger->Info("VLS_TOUCH_TRACE #%u %s finger=%d action=%d x=%.1f y=%.1f consumed=%d",
                 sequence, stage, finger, action, x, y, consumed ? 1 : 0);
}
void QueueTouchEvent(ImGuiIO &io, int type, int finger, float x, float y) {
    io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
    io.AddMousePosEvent(x, y);

    if (type == 2 /* TOUCH_PUSH */) {
        g_TouchDown = true;
        g_TouchFinger = finger;
        g_LastTouchX = x;
        g_LastTouchY = y;
        io.AddMouseButtonEvent(0, true);
    } else if (type == 3 /* TOUCH_MOVE */) {
        if (g_TouchDown && finger == g_TouchFinger) {
            g_LastTouchX = x;
            g_LastTouchY = y;
        }
    } else if (type == 1 /* TOUCH_POP */ || type == 4 /* TOUCH_CANCEL */) {
        if (finger == g_TouchFinger) {
            g_TouchDown = false;
            g_TouchFinger = -1;
            io.AddMouseButtonEvent(0, false);
        }
    }
    TraceImGuiQueueEvent("QUEUE", type, finger, x, y, io);
}

// Filter only the game's touch-state query. Unlike DisablePlayerControls this
// leaves the on-screen HUD widgets enabled and visible. ImGui reads the original
// query directly so it continues receiving the same physical touch.
bool ShouldFilterActiveTouch(int finger) {
    if (finger < 0 || finger >= 2 || !g_pfnOriginalIsTouchDown ||
        !g_pfnOriginalGetTouchPosition || !g_pfnOriginalIsTouchDown(finger))
        return false;
    const CVector2D position = ToScreenTouchPosition(g_pfnOriginalGetTouchPosition(finger));
    const bool consumed = g_Coordinator.ShouldConsumeGameTouch(finger, true, position.x, position.y);
    if (consumed) TraceTouch("TOUCH_QUERY", finger, 2, position.x, position.y, true);
    return consumed;
}

bool ShouldFilterReleasedTouch(int finger) {
    return g_Coordinator.IsGameTouchCaptured(finger);
}

CVector2D Hooked_GetTouchPosition(int finger) {
    if (!g_pfnOriginalGetTouchPosition)
        return CVector2D{0.0f, 0.0f};

    const CVector2D position = g_pfnOriginalGetTouchPosition(finger);
    const CVector2D screenPosition = ToScreenTouchPosition(position);
    if (finger >= 0 && finger < 2 && g_pfnOriginalIsTouchDown &&
        g_pfnOriginalIsTouchDown(finger) &&
        g_Coordinator.ShouldConsumeGameTouch(finger, true, screenPosition.x, screenPosition.y))
        return CVector2D{-10000.0f, -10000.0f};
    return position;
}

bool Hooked_IsTouchDown(int finger) {
    if (!g_pfnOriginalIsTouchDown)
        return false;

    const bool down = g_pfnOriginalIsTouchDown(finger);
    if (finger < 0 || finger >= 2)
        return down;

    if (!down) {
        g_Coordinator.ShouldConsumeGameTouch(finger, false, 0.0f, 0.0f);
        return false;
    }
    return !ShouldFilterActiveTouch(finger);
}

bool Hooked_IsTouched(int widget, CVector2D *position, int finger) {
    if (ShouldFilterActiveTouch(finger) || !g_pfnOriginalIsTouched)
        return false;
    return g_pfnOriginalIsTouched(widget, position, finger);
}

bool Hooked_IsReleased(int widget, CVector2D *position, int finger) {
    if (ShouldFilterReleasedTouch(finger) || !g_pfnOriginalIsReleased)
        return false;
    return g_pfnOriginalIsReleased(widget, position, finger);
}

bool Hooked_IsPinchZooming(int widget, CVector2D *position, int finger) {
    if (ShouldFilterActiveTouch(finger) || !g_pfnOriginalIsPinchZooming)
        return false;
    return g_pfnOriginalIsPinchZooming(widget, position, finger);
}

bool Hooked_IsHeldDown(int widget, int finger) {
    if (ShouldFilterActiveTouch(finger) || !g_pfnOriginalIsHeldDown)
        return false;
    return g_pfnOriginalIsHeldDown(widget, finger);
}

bool Hooked_IsSwipedDown(int widget, int finger) {
    if (ShouldFilterReleasedTouch(finger) || !g_pfnOriginalIsSwipedDown)
        return false;
    return g_pfnOriginalIsSwipedDown(widget, finger);
}

bool Hooked_IsSwipedLeft(int widget, int finger) {
    if (ShouldFilterReleasedTouch(finger) || !g_pfnOriginalIsSwipedLeft)
        return false;
    return g_pfnOriginalIsSwipedLeft(widget, finger);
}

bool Hooked_IsSwipedRight(int widget, int finger) {
    if (ShouldFilterReleasedTouch(finger) || !g_pfnOriginalIsSwipedRight)
        return false;
    return g_pfnOriginalIsSwipedRight(widget, finger);
}

bool Hooked_IsSwipedUp(int widget, int finger) {
    if (ShouldFilterReleasedTouch(finger) || !g_pfnOriginalIsSwipedUp)
        return false;
    return g_pfnOriginalIsSwipedUp(widget, finger);
}



using LookBoolFn = bool (*)(void *);
using LookVectorBoolFn = bool (*)(void *, CVector2D *);
using LookVoidFn = void (*)(void *);
LookBoolFn g_pfnLookIsHeldDown = nullptr;
LookVectorBoolFn g_pfnLookIsPinchZooming = nullptr;
LookBoolFn g_pfnLookIsSwipedLeft = nullptr;
LookBoolFn g_pfnLookIsSwipedRight = nullptr;
LookVectorBoolFn g_pfnLookIsTouched = nullptr;
LookVoidFn g_pfnLookOnInitialTouch = nullptr;
LookVoidFn g_pfnLookOnReleasedTouch = nullptr;
LookVoidFn g_pfnLookUpdate = nullptr;
std::atomic<uint32_t> g_LookTraceCount{0};

bool IsCapturedLookWidget(void *self) {
    if (!self) return false;
    const int finger = static_cast<CWidget *>(self)->m_nTouchIndex;
    if (finger < 0 || finger >= 2) return false;
    const bool captured = ShouldFilterActiveTouch(finger) || ShouldFilterReleasedTouch(finger);
    const uint32_t n = g_LookTraceCount.fetch_add(1, std::memory_order_relaxed) + 1;
    if (captured && n <= 160) {
        char line[192];
        const int len = std::snprintf(line, sizeof(line),
            "VLS_CAMERA_LOOK_CAPTURE finger=%d touchIndex=%d captured=1\n", finger, finger);
        if (len > 0 && static_cast<size_t>(len) < sizeof(line))
            VLS::ProfileStorage::AppendDiagnosticText("touch_runtime.log", std::string(line, static_cast<size_t>(len)));
        logger->Info("VLS_CAMERA_LOOK_CAPTURE finger=%d captured=1", finger);
    }
    return captured;
}

bool Hooked_LookIsHeldDown(void *self) {
    if (IsCapturedLookWidget(self) || !g_pfnLookIsHeldDown) return false;
    return g_pfnLookIsHeldDown(self);
}
bool Hooked_LookIsPinchZooming(void *self, CVector2D *value) {
    if (IsCapturedLookWidget(self) || !g_pfnLookIsPinchZooming) return false;
    return g_pfnLookIsPinchZooming(self, value);
}
bool Hooked_LookIsSwipedLeft(void *self) {
    if (IsCapturedLookWidget(self) || !g_pfnLookIsSwipedLeft) return false;
    return g_pfnLookIsSwipedLeft(self);
}
bool Hooked_LookIsSwipedRight(void *self) {
    if (IsCapturedLookWidget(self) || !g_pfnLookIsSwipedRight) return false;
    return g_pfnLookIsSwipedRight(self);
}
bool Hooked_LookIsTouched(void *self, CVector2D *value) {
    if (IsCapturedLookWidget(self) || !g_pfnLookIsTouched) return false;
    return g_pfnLookIsTouched(self, value);
}
void Hooked_LookOnInitialTouch(void *self) {
    if (IsCapturedLookWidget(self) || !g_pfnLookOnInitialTouch) return;
    g_pfnLookOnInitialTouch(self);
}
void Hooked_LookOnReleasedTouch(void *self) {
    if (IsCapturedLookWidget(self) || !g_pfnLookOnReleasedTouch) return;
    g_pfnLookOnReleasedTouch(self);
}
void Hooked_LookUpdate(void *self) {
    if (IsCapturedLookWidget(self) || !g_pfnLookUpdate) return;
    g_pfnLookUpdate(self);
}

// Intercept the NVIDIA event queue, not AND_TouchEvent. The latter is also
// patched by other game components on some devices and caused hook-chain
// recursion on Mali even when ProcessTouch was bypassed.
int32_t Hooked_NVEventGetNextEvent(VLS_NVEvent *event, int waitMSecs) {
    if (!g_pfnOriginalNVEventGetNextEvent)
        return 0;
    const int32_t received = g_pfnOriginalNVEventGetNextEvent(event, waitMSecs);
    if (!received || !event)
        return received;

    // GTA commonly receives ordinary one-finger taps as NV_EVENT_TOUCH.
    // NV_EVENT_MULTITOUCH is a separate packet type and must be filtered too.
    const bool singleTouch = event->type == VLS_NV_EVENT_TOUCH;
    const bool multiTouch = event->type == VLS_NV_EVENT_MULTITOUCH;
    if (!singleTouch && !multiTouch)
        return received;

    // NV_EVENT_TOUCH uses Android MotionEvent action values (DOWN=0, UP=1,
    // MOVE=2, CANCEL=3). NV_EVENT_MULTITOUCH uses the GTA queue's 1..4 values.
    // Normalize both packet types to the coordinator's internal 1..4 actions.
    const int32_t rawSingleAction = singleTouch ? event->data.touch.action : -1;
    int32_t action[2] = {
        singleTouch
            ? (rawSingleAction == 0 ? VLS_NV_MULTITOUCH_DOWN :
               rawSingleAction == 1 ? VLS_NV_MULTITOUCH_UP :
               rawSingleAction == 2 ? VLS_NV_MULTITOUCH_MOVE :
               rawSingleAction == 3 ? VLS_NV_MULTITOUCH_CANCEL : 0)
            : (event->data.multi.action & 0xFF),
        singleTouch ? VLS_NV_MULTITOUCH_UP : ((event->data.multi.action >> 8) & 0xFF)
    };
    float x[2] = {
        singleTouch ? event->data.touch.x : event->data.multi.x1,
        singleTouch ? 0.0f : event->data.multi.x2
    };
    float y[2] = {
        singleTouch ? event->data.touch.y : event->data.multi.y1,
        singleTouch ? 0.0f : event->data.multi.y2
    };
    const int fingerCount = singleTouch ? 1 : 2;
    const int width = std::max(1, static_cast<int>(RsGlobal.maximumWidth));
    const int height = std::max(1, static_cast<int>(RsGlobal.maximumHeight));
    bool consumedFinger[2] = {false, false};

    for (int finger = 0; finger < fingerCount; ++finger) {
        int32_t routedAction = action[finger];
        if (routedAction == VLS_NV_MULTITOUCH_UP &&
            x[finger] == 0.0f && y[finger] == 0.0f) {
            x[finger] = g_NVLastX[static_cast<size_t>(finger)];
            y[finger] = g_NVLastY[static_cast<size_t>(finger)];
        }

        TraceTouch("NVEVENT_RAW", finger,
                   singleTouch ? rawSingleAction : routedAction,
                   x[finger], y[finger], false);

        int touchType = 0;
        if (routedAction == VLS_NV_MULTITOUCH_DOWN) {
            touchType = 2;
        } else if (routedAction == VLS_NV_MULTITOUCH_MOVE) {
            // A single-touch MOVE cannot establish ownership: only the physical
            // DOWN edge may claim the gesture. Keep the legacy recovery behavior
            // for the two-slot multitouch packet.
            if (!singleTouch &&
                g_NVLastAction[static_cast<size_t>(finger)] != VLS_NV_MULTITOUCH_DOWN &&
                g_NVLastAction[static_cast<size_t>(finger)] != VLS_NV_MULTITOUCH_MOVE) {
                routedAction = VLS_NV_MULTITOUCH_DOWN;
                touchType = 2;
            } else {
                touchType = 3;
            }
        } else if (routedAction == VLS_NV_MULTITOUCH_UP) {
            touchType = 1;
        } else if (routedAction == VLS_NV_MULTITOUCH_CANCEL) {
            touchType = 4;
        }

        const bool consumed = touchType != 0 &&
            g_Coordinator.ProcessTouch(touchType, finger, x[finger], y[finger], width, height);
        consumedFinger[finger] = consumed;
        if (touchType != 0)
            TraceTouch("NVEVENT", finger, touchType, x[finger], y[finger], consumed);

        const int32_t physicalAction = routedAction;
        const float physicalX = x[finger];
        const float physicalY = y[finger];
        if (consumed) {
            routedAction = VLS_NV_MULTITOUCH_UP;
            x[finger] = 0.0f;
            y[finger] = 0.0f;
        }

        action[finger] = routedAction;
        g_NVLastAction[static_cast<size_t>(finger)] = physicalAction;
        if (physicalAction != VLS_NV_MULTITOUCH_UP) {
            g_NVLastX[static_cast<size_t>(finger)] = physicalX;
            g_NVLastY[static_cast<size_t>(finger)] = physicalY;
        }
    }

    if (singleTouch) {
        // Preserve the game's original Android action unchanged for gameplay
        // touches. A captured touch is rewritten to Android ACTION_UP (1) so
        // the game never receives its DOWN/MOVE sequence.
        if (consumedFinger[0]) {
            event->data.touch.action = 1;
            event->data.touch.x = 0.0f;
            event->data.touch.y = 0.0f;
        }
    } else {
        event->data.multi.action = action[0] | (action[1] << 8);
        event->data.multi.x1 = x[0];
        event->data.multi.y1 = y[0];
        event->data.multi.x2 = x[1];
        event->data.multi.y2 = y[1];
    }
    return received;
}

bool Hooked_IsDoubleTapped(int widget, bool enabled, int finger) {
    if (ShouldFilterReleasedTouch(finger) || !g_pfnOriginalIsDoubleTapped)
        return false;
    return g_pfnOriginalIsDoubleTapped(widget, enabled, finger);
}

// Poll GTA's authoritative CTouchInterface state. NVEvent's local packet layout
// is not ABI-verified on the supported devices, so it is deliberately not used
// as an ImGui input source. Ownership is decided once by the shared coordinator;
// the same decision is consumed by the gameplay-query hooks.
void PollGameTouch(ImGuiIO &io, int width, int height) {
    if (!g_pfnOriginalIsTouchDown || !g_pfnOriginalGetTouchPosition || width <= 0 || height <= 0)
        return;

    std::array<bool, 2> down{};
    std::array<CVector2D, 2> position{};
    for (int finger = 0; finger < 2; ++finger) {
        down[static_cast<size_t>(finger)] = g_pfnOriginalIsTouchDown(finger);
        if (down[static_cast<size_t>(finger)]) {
            position[static_cast<size_t>(finger)] =
                ToScreenTouchPosition(g_pfnOriginalGetTouchPosition(finger));
            float &x = position[static_cast<size_t>(finger)].x;
            float &y = position[static_cast<size_t>(finger)].y;
            if (!std::isfinite(x) || !std::isfinite(y) || x < 0.0f || y < 0.0f ||
                x >= static_cast<float>(width) || y >= static_cast<float>(height))
                continue; // Invalid sample is not a physical UP; keep any latched owner.
        }

        const bool captured = g_Coordinator.ShouldConsumeGameTouch(
            finger, down[static_cast<size_t>(finger)],
            position[static_cast<size_t>(finger)].x,
            position[static_cast<size_t>(finger)].y);
        if (down[static_cast<size_t>(finger)] || g_PolledTouchCaptured[static_cast<size_t>(finger)])
            TracePolledTouch(finger, down[static_cast<size_t>(finger)], captured,
                             position[static_cast<size_t>(finger)].x, position[static_cast<size_t>(finger)].y);

        if (down[static_cast<size_t>(finger)] && captured) {
            if (!g_PolledTouchCaptured[static_cast<size_t>(finger)]) {
                g_PolledTouchCaptured[static_cast<size_t>(finger)] = true;
                if (!g_TouchDown) {
                    const float touchX = position[static_cast<size_t>(finger)].x;
                    const float touchY = position[static_cast<size_t>(finger)].y;
                    g_TouchSwipeScrollEligible = false;
                    g_TouchSwipeScrolling = false;
                    g_TouchSwipeStartX = touchX;
                    g_TouchSwipeStartY = touchY;
                    g_TouchSwipeLastY = touchY;

                    // Arm swipe scrolling only when the gesture starts on
                    // unoccupied content of a window that actually overflows.
                    // Buttons, sliders, inputs, title bars and scrollbars keep
                    // their existing ImGui touch behavior.
                    ImGuiContext *ctx = ImGui::GetCurrentContext();
                    ImGuiWindow *window = ctx ? ctx->HoveredWindow : nullptr;
                    if (window && window->Active && !window->Hidden &&
                        !(window->Flags & (ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoScrollWithMouse)) &&
                        window->ScrollMax.y > 1.0f && ctx->HoveredId == 0) {
                        const ImVec2 point(touchX, touchY);
                        const float scrollbarWidth = ImGui::GetStyle().ScrollbarSize;
                        const ImRect content = window->InnerRect;
                        if (content.Contains(point) &&
                            touchX < content.Max.x - scrollbarWidth) {
                            g_TouchSwipeScrollEligible = true;
                        }
                    }
                    QueueTouchEvent(io, 2, finger, touchX, touchY);
                }
            } else if (g_TouchDown && g_TouchFinger == finger) {
                const float touchX = position[static_cast<size_t>(finger)].x;
                const float touchY = position[static_cast<size_t>(finger)].y;
                // Queue the current pointer position before its wheel delta so
                // ImGui evaluates the scroll against this frame's touch location.
                QueueTouchEvent(io, 3, finger, touchX, touchY);
                if (g_TouchSwipeScrollEligible) {
                    const float totalX = touchX - g_TouchSwipeStartX;
                    const float totalY = touchY - g_TouchSwipeStartY;
                    if (!g_TouchSwipeScrolling &&
                        std::fabs(totalY) >= 8.0f &&
                        std::fabs(totalY) > std::fabs(totalX) * 1.15f) {
                        g_TouchSwipeScrolling = true;
                        // Replay the threshold-crossing distance so the first
                        // visible movement is not lost.
                        io.AddMouseWheelEvent(0.0f, totalY / 75.0f);
                    } else if (g_TouchSwipeScrolling) {
                        const float deltaY = touchY - g_TouchSwipeLastY;
                        if (std::isfinite(deltaY) && std::fabs(deltaY) > 0.01f)
                            io.AddMouseWheelEvent(0.0f, deltaY / 75.0f);
                    }
                }
                g_TouchSwipeLastY = touchY;
            }
        } else if (!down[static_cast<size_t>(finger)] &&
                   g_PolledTouchCaptured[static_cast<size_t>(finger)]) {
            if (g_TouchDown && g_TouchFinger == finger)
                QueueTouchEvent(io, 1, finger, g_LastTouchX, g_LastTouchY);
            g_TouchSwipeScrollEligible = false;
            g_TouchSwipeScrolling = false;
            g_PolledTouchCaptured[static_cast<size_t>(finger)] = false;
        }
    }

    if (!g_TouchDown) {
        for (int finger = 0; finger < 2; ++finger) {
            if (!g_PolledTouchCaptured[static_cast<size_t>(finger)] ||
                !down[static_cast<size_t>(finger)])
                continue;
            QueueTouchEvent(io, 2, finger, position[static_cast<size_t>(finger)].x,
                            position[static_cast<size_t>(finger)].y);
            break;
        }
    }
}

bool CopyPixels(unsigned char *dst, int dstPitch, const unsigned char *src, int srcPitch, int width, int height) {
    if (!dst || !src || width <= 0 || height <= 0)
        return false;
    const int rowBytes = width * 4;
    if (dstPitch < rowBytes || srcPitch < rowBytes)
        return false;
    for (int y = 0; y < height; ++y)
        std::memcpy(dst + static_cast<size_t>(y) * dstPitch, src + static_cast<size_t>(y) * srcPitch, rowBytes);
    return true;
}

void SetState(RwRenderState state, uintptr_t value) { RwRenderStateSet(state, reinterpret_cast<void *>(value)); }

void SetupRenderState(const ImDrawList *, const ImDrawCmd *) {
    SetState(rwRENDERSTATEZTESTENABLE, false);
    SetState(rwRENDERSTATEZWRITEENABLE, false);
    SetState(rwRENDERSTATEVERTEXALPHAENABLE, true);
    SetState(rwRENDERSTATESRCBLEND, rwBLENDSRCALPHA);
    SetState(rwRENDERSTATEDESTBLEND, rwBLENDINVSRCALPHA);
    SetState(rwRENDERSTATEFOGENABLE, false);
    SetState(rwRENDERSTATECULLMODE, rwCULLMODECULLNONE);
    SetState(rwRENDERSTATEALPHATESTFUNCTION, rwALPHATESTFUNCTIONGREATER);
    SetState(rwRENDERSTATEALPHATESTFUNCTIONREF, 0);
    SetState(rwRENDERSTATETEXTUREFILTER, rwFILTERLINEAR);
    SetState(rwRENDERSTATETEXTUREADDRESS, rwTEXTUREADDRESSCLAMP);
}

void SetSamplerLinear(const ImDrawList *, const ImDrawCmd *) { SetState(rwRENDERSTATETEXTUREFILTER, rwFILTERLINEAR); }

void SetSamplerNearest(const ImDrawList *, const ImDrawCmd *) { SetState(rwRENDERSTATETEXTUREFILTER, rwFILTERNEAREST); }

struct SavedRenderState {
    static constexpr RwRenderState states[] = {
        rwRENDERSTATEZTESTENABLE,   rwRENDERSTATEZWRITEENABLE,      rwRENDERSTATEVERTEXALPHAENABLE,
        rwRENDERSTATESRCBLEND,      rwRENDERSTATEDESTBLEND,         rwRENDERSTATEFOGENABLE,
        rwRENDERSTATECULLMODE,      rwRENDERSTATEALPHATESTFUNCTION, rwRENDERSTATEALPHATESTFUNCTIONREF,
        rwRENDERSTATETEXTUREFILTER, rwRENDERSTATETEXTUREADDRESS,    rwRENDERSTATETEXTURERASTER};
    uintptr_t values[std::size(states)]{};
    bool valid[std::size(states)]{};

    SavedRenderState() {
        for (size_t i = 0; i < std::size(states); ++i)
            valid[i] = RwRenderStateGet(states[i], &values[i]) != 0;
    }
    ~SavedRenderState() {
        for (size_t i = 0; i < std::size(states); ++i)
            if (valid[i])
                SetState(states[i], values[i]);
    }
};

void DestroyTexture(ImTextureData *texture) {
    if (auto *raster = static_cast<RwRaster *>(texture->BackendUserData))
        RwRasterDestroy(raster);
    texture->BackendUserData = nullptr;
    texture->SetTexID(ImTextureID_Invalid);
    texture->SetStatus(ImTextureStatus_Destroyed);
}

bool UpdateTexture(ImTextureData *texture) {
    if (texture->Status == ImTextureStatus_WantDestroy) {
        if (texture->UnusedFrames > 0)
            DestroyTexture(texture);
        return true;
    }
    if (texture->Status != ImTextureStatus_WantCreate && texture->Status != ImTextureStatus_WantUpdates)
        return true;
    if (texture->Format != ImTextureFormat_RGBA32)
        return false;

    const bool creating = texture->Status == ImTextureStatus_WantCreate;
    const auto freeImage = [](RwImage *image) { RwImageDestroy(image); };
    std::unique_ptr<RwImage, decltype(freeImage)> image(RwImageCreate(texture->Width, texture->Height, 32), freeImage);
    if (!image || !RwImageAllocatePixels(image.get()))
        return false;
    if (!CopyPixels(image->cpPixels, image->stride, static_cast<const unsigned char *>(texture->GetPixels()),
                    texture->GetPitch(), texture->Width, texture->Height))
        return false;

    auto *raster = static_cast<RwRaster *>(texture->BackendUserData);
    if (creating) {
        RwInt32 width{}, height{}, depth{}, format{};
        if (!RwImageFindRasterFormat(image.get(), rwRASTERTYPETEXTURE, &width, &height, &depth, &format))
            return false;
        raster = RwRasterCreate(width, height, depth, format);
        if (!raster)
            return false;
    }
    if (!raster || !RwRasterSetFromImage(raster, image.get())) {
        if (creating && raster)
            RwRasterDestroy(raster);
        return false;
    }
    texture->BackendUserData = raster;
    texture->SetTexID(static_cast<ImTextureID>(reinterpret_cast<uintptr_t>(raster)));
    texture->SetStatus(ImTextureStatus_OK);
    return true;
}

// Called by the provider once per frame for every plugin, back to front, with the touches this plugin owns.
void ClientFrame(void *, const ImGuiShared::Touch *events, uint32_t count, int32_t width, int32_t height,
                 float deltaTime) {
    if (!g_pImGuiContext)
        return;

    ImGui::SetCurrentContext(g_pImGuiContext);
    ImGuiIO &io = ImGui::GetIO();
    io.DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));
    io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);
    io.DeltaTime = deltaTime;

    // Feed ImGui from original CTouchInterface state before NewFrame().
    PollGameTouch(io, width, height);
    TraceImGuiButtonState("PRE_NEWFRAME", io);

    if (count > 0) {
        for (uint32_t i = 0; i < count; ++i) {
            const ImGuiShared::Touch &ev = events[i];
            logger->Info("VLS_TOUCH_TRACE CLIENT_FRAME event=%u finger=%d action=%d x=%.1f y=%.1f",
                         i, ev.finger, ev.type, ev.x, ev.y);
            QueueTouchEvent(io, ev.type, ev.finger, ev.x, ev.y);
        }
    }

    const float uiScale = std::clamp(static_cast<float>(height) / 720.0f, 0.8f, 2.0f);
    ImGuiStyle &style = ImGui::GetStyle();
    style.FontSizeBase = 22.0f * uiScale;
    style.FramePadding = ImVec2(10.0f * uiScale, 6.0f * uiScale);
    style.ScrollbarSize = 34.0f * uiScale;
    style.GrabMinSize = 56.0f * uiScale;
    style.ScrollbarRounding = 8.0f * uiScale;
    style.GrabRounding = 8.0f * uiScale;
    io.ConfigWindowsResizeFromEdges = true;
    ImGui::GetCurrentContext()->WindowsBorderHoverPadding = 28.0f * uiScale;

    ImGui::NewFrame();
    TraceImGuiButtonState("POST_NEWFRAME", io);

    if (g_UserRenderCallback)
        g_UserRenderCallback();

    ImGui::EndFrame();

    // Record every change in the visible top-level ImGui window set. This catches
    // one-frame settings/dialog windows that would be missed by periodic logging.
    static uint32_t uiTraceFrame = 0;
    static std::string lastWindowSnapshot;
    ++uiTraceFrame;
    std::string windowSnapshot;
    char frameState[256];
    const int frameStateLength = std::snprintf(
        frameState, sizeof(frameState),
        "frame=%u callback=%d windowCount=%d activeId=%u wantMouse=%d wantKeyboard=%d",
        uiTraceFrame, g_UserRenderCallback ? 1 : 0,
        g_pImGuiContext ? g_pImGuiContext->Windows.Size : 0,
        g_pImGuiContext ? g_pImGuiContext->ActiveId : 0u,
        io.WantCaptureMouse ? 1 : 0, io.WantCaptureKeyboard ? 1 : 0);
    if (frameStateLength > 0 && static_cast<size_t>(frameStateLength) < sizeof(frameState))
        windowSnapshot.assign(frameState, static_cast<size_t>(frameStateLength));
    if (g_pImGuiContext) {
        for (const ImGuiWindow *win : g_pImGuiContext->Windows) {
            if (!win->Active || win->Hidden ||
                (win->Flags & ImGuiWindowFlags_ChildWindow))
                continue;
            char windowLine[384];
            const int windowLineLength = std::snprintf(
                windowLine, sizeof(windowLine),
                " | name=\"%s\" pos=(%.1f,%.1f) size=(%.1f,%.1f) flags=0x%08X",
                win->Name ? win->Name : "(unnamed)",
                win->Pos.x, win->Pos.y, win->Size.x, win->Size.y,
                static_cast<unsigned int>(win->Flags));
            if (windowLineLength > 0 && static_cast<size_t>(windowLineLength) < sizeof(windowLine))
                windowSnapshot.append(windowLine, static_cast<size_t>(windowLineLength));
        }
    }
    if (windowSnapshot != lastWindowSnapshot || uiTraceFrame % 120 == 0) {
        const std::string traceLine = "VLS_UI_WINDOW_TRACE " + windowSnapshot + "\n";
        VLS::ProfileStorage::AppendDiagnosticText("ui_lifecycle_trace.log", traceLine);
        logger->Info("%s", traceLine.c_str());
        lastWindowSnapshot = windowSnapshot;
    }

    // Only touches inside these rectangles reach ImGui; everything else (joystick, camera, gaps between
    // windows) stays with the game. Child windows are clipped by their parent, so only top-level windows count.
    // Collected after EndFrame: until then ImGui's invisible fallback "Debug" window (400x400 at 60,60) is still
    // active and would swallow taps on the radar and the top-left of the pause map.
    std::vector<ImGuiShared::Rect> rects;
    for (const ImGuiWindow *win : g_pImGuiContext->Windows) {
        if (win->Active && !win->Hidden && !(win->Flags & (ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_ChildWindow)))
            rects.push_back({win->Pos.x, win->Pos.y, win->Pos.x + win->Size.x, win->Pos.y + win->Size.y});
    }
    g_pSharedAPI->setRects(g_pSharedAPI->state, g_hClient, rects.data(), static_cast<uint32_t>(rects.size()));
    static uint32_t lastRectCount = 0xFFFFFFFF;
    static uint32_t rectTraceFrame = 0;
    ++rectTraceFrame;
    if (lastRectCount != rects.size() || rectTraceFrame % 120 == 0) {
        char summary[160];
        const int summaryLength = std::snprintf(summary, sizeof(summary),
            "VLS_TOUCH_TRACE RECTANGLES count=%u screen=%dx%d\n",
            static_cast<unsigned>(rects.size()), width, height);
        if (summaryLength > 0 && static_cast<size_t>(summaryLength) < sizeof(summary))
            VLS::ProfileStorage::AppendDiagnosticText("touch_runtime.log", std::string(summary, static_cast<size_t>(summaryLength)));
        logger->Info("VLS_TOUCH_TRACE RECTANGLES count=%u screen=%dx%d",
                     static_cast<unsigned>(rects.size()), width, height);
        for (size_t i = 0; i < rects.size(); ++i) {
            const auto &r = rects[i];
            char rectLine[192];
            const int rectLength = std::snprintf(rectLine, sizeof(rectLine),
                "VLS_TOUCH_TRACE RECT index=%u left=%.1f top=%.1f right=%.1f bottom=%.1f\n",
                static_cast<unsigned>(i), r.left, r.top, r.right, r.bottom);
            if (rectLength > 0 && static_cast<size_t>(rectLength) < sizeof(rectLine))
                VLS::ProfileStorage::AppendDiagnosticText("touch_runtime.log", std::string(rectLine, static_cast<size_t>(rectLength)));
            logger->Info("VLS_TOUCH_TRACE RECT index=%u left=%.1f top=%.1f right=%.1f bottom=%.1f",
                         static_cast<unsigned>(i), r.left, r.top, r.right, r.bottom);
        }
        lastRectCount = static_cast<uint32_t>(rects.size());
    }

    ImGui::Render();
    ImGui_ImplRenderWare_RenderDrawData(ImGui::GetDrawData());
}

void ClientReset(void *) {
    VLS::ProfileStorage::AppendDiagnosticText(
        "ui_lifecycle_trace.log",
        "VLS_UI_EVENT event=CLIENT_RESET renderer_context_preserved=1\n");
    logger->Info("VLS_UI_EVENT event=CLIENT_RESET renderer_context_preserved=1");
    g_TouchDown = false;
    g_TouchFinger = -1;
    g_LastTouchY = 0.0f;
    g_LastTouchX = 0.0f;
    g_TouchSwipeScrollEligible = false;
    g_TouchSwipeScrolling = false;
    g_TouchSwipeStartX = 0.0f;
    g_TouchSwipeStartY = 0.0f;
    g_TouchSwipeLastY = 0.0f;
    g_PolledTouchCaptured.fill(false);
    g_NVLastAction = {VLS_NV_MULTITOUCH_UP, VLS_NV_MULTITOUCH_UP};
    g_NVLastX.fill(0.0f);
    g_NVLastY.fill(0.0f);
    // RenderWare is still alive while the shared coordinator dispatches Reset().
    // Release this client's GPU rasters, but keep its ImGui context and shared
    // coordinator registration. Calling Shutdown() here removed the client
    // permanently: there is no post-RenderWare-init callback that would add it
    // again, so every VLS window (including the LED launcher) vanished.
    if (g_pImGuiContext) {
        ImGui::SetCurrentContext(g_pImGuiContext);
        for (auto *texture : ImGui::GetPlatformIO().Textures) {
            if (!texture->BackendUserData)
                continue;
            const bool recreateAfterReset =
                texture->Status == ImTextureStatus_OK ||
                texture->Status == ImTextureStatus_WantUpdates;
            DestroyTexture(texture);
            if (recreateAfterReset)
                texture->SetStatus(ImTextureStatus_WantCreate);
        }
    }

    // Allow the provider's next drawing pass to run immediately after reset.
    g_LastRenderFrame = 0xFFFFFFFF;
    g_LastRenderTime = 0;
}

void RenderFrame() {
    if (!g_ppEngine || !*g_ppEngine || !g_ppRenderQueue || !*g_ppRenderQueue)
        return;

    RsGlobalType *pScreen = &RsGlobal;
    if (!pScreen || pScreen->maximumWidth <= 0 || pScreen->maximumHeight <= 0)
        return;

    const int width = pScreen->maximumWidth;
    const int height = pScreen->maximumHeight;

    // Render2dStuff and MobileMenu::Render may both run in one frame. The pause-mode clock keeps ticking
    // while the game is paused (the gameplay clock freezes), so the pause menu still gets fresh UI frames.
    const uint32_t frameTimeMS = CTimer::m_snTimeInMillisecondsPauseMode;
    if (g_LastRenderFrame == frameTimeMS && frameTimeMS != 0)
        return;
    g_LastRenderFrame = frameTimeMS;

    // Calculate delta time
    uint32_t currentClockMS = CTimer::GetTimeMS();
    float deltaTime = 1.0f / 60.0f;
    if (g_LastRenderTime > 0 && currentClockMS >= g_LastRenderTime) {
        deltaTime = static_cast<float>(currentClockMS - g_LastRenderTime) / 1000.0f;
        if (deltaTime <= 0.0f || deltaTime > 0.1f)
            deltaTime = 1.0f / 60.0f;
    }
    g_LastRenderTime = currentClockMS;

    g_Coordinator.Frame(width, height, deltaTime);
}

void Hooked_MobileMenuRender(void *menu) {
    if (orig_MobileMenuRender)
        orig_MobileMenuRender(menu);
    RenderFrame();
}

void Hooked_ShutdownRenderWare() {
    g_Coordinator.Reset(); // Every plugin frees its ImGui textures while RenderWare is still alive.
    if (orig_ShutdownRenderWare)
        orig_ShutdownRenderWare();
}

void InstallProviderHooks() {
    // Hook the small query function rather than Android's large event dispatcher.
    // This filters gameplay reads only; raw touch remains available to ImGui.
    auto installTouchQuery = [](const char *symbol, void *hook, void **original) {
        void *target = reinterpret_cast<void *>(aml->GetSym(GetMainLibrary(), symbol));
        if (!target)
            return false;
        aml->Hook(target, hook, original);
        return *original != nullptr;
    };

    bool touchHooksOk = true;
    touchHooksOk = installTouchQuery("_ZN15CTouchInterface11IsTouchDownEi",
        reinterpret_cast<void *>(&Hooked_IsTouchDown),
        reinterpret_cast<void **>(&g_pfnOriginalIsTouchDown)) && touchHooksOk;
    touchHooksOk = installTouchQuery("_ZN15CTouchInterface9IsTouchedENS_9WidgetIDsEP9CVector2Di",
        reinterpret_cast<void *>(&Hooked_IsTouched),
        reinterpret_cast<void **>(&g_pfnOriginalIsTouched)) && touchHooksOk;
    touchHooksOk = installTouchQuery("_ZN15CTouchInterface10IsReleasedENS_9WidgetIDsEP9CVector2Di",
        reinterpret_cast<void *>(&Hooked_IsReleased),
        reinterpret_cast<void **>(&g_pfnOriginalIsReleased)) && touchHooksOk;
    touchHooksOk = installTouchQuery("_ZN15CTouchInterface14IsPinchZoomingENS_9WidgetIDsEP9CVector2Di",
        reinterpret_cast<void *>(&Hooked_IsPinchZooming),
        reinterpret_cast<void **>(&g_pfnOriginalIsPinchZooming)) && touchHooksOk;
    touchHooksOk = installTouchQuery("_ZN15CTouchInterface10IsHeldDownENS_9WidgetIDsEi",
        reinterpret_cast<void *>(&Hooked_IsHeldDown),
        reinterpret_cast<void **>(&g_pfnOriginalIsHeldDown)) && touchHooksOk;
    touchHooksOk = installTouchQuery("_ZN15CTouchInterface12IsSwipedDownENS_9WidgetIDsEi",
        reinterpret_cast<void *>(&Hooked_IsSwipedDown),
        reinterpret_cast<void **>(&g_pfnOriginalIsSwipedDown)) && touchHooksOk;
    touchHooksOk = installTouchQuery("_ZN15CTouchInterface12IsSwipedLeftENS_9WidgetIDsEi",
        reinterpret_cast<void *>(&Hooked_IsSwipedLeft),
        reinterpret_cast<void **>(&g_pfnOriginalIsSwipedLeft)) && touchHooksOk;
    touchHooksOk = installTouchQuery("_ZN15CTouchInterface13IsSwipedRightENS_9WidgetIDsEi",
        reinterpret_cast<void *>(&Hooked_IsSwipedRight),
        reinterpret_cast<void **>(&g_pfnOriginalIsSwipedRight)) && touchHooksOk;
    touchHooksOk = installTouchQuery("_ZN15CTouchInterface10IsSwipedUpENS_9WidgetIDsEi",
        reinterpret_cast<void *>(&Hooked_IsSwipedUp),
        reinterpret_cast<void **>(&g_pfnOriginalIsSwipedUp)) && touchHooksOk;
    touchHooksOk = installTouchQuery("_ZN15CTouchInterface14IsDoubleTappedENS_9WidgetIDsEbi",
        reinterpret_cast<void *>(&Hooked_IsDoubleTapped),
        reinterpret_cast<void **>(&g_pfnOriginalIsDoubleTapped)) && touchHooksOk;


    // CWidgetRegionLook is GTA's dedicated camera-look region. Its virtual
    // methods maintain their own touch state, bypassing CTouchInterface query
    // hooks. Filter only the finger latched by ImGui; other fingers remain native.
    auto installLookHook = [&](const char *symbol, void *hook, void **original) {
        void *target = reinterpret_cast<void *>(aml->GetSym(GetMainLibrary(), symbol));
        if (!target) {
            logger->Error("ImGui/RW: camera-look hook target missing: %s", symbol);
            return false;
        }
        aml->Hook(target, hook, original);
        const bool ok = *original != nullptr;
        logger->Info("ImGui/RW: camera-look hook %s %s", symbol, ok ? "installed" : "FAILED");
        return ok;
    };
    bool lookHooksOk = true;
    lookHooksOk = installLookHook("_ZN17CWidgetRegionLook10IsHeldDownEv",
        reinterpret_cast<void *>(&Hooked_LookIsHeldDown),
        reinterpret_cast<void **>(&g_pfnLookIsHeldDown)) && lookHooksOk;
    lookHooksOk = installLookHook("_ZN17CWidgetRegionLook14IsPinchZoomingEP9CVector2D",
        reinterpret_cast<void *>(&Hooked_LookIsPinchZooming),
        reinterpret_cast<void **>(&g_pfnLookIsPinchZooming)) && lookHooksOk;
    lookHooksOk = installLookHook("_ZN17CWidgetRegionLook12IsSwipedLeftEv",
        reinterpret_cast<void *>(&Hooked_LookIsSwipedLeft),
        reinterpret_cast<void **>(&g_pfnLookIsSwipedLeft)) && lookHooksOk;
    lookHooksOk = installLookHook("_ZN17CWidgetRegionLook13IsSwipedRightEv",
        reinterpret_cast<void *>(&Hooked_LookIsSwipedRight),
        reinterpret_cast<void **>(&g_pfnLookIsSwipedRight)) && lookHooksOk;
    lookHooksOk = installLookHook("_ZN17CWidgetRegionLook9IsTouchedEP9CVector2D",
        reinterpret_cast<void *>(&Hooked_LookIsTouched),
        reinterpret_cast<void **>(&g_pfnLookIsTouched)) && lookHooksOk;
    lookHooksOk = installLookHook("_ZN17CWidgetRegionLook14OnInitialTouchEv",
        reinterpret_cast<void *>(&Hooked_LookOnInitialTouch),
        reinterpret_cast<void **>(&g_pfnLookOnInitialTouch)) && lookHooksOk;
    lookHooksOk = installLookHook("_ZN17CWidgetRegionLook15OnReleasedTouchEv",
        reinterpret_cast<void *>(&Hooked_LookOnReleasedTouch),
        reinterpret_cast<void **>(&g_pfnLookOnReleasedTouch)) && lookHooksOk;
    lookHooksOk = installLookHook("_ZN17CWidgetRegionLook6UpdateEv",
        reinterpret_cast<void *>(&Hooked_LookUpdate),
        reinterpret_cast<void **>(&g_pfnLookUpdate)) && lookHooksOk;
    logger->Info("ImGui/RW: camera-look region isolation %s", lookHooksOk ? "installed" : "incomplete");

    // Do not parse NVEvent packets: the locally inferred NVEvent layout/action
    // fields are not valid on the tested Mali build. ImGui input is polled from
    // the original CTouchInterface getters in ClientFrame; gameplay filtering
    // uses the same coordinator ownership decision. AND_TouchEvent is untouched.
    logger->Info("ImGui/RW: using polled CTouchInterface input; NVEvent parser disabled");

    // Filter the coordinate getter instead of hooking Android's input dispatcher.
    // ImGui keeps the original pointer; gameplay receives an off-screen position only
    // for gestures that began inside an ImGui window.
    touchHooksOk = installTouchQuery("_ZN15CTouchInterface16GetTouchPositionEi",
        reinterpret_cast<void *>(&Hooked_GetTouchPosition),
        reinterpret_cast<void **>(&g_pfnOriginalGetTouchPosition)) && touchHooksOk;

    if (touchHooksOk)
        logger->Info("ImGui/RW: gameplay touch-query and coordinate filters installed");
    else
        logger->Error("ImGui/RW: one or more gameplay touch filters failed");

    // Hook render loop (2D pass and pause menu)
    Events::drawingEvent.after += RenderFrame;

    void *pMobileMenuRender = reinterpret_cast<void *>(aml->GetSym(GetMainLibrary(), "_ZN10MobileMenu6RenderEv"));
    if (pMobileMenuRender) {
        aml->Hook(pMobileMenuRender, reinterpret_cast<void *>(&Hooked_MobileMenuRender),
                  reinterpret_cast<void **>(&orig_MobileMenuRender));
    }

    void *pShutdown = reinterpret_cast<void *>(aml->GetSym(GetMainLibrary(), "_ZN5CGame18ShutdownRenderWareEv"));
    if (pShutdown) {
        aml->Hook(pShutdown, reinterpret_cast<void *>(&Hooked_ShutdownRenderWare),
                  reinterpret_cast<void **>(&orig_ShutdownRenderWare));
    }
}

// C ABI shims: other plugins call these through the published API, so only POD crosses the boundary.
ImGuiShared::Handle SharedAdd(void *state, const ImGuiShared::Client *client) {
    return client ? static_cast<ImGuiShared::Coordinator *>(state)->Add(*client) : 0;
}

void SharedRemove(void *state, ImGuiShared::Handle id) { static_cast<ImGuiShared::Coordinator *>(state)->Remove(id); }

void SharedSetRects(void *state, ImGuiShared::Handle id, const ImGuiShared::Rect *rects, uint32_t count) {
    static_cast<ImGuiShared::Coordinator *>(state)->SetRects(id, rects, count);
}

// The first plugin to initialize publishes its coordinator through AML and installs the hooks; later plugins
// join it, so the touched plugin's windows draw on top of the others. AML cannot unhook or unregister an
// interface, so the provider plugin must stay loaded for the whole session.
const ImGuiShared::API *AcquireSharedAPI() {
    static const ImGuiShared::API *const api = [] {
        using namespace ImGuiShared;
        const auto *existing = static_cast<const API *>(GetInterface(interfaceName));
        if (existing && existing->version == version && existing->bytes >= sizeof(API))
            return existing;

        static API local{version, sizeof(API), &g_Coordinator, SharedAdd, SharedRemove, SharedSetRects};
        if (existing)
            logger->Error("ImGui/RW: shared ImGui interface v%u is incompatible; windows will not share focus",
                          existing->version);
        else
            RegisterInterface(interfaceName, &local);
        InstallProviderHooks();
        return static_cast<const API *>(&local);
    }();
    return api;
}
} // namespace

bool ImGui_ImplRenderWare_InitRenderer() {
    if (!g_pImGuiContext) {
        logger->Error("ImGui/RW: renderer recovery requested without an ImGui context");
        return false;
    }
    ImGui::SetCurrentContext(g_pImGuiContext);

    g_pfnDrawIndexed = GetMainLibrarySymbol<DrawIndexedFn>(
        "_Z35RwIm2DRenderIndexedPrimitive_BUGFIX15RwPrimitiveTypeP14RwOpenGLVertexiPti");
    if (!g_pfnDrawIndexed)
        g_pfnDrawIndexed = GetMainLibrarySymbol<DrawIndexedFn>(
            "_Z28RwIm2DRenderIndexedPrimitive15RwPrimitiveTypeP14RwOpenGLVertexiPti");

    g_pfnSetScissor = GetMainLibrarySymbol<ScissorFn>("_ZN7CWidget10SetScissorER5CRect");
    g_pfnDefinedState2d = GetMainLibrarySymbol<DefinedState2dFn>("_Z14DefinedState2dv");
    g_ppEngine = GetMainLibrarySymbol<void **>("RwEngineInstance");
    g_ppRenderQueue = GetMainLibrarySymbol<void **>("renderQueue");
    g_pfNearZ = GetMainLibrarySymbol<float *>("_ZN9CSprite2d11NearScreenZE");
    g_pfRecipNearClip = GetMainLibrarySymbol<float *>("_ZN9CSprite2d13RecipNearClipE");

    if (!g_pfnDrawIndexed || !g_pfnSetScissor || !g_ppEngine || !g_ppRenderQueue || !g_pfNearZ || !g_pfRecipNearClip ||
        !RwRenderStateSet || !RwRenderStateGet || !RwImageCreate || !RwImageDestroy || !RwImageAllocatePixels ||
        !RwImageFindRasterFormat || !RwRasterCreate || !RwRasterDestroy || !RwRasterSetFromImage) {
        logger->Error("ImGui/RW: required RenderWare symbols missing; renderer disabled");
        return false;
    }

    auto &io = ImGui::GetIO();
    io.BackendRendererName = "imgui_impl_renderware";
    io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset | ImGuiBackendFlags_RendererHasTextures;

    auto &platform = ImGui::GetPlatformIO();
    platform.Renderer_TextureMaxWidth = platform.Renderer_TextureMaxHeight = 4096;
    platform.DrawCallback_ResetRenderState = SetupRenderState;
    platform.DrawCallback_SetSamplerLinear = SetSamplerLinear;
    platform.DrawCallback_SetSamplerNearest = SetSamplerNearest;
    return true;
}

bool ImGui_ImplRenderWare_Init(ImGui_RenderCallback renderCallback) {
    if (g_bInitialized)
        return true;

    VLS::ProfileStorage::AppendDiagnosticText(
        "touch_runtime.log", "\n=== VLS runtime touch diagnostic session ===\n");
    logger->Info("ImGui/RW: initializing...");

    IMGUI_CHECKVERSION();
    g_pImGuiContext = ImGui::CreateContext();
    ImGui::SetCurrentContext(g_pImGuiContext);

    auto &io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    ImGui::StyleColorsDark();

    g_UserRenderCallback = renderCallback;

    if (!ImGui_ImplRenderWare_InitRenderer()) {
        ImGui::DestroyContext(g_pImGuiContext);
        g_pImGuiContext = nullptr;
        return false;
    }

    g_pSharedAPI = AcquireSharedAPI();
    const ImGuiShared::Client client{nullptr, ClientFrame, ClientReset};
    g_hClient = g_pSharedAPI->add(g_pSharedAPI->state, &client);
    if (!g_hClient) {
        logger->Error("ImGui/RW: shared ImGui interface rejected this plugin");
        ImGui::DestroyContext(g_pImGuiContext);
        g_pImGuiContext = nullptr;
        return false;
    }

    g_bInitialized = true;
    logger->Info("ImGui/RW: initialized successfully");
    return true;
}

void ImGui_ImplRenderWare_Shutdown() {
    if (g_bShutdownProtected) {
        logger->Info("ImGui/RW: shutdown blocked by active VLS UI protection");
        return;
    }
    if (!g_bInitialized)
        return;

    VLS::ProfileStorage::AppendDiagnosticText(
        "ui_lifecycle_trace.log",
        "VLS_UI_EVENT event=BACKEND_SHUTDOWN begin=1\n");
    logger->Info("VLS_UI_EVENT event=BACKEND_SHUTDOWN begin=1");

    if (g_hClient)
        g_pSharedAPI->remove(g_pSharedAPI->state, g_hClient);
    g_hClient = 0;

    if (g_pImGuiContext) {
        ImGui::SetCurrentContext(g_pImGuiContext);
        for (auto *texture : ImGui::GetPlatformIO().Textures) {
            if (texture->BackendUserData && texture->RefCount == 1)
                DestroyTexture(texture);
        }
        ImGui::GetPlatformIO().ClearRendererHandlers();
        ImGui::DestroyContext(g_pImGuiContext);
        g_pImGuiContext = nullptr;
    }

    g_bInitialized = false;
    VLS::ProfileStorage::AppendDiagnosticText(
        "ui_lifecycle_trace.log",
        "VLS_UI_EVENT event=BACKEND_SHUTDOWN complete=1\n");
    logger->Info("VLS_UI_EVENT event=BACKEND_SHUTDOWN complete=1");
    logger->Info("ImGui/RW: shutdown completed");
}

void ImGui_ImplRenderWare_SetShutdownProtection(bool enabled) {
    // Once VLS has registered its persistent launcher/editor client, no later
    // caller may silently unlock the backend and destroy its context/client.
    if (g_bShutdownProtected && !enabled) {
        logger->Info("ImGui/RW: attempted shutdown-protection removal blocked");
        return;
    }
    g_bShutdownProtected = enabled;
    logger->Info("ImGui/RW: shutdown protection %s", enabled ? "enabled" : "disabled");
}

bool ImGui_ImplRenderWare_RenderDrawData(ImDrawData *drawData) {
    static_assert(sizeof(ImDrawIdx) == sizeof(RwImVertexIndex), "RenderWare requires 16-bit indices");
    static_assert(sizeof(RwIm2DVertex) == 28, "GTA SA mobile vertex layout mismatch");
    if (!drawData || !drawData->Valid || !g_ppEngine || !*g_ppEngine || !g_ppRenderQueue || !*g_ppRenderQueue)
        return false;

    if (drawData->Textures) {
        for (auto *texture : *drawData->Textures) {
            if (!UpdateTexture(texture))
                return false;
        }
    }

    if (drawData->TotalVtxCount == 0)
        return true;

    const float width = drawData->DisplaySize.x * drawData->FramebufferScale.x;
    const float height = drawData->DisplaySize.y * drawData->FramebufferScale.y;
    if (width <= 0 || height <= 0 || !std::isfinite(width) || !std::isfinite(height))
        return false;

    const SavedRenderState saved;
    SetupRenderState(nullptr, nullptr);

    for (const auto *list : drawData->CmdLists) {
        g_VertexBuffer.resize(list->VtxBuffer.Size);
        for (int i = 0; i < list->VtxBuffer.Size; ++i) {
            const auto &src = list->VtxBuffer[i];
            auto &dst = g_VertexBuffer[i];
            dst.x = (src.pos.x - drawData->DisplayPos.x) * drawData->FramebufferScale.x;
            dst.y = (src.pos.y - drawData->DisplayPos.y) * drawData->FramebufferScale.y;
            dst.z = *g_pfNearZ;
            dst.rhw = *g_pfRecipNearClip;
            dst.emissiveColor = src.col;
            dst.u = src.uv.x;
            dst.v = src.uv.y;
        }

        for (const auto &command : list->CmdBuffer) {
            if (command.UserCallback) {
                if (command.UserCallback == ImDrawCallback_ResetRenderState)
                    SetupRenderState(list, &command);
                else
                    command.UserCallback(list, &command);
                continue;
            }

            const float left =
                std::clamp((command.ClipRect.x - drawData->DisplayPos.x) * drawData->FramebufferScale.x, 0.0f, width);
            const float top =
                std::clamp((command.ClipRect.y - drawData->DisplayPos.y) * drawData->FramebufferScale.y, 0.0f, height);
            const float right =
                std::clamp((command.ClipRect.z - drawData->DisplayPos.x) * drawData->FramebufferScale.x, 0.0f, width);
            const float bottom =
                std::clamp((command.ClipRect.w - drawData->DisplayPos.y) * drawData->FramebufferScale.y, 0.0f, height);

            if (left >= right || top >= bottom || command.ElemCount == 0)
                continue;
            if (command.IdxOffset > static_cast<unsigned>(list->IdxBuffer.Size) ||
                command.ElemCount > static_cast<unsigned>(list->IdxBuffer.Size) - command.IdxOffset ||
                command.VtxOffset >= static_cast<unsigned>(list->VtxBuffer.Size))
                continue;

            struct {
                float left, bottom, right, top;
            } clip{left, bottom, right, top};
            g_pfnSetScissor(*(CRect *)(void *)&clip);

            SetState(rwRENDERSTATETEXTURERASTER, static_cast<uintptr_t>(command.GetTexID()));
            g_pfnDrawIndexed(rwPRIMTYPETRILIST, g_VertexBuffer.data() + command.VtxOffset,
                             list->VtxBuffer.Size - static_cast<int>(command.VtxOffset),
                             list->IdxBuffer.Data + command.IdxOffset, static_cast<int>(command.ElemCount));

            struct {
                float left, bottom, right, top;
            } resetScissor{0.0f, 0.0f, 0.0f, 0.0f};
            g_pfnSetScissor(*(CRect *)(void *)&resetScissor);
        }
    }

    SetState(rwRENDERSTATETEXTURERASTER, 0);
    struct {
        float left, bottom, right, top;
    } resetScissor{0.0f, 0.0f, 0.0f, 0.0f};
    g_pfnSetScissor(*(CRect *)(void *)&resetScissor);

    if (g_pfnDefinedState2d)
        g_pfnDefinedState2d();

    return true;
}
