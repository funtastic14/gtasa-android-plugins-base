#include "gui.h"

#include "logic.h"

#include <mod/logger.h>
#include <mod/music_player.h>
#include <mod/texture_loader.h>
#include <plugin-sdk/game_sa/engine/RsGlobal.h>
#include <plugin-sdk/game_sa/engine/Pad.h>
#include <plugin-sdk/game_sa/other/Widgets.h>
#include <plugin-sdk/renderware/imgui/imgui_impl_renderware.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>

namespace {
bool g_bMenuOpen = false;
int g_nHour = 12;
int g_nMinute = 0;
int g_nWeatherIndex = 0;
float g_fMusicVolume = 1.0f;
bool g_bMusicLoop = true;

const char *g_szTextBox = nullptr; // Points at a string literal.
float g_fTextBoxSecondsLeft = 0.0f;
bool g_bLoadedMessageShown = false;

RwTexture *g_pButtonTexture = nullptr;
bool g_bButtonLoadTried = false;

ImFont *g_pFont = nullptr; // Owned by this plugin's ImGui font atlas.
bool g_bFontLoadTried = false;

constexpr int kGameWidgetCount = 190;

struct WidgetInputSnapshot {
    CWidget *widget = nullptr;
    bool enabled = false;
    bool cachedEnabled = false;
};

std::array<WidgetInputSnapshot, kGameWidgetCount> g_widgetInputSnapshot{};
u16 g_savedDisablePlayerControls = 0;
bool g_bInputCaptureActive = false;
bool g_bInputCaptureWarningShown = false;

CWidget **GetGameWidgetArray() {
    const uintptr_t gameBase = GetMainLibraryAddress();
    if (!gameBase)
        return nullptr;

    uintptr_t pointerSlot = 0;
#if defined(__arm__) && !defined(__aarch64__)
    const uint32_t gameFingerprint = *reinterpret_cast<const uint32_t *>(gameBase + 0x202020);
    if (gameFingerprint == 0xE8BDB001u) {
        // GTA SA 2.00 ARM32
        pointerSlot = gameBase + 0x67947Cu;
    } else if (gameFingerprint == 0x61766E49u) {
        // GTA SA 2.10 ARM32
        pointerSlot = gameBase + 0x679474u;
    } else {
        return nullptr;
    }
#else
    // GTA SA 2.10 ARM64
    pointerSlot = gameBase + 0x850910u;
#endif

    return *reinterpret_cast<CWidget ***>(pointerSlot);
}

void BeginInputCapture() {
    if (g_bInputCaptureActive)
        return;

    CPad *pad = CPad::GetPad(0);
    CWidget **widgets = GetGameWidgetArray();
    if (!pad || !widgets) {
        if (!g_bInputCaptureWarningShown) {
            logger->Info("VLS menu input capture unavailable: unsupported touch-widget layout");
            g_bInputCaptureWarningShown = true;
        }
        return;
    }

    g_savedDisablePlayerControls = pad->DisablePlayerControls;

    for (int i = 0; i < kGameWidgetCount; ++i) {
        CWidget *widget = widgets[i];
        g_widgetInputSnapshot[i] = {
            widget,
            widget ? widget->m_bEnabled : false,
            widget ? widget->m_bCachedEnabled : false
        };
    }

    // GTA's own touch interface stops dispatching gameplay widgets while this
    // flag is set. Raw pointer coordinates remain available for ImGui polling.
    pad->DisablePlayerControls = 1;
    g_bInputCaptureActive = true;
    logger->Info("VLS menu input capture enabled");
}

void RestoreInputCapture(bool force) {
    if (!g_bInputCaptureActive)
        return;

    if (!force && (CTouchInterface::IsTouchDown(0) || CTouchInterface::IsTouchDown(1)))
        return;

    CWidget **widgets = GetGameWidgetArray();
    if (widgets) {
        for (int i = 0; i < kGameWidgetCount; ++i) {
            const WidgetInputSnapshot &snapshot = g_widgetInputSnapshot[i];
            if (!snapshot.widget || widgets[i] != snapshot.widget)
                continue;

            widgets[i]->m_bEnabled = snapshot.enabled;
            widgets[i]->m_bCachedEnabled = snapshot.cachedEnabled;
        }
    }

    CPad *pad = CPad::GetPad(0);
    if (pad && pad->DisablePlayerControls <= 1)
        pad->DisablePlayerControls = g_savedDisablePlayerControls;

    g_bInputCaptureActive = false;
    g_widgetInputSnapshot.fill({});
    logger->Info("VLS menu input capture released");
}

void UpdateInputCapture() {
    if (g_bMenuOpen) {
        BeginInputCapture();
        if (g_bInputCaptureActive) {
            CPad *pad = CPad::GetPad(0);
            if (pad && (pad->DisablePlayerControls == g_savedDisablePlayerControls ||
                        pad->DisablePlayerControls == 0))
                pad->DisablePlayerControls = 1;
        }
    } else {
        RestoreInputCapture(!Logic::IsPlayerReady());
    }
}

void LoadButtonTextureOnce() {
    if (g_bButtonLoadTried)
        return;
    g_bButtonLoadTried = true;

    const std::string path = Logic::FindAsset({"button.png", "button.jpg", "button.jpeg"});
    if (!path.empty())
        g_pButtonTexture = TextureLoader::LoadTextureFromFile(path.c_str());
}

// ImGui 1.92 rasterizes glyphs on demand at any size, so one font file serves every UI scale.
ImFont *LoadFontOnce() {
    if (g_bFontLoadTried)
        return g_pFont;
    g_bFontLoadTried = true;

    const std::string path = Logic::FindAsset({"font.ttf", "font.otf"});
    if (path.empty()) {
        logger->Info("font.ttf/font.otf not found; using ImGui's default font");
        return nullptr;
    }

    ImFontConfig config;
    config.Flags |= ImFontFlags_NoLoadError; // Report failures through our logger instead of ImGui's assert path.
    g_pFont = ImGui::GetIO().Fonts->AddFontFromFileTTF(path.c_str(), 0.0f, &config);
    if (g_pFont)
        logger->Info("Loaded font %s", path.c_str());
    else
        logger->Error("Failed to load font %s", path.c_str());
    return g_pFont;
}

// Like CLEO's show_text_box: a short message in the top-left corner.
void ShowTextBox(const char *text) {
    g_szTextBox = text;
    g_fTextBoxSecondsLeft = 3.0f;
}

void DrawTextBox(float scale) {
    if (g_fTextBoxSecondsLeft <= 0.0f)
        return;
    g_fTextBoxSecondsLeft -= ImGui::GetIO().DeltaTime;

    ImGui::SetNextWindowPos(ImVec2(40.0f * scale, 40.0f * scale));
    ImGui::SetNextWindowBgAlpha(0.75f);
    // NoInputs keeps the box out of the touch rects, so taps on it still reach the game.
    if (ImGui::Begin("##TextBox", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs |
                         ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing)) {
        ImGui::PushTextWrapPos(380.0f * scale);
        ImGui::TextUnformatted(g_szTextBox);
        ImGui::PopTextWrapPos();
    }
    ImGui::End();
}

// The backend has no built-in menu. This launcher is example policy: move, restyle or remove it.
void DrawLauncher(float scale) {
    LoadButtonTextureOnce();
    const bool hasImage = g_pButtonTexture && g_pButtonTexture->raster;
    const ImVec2 size = hasImage ? ImVec2(84.0f * scale, 84.0f * scale) : ImVec2(120.0f * scale, 58.0f * scale);

    // Keep the launcher away from the bottom-center map/pause control.
    // Place it toward the screen's inner-right area, scaled for the current resolution.
    // Use ImGui's actual coordinate space and force the launcher position every frame.
    const ImVec2 displaySize = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(
        ImVec2((displaySize.x - size.x) * 0.72f + 200.0f, (displaySize.y - size.y) * 0.52f - 50.0f),
        ImGuiCond_Always);
    ImGui::SetNextWindowSize(size, ImGuiCond_Always);
    // Apply alpha to this launcher window only; the trainer/menu is drawn separately at full opacity.
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.5f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    if (ImGui::Begin("##Launcher", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove |
                         ImGuiWindowFlags_NoSavedSettings)) {
        bool pressed = false;
        if (hasImage) {
            // The RenderWare backend uses RwRaster * as ImTextureID.
            const auto textureId = static_cast<ImTextureID>(reinterpret_cast<uintptr_t>(g_pButtonTexture->raster));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, 0));
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.2f, 0.2f, 0.2f, 0.4f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.4f, 0.4f, 0.4f, 0.6f));
            // Window alpha above controls launcher opacity consistently across render backends.
            pressed = ImGui::ImageButton("##LauncherImage", ImTextureRef(textureId), size);
            ImGui::PopStyleColor(3);
            ImGui::PopStyleVar();
        } else {
            pressed = ImGui::Button("MENU", size);
        }
        if (pressed)
            g_bMenuOpen = !g_bMenuOpen;
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleVar();
}

