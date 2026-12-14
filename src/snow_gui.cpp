#include "snow_gui.h"
#include "../include/physical_snow.h"
#include <plugin-sdk/renderware/imgui/imgui_impl_renderware.h>
#include <plugin-sdk/game_sa/other/Weather.h>
#include <plugin-sdk/game_sa/entity/Camera.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace SnowGui {
namespace {
    bool g_enabled = true;
    bool g_menu_open = false;
    float g_windX = 0.0f;
    float g_weatherBlend = 0.0f;
    float g_targetWeatherBlend = 0.0f;
    float g_weatherPoll = 0.0f;
    int g_weatherLabel = 0;
    float g_flake_scale = 1.0f;
    bool g_launcher_dragged = false;
    ImVec2 g_icon_center(39.0f, 103.0f);
    bool g_have_icon_position = false;

    struct Flake { float x, y, speed, radius, drift, phase; };
    constexpr int kMaxFlakes = 300;
    Flake g_flakes[kMaxFlakes]{};
    bool g_initialized = false;
    bool g_haveCameraHeading = false;
    float g_lastCameraHeading = 0.0f;
    float g_cameraShiftX = 0.0f;
    uint32_t g_rng = 0xD4A12B37u;

    float Random01() {
        g_rng = g_rng * 1664525u + 1013904223u;
        return static_cast<float>((g_rng >> 8) & 0x00FFFFFFu) / 16777215.0f;
    }

    void Initialize() {
        for (int i = 0; i < kMaxFlakes; ++i) {
            g_flakes[i] = { Random01(), Random01(), 0.25f + Random01() * 0.95f,
                            0.8f + Random01() * 2.4f, Random01() * 0.16f,
                            Random01() * 6.2831853f };
        }
        g_initialized = true;
    }

    enum WeatherLabel { WEATHER_LABEL_CLEAR = 0, WEATHER_LABEL_CLOUDY, WEATHER_LABEL_RAINY, WEATHER_LABEL_STORM, WEATHER_LABEL_FOGGY };

    bool IsSnowWeather(int type) {
        switch (type) {
            case WEATHER_CLOUDY_LA:
            case WEATHER_CLOUDY_SF:
            case WEATHER_CLOUDY_VEGAS:
            case WEATHER_CLOUDY_COUNTRYSIDE:
            case WEATHER_RAINY_SF:
            case WEATHER_RAINY_COUNTRYSIDE:
            case WEATHER_FOGGY_SF:
                return true;
            default:
                return false;
        }
    }

    void UpdateGameWeather(float dt) {
        g_weatherPoll += dt;
        if (g_weatherPoll >= 0.5f) {
            g_weatherPoll = 0.0f;

            const int oldType = CWeather::OldWeatherType;
            const int newType = CWeather::NewWeatherType;
            const bool oldAllowed = IsSnowWeather(oldType);
            const bool newAllowed = IsSnowWeather(newType);
            const float transition = std::max(0.0f, std::min(1.0f, CWeather::InterpolationValue));
            float weatherTarget = oldAllowed
                ? (newAllowed ? 1.0f : 1.0f - transition)
                : (newAllowed ? transition : 0.0f);

            const float rain = std::max(0.0f, std::min(1.0f, CWeather::Rain));
            const bool lightning = CWeather::LightningBurst || CWeather::LightningFlash;
            const bool storm = rain > 0.35f || lightning;
            if (storm) weatherTarget = std::max(weatherTarget, std::max(rain, lightning ? 0.8f : 0.0f));

            if (newType == WEATHER_FOGGY_SF || oldType == WEATHER_FOGGY_SF)
                g_weatherLabel = WEATHER_LABEL_FOGGY;
            else if (storm)
                g_weatherLabel = WEATHER_LABEL_STORM;
            else if (newType == WEATHER_RAINY_SF || newType == WEATHER_RAINY_COUNTRYSIDE)
                g_weatherLabel = WEATHER_LABEL_RAINY;
            else if (IsSnowWeather(newType) || IsSnowWeather(oldType))
                g_weatherLabel = WEATHER_LABEL_CLOUDY;
            else
                g_weatherLabel = WEATHER_LABEL_CLEAR;

            const CVector& windDir = CWeather::WindDir;
            const float windStrength = std::max(0.0f, std::min(1.0f, CWeather::Wind));
            const float windX = std::max(-1.0f, std::min(1.0f, windDir.x));
            g_windX = windX * windStrength * 0.95f;
            g_targetWeatherBlend = weatherTarget;
        }

        const float blendRate = (g_targetWeatherBlend > g_weatherBlend) ? 0.32f : 0.20f;
        const float blendStep = std::max(0.0f, std::min(1.0f, dt * blendRate));
        g_weatherBlend += (g_targetWeatherBlend - g_weatherBlend) * blendStep;
    }

