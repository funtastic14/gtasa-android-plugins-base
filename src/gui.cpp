#include "gui.h"

#include "logic.h"

#include <mod/config.h>
#include <mod/logger.h>
#include <mod/music_player.h>
#include <mod/texture_loader.h>
#include <plugin-sdk/game_sa/engine/RsGlobal.h>
#include <plugin-sdk/renderware/imgui/imgui_impl_renderware.h>

#include <algorithm>
#include <cstdint>
#include <cmath>
#include <string>

namespace {
bool g_bMenuOpen = false;
ConfigEntry *g_pLauncherOffsetX = nullptr;
ConfigEntry *g_pLauncherOffsetY = nullptr;
ConfigEntry *g_pTrainerWidth = nullptr;
ConfigEntry *g_pTrainerHeight = nullptr;
bool g_bTrainerSizeInitialized = false;
bool g_bLauncherDragMoved = false;
ImVec2 g_LastTrainerSize(0.0f, 0.0f);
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

void EnsureLauncherConfig() {
    if (!cfg) return;
    if (!g_pLauncherOffsetX) g_pLauncherOffsetX = cfg->Bind("LauncherOffsetX", 0.0f, "Launcher");
    if (!g_pLauncherOffsetY) g_pLauncherOffsetY = cfg->Bind("LauncherOffsetY", 150.0f, "Launcher");
    if (!g_pTrainerWidth) g_pTrainerWidth = cfg->Bind("TrainerWindowWidth", 460.0f, "Launcher");
    if (!g_pTrainerHeight) g_pTrainerHeight = cfg->Bind("TrainerWindowHeight", 340.0f, "Launcher");
}

void DrawLauncher(float scale) {
    LoadButtonTextureOnce();
    EnsureLauncherConfig();
    const bool hasImage = g_pButtonTexture && g_pButtonTexture->raster;
    const ImVec2 size = hasImage ? ImVec2(84.0f * scale, 84.0f * scale) : ImVec2(120.0f * scale, 58.0f * scale);
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const ImVec2 anchor((display.x - size.x) * 0.72f, (display.y - size.y) * 0.52f);
    const float offsetX = g_pLauncherOffsetX ? g_pLauncherOffsetX->GetFloat() : 0.0f;
    const float offsetY = g_pLauncherOffsetY ? g_pLauncherOffsetY->GetFloat() : 150.0f;
    ImGui::SetNextWindowPos(ImVec2(anchor.x + offsetX, anchor.y + offsetY), ImGuiCond_Always);
    ImGui::SetNextWindowSize(size, ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.5f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    if (ImGui::Begin("##Launcher", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove |
                         ImGuiWindowFlags_NoSavedSettings)) {
        const ImVec2 pMin = ImGui::GetCursorScreenPos();
        ImGui::InvisibleButton("##LauncherDrag", size);
        if (ImGui::IsItemActive() && ImGui::IsMouseDragging(0, 3.0f)) {
            const ImVec2 delta = ImGui::GetIO().MouseDelta;
            float x = (g_pLauncherOffsetX ? g_pLauncherOffsetX->GetFloat() : offsetX) + delta.x;
            float y = (g_pLauncherOffsetY ? g_pLauncherOffsetY->GetFloat() : offsetY) + delta.y;
            x = std::clamp(x, -anchor.x, display.x - size.x - anchor.x);
            y = std::clamp(y, -anchor.y, display.y - size.y - anchor.y);
            if (g_pLauncherOffsetX) g_pLauncherOffsetX->SetFloat(x);
            if (g_pLauncherOffsetY) g_pLauncherOffsetY->SetFloat(y);
            g_bLauncherDragMoved = true;
        }
        const ImVec2 pMax(pMin.x + size.x, pMin.y + size.y);
        if (hasImage) {
            const auto id = static_cast<ImTextureID>(reinterpret_cast<uintptr_t>(g_pButtonTexture->raster));
            ImGui::GetWindowDrawList()->AddImage(id, pMin, pMax);
        } else {
            ImGui::GetWindowDrawList()->AddText(ImVec2(pMin.x + 36.0f * scale, pMin.y + 18.0f * scale),
                                                IM_COL32(255, 255, 255, 255), "MENU");
        }
        if (ImGui::IsItemDeactivated()) {
            if (g_bLauncherDragMoved) {
                if (cfg) cfg->Save();
                g_bLauncherDragMoved = false;
            } else {
                g_bMenuOpen = !g_bMenuOpen;
            }
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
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
    EnsureLauncherConfig();
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const float minW = 320.0f * scale, minH = 240.0f * scale;
    const float maxW = std::max(minW, display.x - 20.0f * scale);
    const float maxH = std::max(minH, display.y - 20.0f * scale);
    if (!g_bTrainerSizeInitialized) {
        const float w = g_pTrainerWidth ? g_pTrainerWidth->GetFloat() : 460.0f;
        const float h = g_pTrainerHeight ? g_pTrainerHeight->GetFloat() : 340.0f;
        ImGui::SetNextWindowSize(ImVec2(std::clamp(w * scale, minW, maxW),
                                        std::clamp(h * scale, minH, maxH)), ImGuiCond_Always);
        g_bTrainerSizeInitialized = true;
    }
    ImGui::SetNextWindowPos(ImVec2(display.x * 0.5f, display.y * 0.45f),
                            ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(minW, minH), ImVec2(maxW, maxH));
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 24.0f * scale);
    ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, 32.0f * scale);
    if (ImGui::Begin("Simple Trainer###TrainerWindow", &g_bMenuOpen, ImGuiWindowFlags_NoCollapse)) {
        if (ImGui::Button("OPEN STROBO EYES EDITOR", ImVec2(-1, 44.0f * scale))) {
            Logic::OpenStroboEyesEditor();
            ShowTextBox("Strobo Eyes editor opened. Select texture and save profile.");
        }
        ImGui::Separator();
        if (ImGui::BeginTabBar("TrainerTabs")) {
            const struct { const char *label; void (*draw)(float); } tabs[] = {
                {"Time", DrawTimeTab}, {"Weather", DrawWeatherTab},
                {"Teleport", DrawTeleportTab}, {"Music", DrawMusicTab}};
            for (const auto &tab : tabs) {
                if (ImGui::BeginTabItem(tab.label)) {
                    tab.draw(scale);
                    ImGui::EndTabItem();
                }
            }
            ImGui::EndTabBar();
        }
        const ImVec2 current = ImGui::GetWindowSize();
        if (ImGui::IsMouseReleased(0) &&
            (std::fabs(current.x - g_LastTrainerSize.x) > 1.0f ||
             std::fabs(current.y - g_LastTrainerSize.y) > 1.0f)) {
            if (g_pTrainerWidth) g_pTrainerWidth->SetFloat(current.x / scale);
            if (g_pTrainerHeight) g_pTrainerHeight->SetFloat(current.y / scale);
            if (cfg) cfg->Save();
        }
        g_LastTrainerSize = current;
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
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

}

void Shutdown() {

    if (g_pButtonTexture)
        RwTextureDestroy(g_pButtonTexture);
    g_pButtonTexture = nullptr;
    g_bButtonLoadTried = false; // RenderWare may start again; reload the button then.
    g_pFont = nullptr;          // Freed with the ImGui context when the backend shuts down.
    g_bFontLoadTried = false;
}
} // namespace Gui