void DrawTimeTab(float scale) {
    ImGui::SliderInt("Hour", &g_nHour, 0, 23);
    ImGui::SliderInt("Minute", &g_nMinute, 0, 59);

    ImGui::BeginDisabled(!Logic::IsPlayerReady());
    if (ImGui::Button("Set Time", ImVec2(-1, 40.0f * scale))) {
        Logic::SetTime(g_nHour, g_nMinute);
        ShowTextBox("Time changed!");
    }

    ImGui::Separator();
    const struct {
        const char *label;
        int hour;
    } presets[] = {{"Day (12:00)", 12}, {"Night (00:00)", 0}, {"Morning (08:00)", 8}};
    for (size_t i = 0; i < IM_ARRAYSIZE(presets); ++i) {
        if (i > 0)
            ImGui::SameLine();
        if (ImGui::Button(presets[i].label, ImVec2(105.0f * scale, 36.0f * scale))) {
            g_nHour = presets[i].hour;
            g_nMinute = 0;
            Logic::SetTime(g_nHour, g_nMinute);
        }
    }
    ImGui::EndDisabled();
}

void DrawWeatherTab(float scale) {
    ImGui::Combo("Preset", &g_nWeatherIndex, Logic::weatherPresetNames, Logic::weatherPresetCount);

    ImGui::BeginDisabled(!Logic::IsPlayerReady());
    if (ImGui::Button("Set Weather", ImVec2(-1, 40.0f * scale))) {
        Logic::SetWeatherPreset(g_nWeatherIndex);
        ShowTextBox("Weather changed!");
    }
    if (ImGui::Button("Restore Natural Weather", ImVec2(-1, 36.0f * scale))) {
        Logic::RestoreWeather();
        ShowTextBox("Natural weather restored!");
    }
    ImGui::EndDisabled();
}