    const char* GetWeatherLabel() {
        switch (g_weatherLabel) {
            case WEATHER_LABEL_CLOUDY: return "CLOUDY";
            case WEATHER_LABEL_RAINY: return "RAIN";
            case WEATHER_LABEL_STORM: return "THUNDERSTORM";
            case WEATHER_LABEL_FOGGY: return "FOGGY";
            default: return "CLEAR";
        }
    }

    const char* GetWindLabel() {
        if (g_windX > 0.035f) return "PUSHING RIGHT";
        if (g_windX < -0.035f) return "PUSHING LEFT";
        return "CALM";
    }

    float WrapAngle(float angle) {
        constexpr float pi = 3.14159265358979323846f;
        while (angle > pi) angle -= 2.0f * pi;
        while (angle < -pi) angle += 2.0f * pi;
        return angle;
    }

    void UpdateCameraParallax(float dt) {
        // Read the game's already-maintained camera heading; no RenderWare camera
        // allocation or hook is needed. The first sample only initializes state.
        const float frontX = TheCamera.m_fCamFrontXNorm;
        const float frontY = TheCamera.m_fCamFrontYNorm;
        if (!std::isfinite(frontX) || !std::isfinite(frontY) ||
            (std::fabs(frontX) + std::fabs(frontY)) < 0.001f) return;

        const float heading = std::atan2(frontX, frontY);
        if (!g_haveCameraHeading) {
            g_lastCameraHeading = heading;
            g_haveCameraHeading = true;
            return;
        }

        const float delta = WrapAngle(heading - g_lastCameraHeading);
        g_lastCameraHeading = heading;

        // A slow, bounded screen-space parallax makes flakes respond to camera
        // rotation without snapping or emptying the visible snow field.
        const float targetShift = std::max(-0.18f, std::min(0.18f, -delta * 0.42f));
        g_cameraShiftX += (targetShift - g_cameraShiftX) *
                          std::max(0.0f, std::min(1.0f, dt * 8.0f));
    }

    void DrawSnowfall() {
        ImGuiIO& io = ImGui::GetIO();
        const float width = io.DisplaySize.x;
        const float height = io.DisplaySize.y;
        if (width <= 1.0f || height <= 1.0f) return;
        if (!g_initialized) Initialize();

        const float dt = std::max(0.0f, std::min(io.DeltaTime, 0.05f));
        UpdateGameWeather(dt);
        if (!g_enabled || g_weatherBlend <= 0.005f) return;

        const float intensity = std::max(0.0f, std::min(2.0f, PhysicalSnow_GetSnowfall()));
        const int active = static_cast<int>((intensity / 2.0f) * g_weatherBlend * kMaxFlakes);
        ImDrawList* draw = ImGui::GetBackgroundDrawList();

        for (int i = 0; i < active; ++i) {
            Flake& f = g_flakes[i];
            f.y += f.speed * dt * (0.65f + intensity * 0.45f);
            f.x += (g_windX + std::sin(f.phase + f.y * 8.0f) * f.drift) * dt;\n            f.x += g_cameraShiftX * dt * 2.2f;
            if (f.y > 1.02f) { f.y = -0.02f; f.x = Random01(); }
            if (f.x < -0.02f) f.x = 1.02f;
            if (f.x > 1.02f) f.x = -0.02f;

            const float alpha = 0.48f + 0.42f * (f.radius / 2.2f);
            const ImU32 color = ImGui::GetColorU32(ImVec4(1.0f, 1.0f, 1.0f, alpha));
            draw->AddCircleFilled(ImVec2(f.x * width, f.y * height),
                                  f.radius * g_flake_scale, color, 6);
        }
    }

    void DrawSnowIcon() {
        ImGui::SetNextWindowPos(ImVec2(18.0f, 82.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowBgAlpha(0.0f);
        if (ImGui::Begin("##SnowLauncher", nullptr,
                         ImGuiWindowFlags_AlwaysAutoResize |
                         ImGuiWindowFlags_NoTitleBar |
                         ImGuiWindowFlags_NoBackground |
                         ImGuiWindowFlags_NoResize |
                         ImGuiWindowFlags_NoCollapse |
                         ImGuiWindowFlags_NoScrollbar |
                         ImGuiWindowFlags_NoSavedSettings)) {
            ImGui::InvisibleButton("##snow_drag_toggle", ImVec2(42.0f, 42.0f));
            const bool active = ImGui::IsItemActive();
            if (ImGui::IsItemActivated()) g_launcher_dragged = false;
            if (active && ImGui::IsMouseDragging(0, 3.0f)) {
                const ImVec2 windowPos = ImGui::GetWindowPos();
                const ImVec2 delta = ImGui::GetIO().MouseDelta;
                ImGui::SetWindowPos(ImVec2(windowPos.x + delta.x, windowPos.y + delta.y));
                g_launcher_dragged = true;
            }
            if (ImGui::IsItemDeactivated()) {
                if (!g_launcher_dragged) g_menu_open = !g_menu_open;
                g_launcher_dragged = false;
            }

            const ImVec2 p = ImGui::GetItemRectMin();
            const ImVec2 q = ImGui::GetItemRectMax();
            const ImVec2 c((p.x + q.x) * 0.5f, (p.y + q.y) * 0.5f);
            g_icon_center = c;
            g_have_icon_position = true;

            ImDrawList* icon = ImGui::GetWindowDrawList();
            icon->AddCircleFilled(c, 19.0f, IM_COL32(20, 31, 45, 92), 32);
            icon->AddCircle(c, 19.0f, IM_COL32(205, 230, 245, 105), 32, 1.0f);

            const ImU32 snow = IM_COL32(235, 248, 255, 235);
            for (int i = 0; i < 6; ++i) {
                const float a = 1.04719755f * i;
                const float dx = std::cos(a), dy = std::sin(a);
                icon->AddLine(c, ImVec2(c.x + dx * 11.0f, c.y + dy * 11.0f), snow, 1.8f);
                const float bx = c.x + dx * 7.0f, by = c.y + dy * 7.0f;
                for (int side = -1; side <= 1; side += 2) {
                    const float ba = a + side * 0.72f;
                    icon->AddLine(ImVec2(bx, by),
                                  ImVec2(bx - std::cos(ba) * 4.0f,
                                         by - std::sin(ba) * 4.0f), snow, 1.6f);
                }
            }
            icon->AddCircleFilled(c, 1.5f, snow, 8);
        }
        ImGui::End();
    }

    void DrawSettingsMenu() {
        if (!g_menu_open || !g_have_icon_position) return;

        ImGuiIO& io = ImGui::GetIO();
        const bool openRight = g_icon_center.x < io.DisplaySize.x * 0.58f;
        const float safeY = std::max(104.0f, std::min(io.DisplaySize.y - 104.0f,
                                                       g_icon_center.y));
        const ImVec2 menuPos(openRight ? g_icon_center.x + 25.0f
                                       : g_icon_center.x - 25.0f,
                             safeY);
        ImGui::SetNextWindowPos(menuPos, ImGuiCond_Always,
                                ImVec2(openRight ? 0.0f : 1.0f, 0.5f));
        ImGui::SetNextWindowBgAlpha(0.97f);

        ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(13, 21, 33, 246));
        ImGui::PushStyleColor(ImGuiCol_Border, IM_COL32(110, 169, 205, 72));
        ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(35, 49, 65, 220));
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, IM_COL32(48, 72, 91, 235));
        ImGui::PushStyleColor(ImGuiCol_FrameBgActive, IM_COL32(54, 91, 116, 245));
        ImGui::PushStyleColor(ImGuiCol_SliderGrab, IM_COL32(105, 203, 238, 255));
        ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, IM_COL32(166, 229, 250, 255));
        ImGui::PushStyleColor(ImGuiCol_CheckMark, IM_COL32(120, 218, 247, 255));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 13.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 7.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_GrabRounding, 7.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 13.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f, 9.0f));

        if (ImGui::Begin("##DamzSnowfallPanel", &g_menu_open,
                         ImGuiWindowFlags_AlwaysAutoResize |
                         ImGuiWindowFlags_NoTitleBar |
                         ImGuiWindowFlags_NoCollapse |
                         ImGuiWindowFlags_NoSavedSettings)) {
            ImGui::TextColored(ImVec4(0.48f, 0.82f, 0.96f, 1.0f), "SNOWFALL");
            ImGui::SameLine();
            ImGui::TextDisabled(" / DAMZ");
            ImGui::Separator();
            ImGui::Spacing();

            ImGui::TextUnformatted("Snow effect");
            ImGui::SameLine();
            ImGui::Checkbox("##snow_enabled", &g_enabled);

            float amount = PhysicalSnow_GetSnowfall();
            ImGui::TextDisabled("DENSITY");
            if (ImGui::SliderFloat("##snow_density", &amount, 0.0f, 2.0f, "%.1f"))
                PhysicalSnow_SetSnowfall(amount);

            ImGui::TextDisabled("FLAKE SIZE");
            ImGui::SliderFloat("##snow_size", &g_flake_scale, 0.5f, 2.0f, "%.1f");

            ImGui::TextDisabled("LIVE WEATHER");
            ImGui::Text("%s", GetWeatherLabel());
            ImGui::TextDisabled("AUTOMATIC WIND");
            ImGui::Text("%s", GetWindLabel());

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::TextDisabled("LIGHTWEIGHT WEATHER EFFECT");
        }
        ImGui::End();
        ImGui::PopStyleVar(6);
        ImGui::PopStyleColor(8);
    }
}

void Draw() {
    DrawSnowfall();
    DrawSnowIcon();
    DrawSettingsMenu();
}

void Shutdown() {
    g_initialized = false;
    g_have_icon_position = false;
}
}