void DrawTeleportTab(float scale) {
    ImGui::TextWrapped("Place a waypoint on the pause map, then tap the button below to teleport.");
    ImGui::Spacing();

    ImGui::BeginDisabled(!Logic::IsPlayerReady());
    if (ImGui::Button("Teleport to Waypoint", ImVec2(-1, 48.0f * scale)))
        ShowTextBox(Logic::TeleportToWaypoint());
    ImGui::EndDisabled();
}

void DrawMusicTab(float scale) {
    MusicPlayer &music = Logic::Music();
    const bool playing = music.IsPlaying();
    if (ImGui::Button(playing ? "Pause" : "Play", ImVec2(160.0f * scale, 40.0f * scale))) {
        if (playing)
            music.Pause();
        else if (const char *error = Logic::PlayMusic(g_fMusicVolume, g_bMusicLoop))
            ShowTextBox(error);
    }
    ImGui::SameLine();
    if (ImGui::Button("Stop", ImVec2(160.0f * scale, 40.0f * scale)))
        music.Stop();

    if (ImGui::SliderFloat("Volume", &g_fMusicVolume, 0.0f, 1.0f))
        music.SetVolume(g_fMusicVolume);
    if (ImGui::Checkbox("Loop", &g_bMusicLoop))
        music.SetLooping(g_bMusicLoop);
}

void DrawTrainerUI(float scale) {
    ImGui::SetNextWindowPos(ImVec2(RsGlobal.maximumWidth * 0.5f, RsGlobal.maximumHeight * 0.45f),
                            ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(460.0f * scale, 340.0f * scale), ImGuiCond_FirstUseEver);

    if (ImGui::Begin("Simple Trainer###TrainerWindow", &g_bMenuOpen, ImGuiWindowFlags_NoCollapse)) {
        if (ImGui::Button("OPEN STROBO EYES EDITOR", ImVec2(-1, 44.0f * scale))) {
            Logic::OpenStroboEyesEditor();
            ShowTextBox("Strobo Eyes editor opened. Select texture and save profile.");
        }
        ImGui::Separator();
        if (ImGui::BeginTabBar("TrainerTabs")) {
            const struct {
                const char *label;
                void (*draw)(float);
            } tabs[] = {{"Time", DrawTimeTab},
                        {"Weather", DrawWeatherTab},
                        {"Teleport", DrawTeleportTab},
                        {"Music", DrawMusicTab}};
            for (const auto &tab : tabs) {
                if (ImGui::BeginTabItem(tab.label)) {
                    tab.draw(scale);
                    ImGui::EndTabItem();
                }
            }
            ImGui::EndTabBar();
        }

        if (!Logic::IsPlayerReady()) {
            ImGui::Separator();
            ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "(In-game world not loaded)");
        }
    }
    ImGui::End();
}
} // namespace

namespace Gui {
void Draw() {
    const float scale = std::clamp(static_cast<float>(RsGlobal.maximumHeight) / 720.0f, 0.8f, 2.0f);
    // The launcher is a gameplay control, not a main-menu overlay.
    if (Logic::IsPlayerReady()) {
        DrawLauncher(scale);
    } else {
        g_bMenuOpen = false;
    }

    // First spawn in-game. Drawn with ImGui instead of CSprite2d/CFont so it can use the custom font.
    if (!g_bLoadedMessageShown && Logic::IsPlayerReady()) {
        g_bLoadedMessageShown = true;
        ShowTextBox("mod loaded!");
    }

    // A null font keeps ImGui's default font; size 0 keeps the size the backend set for this frame.
    ImGui::PushFont(LoadFontOnce(), 0.0f);
    DrawTextBox(scale);
    if (g_bMenuOpen)
        DrawTrainerUI(scale);
    ImGui::PopFont();

    UpdateInputCapture();
}

void Shutdown() {
    RestoreInputCapture(true);

    if (g_pButtonTexture)
        RwTextureDestroy(g_pButtonTexture);
    g_pButtonTexture = nullptr;
    g_bButtonLoadTried = false; // RenderWare may start again; reload the button then.
    g_pFont = nullptr;          // Freed with the ImGui context when the backend shuts down.
    g_bFontLoadTried = false;
}
} // namespace Gui
