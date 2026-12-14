#include "snow_gui.h"
#include "../include/physical_snow.h"
#include <plugin-sdk/renderware/imgui/imgui_impl_renderware.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace SnowGui {
namespace {
    bool g_enabled = true;
    bool g_menu_open = true;
    float g_wind = 0.12f;
    float g_flake_scale = 1.0f;
    bool g_random_storms = true;
    float g_storm_frequency = 1.0f; // 0.5 = rare, 1 = normal, 2 = frequent
    float g_storm_strength = 1.0f;
    enum class StormPhase { Calm, Warning, Active, Fading };
    StormPhase g_storm_phase = StormPhase::Calm;
    float g_storm_timer = 240.0f;
    float g_storm_duration = 90.0f;
    float g_storm_peak = 1.7f;
    float g_storm_wind = 0.0f;
    float g_storm_blend = 0.0f;
    bool g_launcher_dragged = false;

    // Fixed-size particle pool: no per-frame heap allocations.
    struct Flake { float x, y, speed, radius, drift, phase; };
    constexpr int kMaxFlakes = 900;
    Flake g_flakes[kMaxFlakes]{};
    bool g_initialized = false;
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

    void UpdateStorm(float dt) {
        if (!g_random_storms) {
            g_storm_phase = StormPhase::Calm;
            g_storm_blend = 0.0f;
            g_storm_wind = 0.0f;
            return;
        }
        g_storm_timer -= dt;
        switch (g_storm_phase) {
        case StormPhase::Calm:
            if (g_storm_timer <= 0.0f) {
                g_storm_phase = StormPhase::Warning;
                g_storm_timer = 18.0f + Random01() * 22.0f;
                g_storm_peak = (1.35f + Random01() * 0.65f) * g_storm_strength;
                g_storm_duration = 55.0f + Random01() * 105.0f;
                g_storm_wind = (Random01() < 0.5f ? -1.0f : 1.0f) *
                               (0.18f + Random01() * 0.32f);
            }
            break;
        case StormPhase::Warning:
            g_storm_blend = std::min(0.22f, g_storm_blend + dt * 0.012f);
            if (g_storm_timer <= 0.0f) {
                g_storm_phase = StormPhase::Active;
                g_storm_timer = g_storm_duration;
            }
            break;
        case StormPhase::Active:
            g_storm_blend = std::min(1.0f, g_storm_blend + dt * 0.10f);
            if (g_storm_timer <= 0.0f) {
                g_storm_phase = StormPhase::Fading;
                g_storm_timer = 25.0f + Random01() * 25.0f;
            }
            break;
        case StormPhase::Fading:
            g_storm_blend = std::max(0.0f, g_storm_blend - dt * 0.035f);
            if (g_storm_timer <= 0.0f) {
                g_storm_phase = StormPhase::Calm;
                g_storm_timer = (150.0f + Random01() * 270.0f) /
                                std::max(0.5f, std::min(2.0f, g_storm_frequency));
                g_storm_wind = 0.0f;
            }
            break;
        }
    }

    void DrawSnowfall() {
        ImGuiIO& io = ImGui::GetIO();
        const float width = io.DisplaySize.x;
        const float height = io.DisplaySize.y;
        if (width <= 1.0f || height <= 1.0f) return;
        if (!g_initialized) Initialize();

        const float dt = std::max(0.0f, std::min(io.DeltaTime, 0.05f));
        UpdateStorm(dt);
        if (!g_enabled) return;
        const float base = PhysicalSnow_GetSnowfall();
        const float stormBoost = g_storm_phase == StormPhase::Active
            ? (g_storm_peak - 1.0f) * g_storm_blend
            : (g_storm_phase == StormPhase::Fading ? 0.55f * g_storm_blend : 0.0f);
        const float intensity = std::max(0.0f, std::min(2.0f, base * (1.0f + stormBoost)));
        const int active = static_cast<int>(std::max(0.0f, std::min(1.0f, intensity / 2.0f)) * kMaxFlakes);
        ImDrawList* draw = ImGui::GetBackgroundDrawList();

        for (int i = 0; i < active; ++i) {
            Flake& f = g_flakes[i];
            f.y += f.speed * dt * (0.65f + std::min(intensity, 2.0f) * 0.45f);
            f.x += (g_wind + g_storm_wind * g_storm_blend + std::sin(f.phase + f.y * 8.0f) * f.drift) * dt;
            if (f.y > 1.02f) { f.y = -0.02f; f.x = Random01(); }
            if (f.x < -0.02f) f.x = 1.02f;
            if (f.x > 1.02f) f.x = -0.02f;

            const float alpha = 0.48f + 0.42f * (f.radius / 2.2f);
            const ImU32 color = ImGui::GetColorU32(ImVec4(1.0f, 1.0f, 1.0f, alpha));
            draw->AddCircleFilled(ImVec2(f.x * width, f.y * height),
                                  f.radius * g_flake_scale, color, 6);
        }
    }
}

bool IsSnowfallEnabled() { return g_enabled; }
float GetWorldSnowMultiplier() {
    const float stormBoost = g_storm_phase == StormPhase::Active
        ? (g_storm_peak - 1.0f) * g_storm_blend
        : (g_storm_phase == StormPhase::Fading ? 0.55f * g_storm_blend : 0.0f);
    return std::max(0.0f, std::min(2.5f, 1.0f + stormBoost));
}

void Draw() {
    DrawSnowfall();

    // Floating glass-style launcher: frameless, translucent and draggable.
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
        const ImVec2 buttonSize(42.0f, 42.0f);
        ImGui::InvisibleButton("##snow_drag_toggle", buttonSize);
        const bool active = ImGui::IsItemActive();
        if (ImGui::IsItemActivated())
            g_launcher_dragged = false;
        if (active && ImGui::IsMouseDragging(0, 3.0f)) {
            const ImVec2 windowPos = ImGui::GetWindowPos();
            const ImVec2 mouseDelta = ImGui::GetIO().MouseDelta;
            ImGui::SetWindowPos(ImVec2(windowPos.x + mouseDelta.x,
                                       windowPos.y + mouseDelta.y));
            g_launcher_dragged = true;
        }
        if (ImGui::IsItemDeactivated()) {
            if (!g_launcher_dragged)
                g_menu_open = !g_menu_open;
            g_launcher_dragged = false;
        }

        const ImVec2 p = ImGui::GetItemRectMin();
        const ImVec2 q = ImGui::GetItemRectMax();
        const ImVec2 c((p.x + q.x) * 0.5f, (p.y + q.y) * 0.5f);
        ImDrawList* icon = ImGui::GetWindowDrawList();
        const ImU32 glass = IM_COL32(20, 31, 45, 92);
        const ImU32 rim = IM_COL32(205, 230, 245, 105);
        icon->AddCircleFilled(c, 19.0f, glass, 32);
        icon->AddCircle(c, 19.0f, rim, 32, 1.0f);

        // Draw a crisp ❄-shaped snowflake with vector strokes.
        // This avoids Unicode font-glyph issues that rendered as "??" on Android.
        const ImU32 snow = IM_COL32(235, 248, 255, 235);
        const float arm = 11.0f;
        const float branch = 4.0f;
        for (int i = 0; i < 6; ++i) {
            const float a = 1.04719755f * i;
            const float dx = std::cos(a);
            const float dy = std::sin(a);
            const ImVec2 tip(c.x + dx * arm, c.y + dy * arm);
            icon->AddLine(c, tip, snow, 1.8f);
            const float bx = c.x + dx * 7.0f;
            const float by = c.y + dy * 7.0f;
            for (int side = -1; side <= 1; side += 2) {
                const float ba = a + side * 0.72f;
                icon->AddLine(ImVec2(bx, by),
                              ImVec2(bx - std::cos(ba) * branch,
                                     by - std::sin(ba) * branch),
                              snow, 1.6f);
            }
        }
        icon->AddCircleFilled(c, 1.5f, snow, 8);
    }
    ImGui::End();

    if (g_menu_open) {
        if (ImGui::Begin("Physical Snow - Damz", &g_menu_open)) {
            ImGui::TextUnformatted("GTA SA Android 2.10 | ARM64");
            ImGui::Checkbox("Enable snowfall", &g_enabled);
            float amount = PhysicalSnow_GetSnowfall();
            if (ImGui::SliderFloat("Snowfall density", &amount, 0.0f, 2.0f, "%.2f"))
                PhysicalSnow_SetSnowfall(amount);
            ImGui::SliderFloat("Flake size", &g_flake_scale, 0.5f, 2.5f, "%.2f");
            ImGui::SliderFloat("Wind", &g_wind, -0.8f, 0.8f, "%.2f");
            ImGui::Separator();
            ImGui::TextUnformatted("Dynamic weather");
            ImGui::Checkbox("Random snowstorms", &g_random_storms);
            ImGui::SliderFloat("Storm frequency", &g_storm_frequency, 0.5f, 2.0f, "%.1fx");
            ImGui::SliderFloat("Storm strength", &g_storm_strength, 0.6f, 1.4f, "%.1fx");
            const char* stormLabel = "Calm";
            if (g_storm_phase == StormPhase::Warning) stormLabel = "Wind picking up";
            else if (g_storm_phase == StormPhase::Active) stormLabel = "SNOWSTORM";
            else if (g_storm_phase == StormPhase::Fading) stormLabel = "Storm fading";
            ImGui::Text("Weather: %s", stormLabel);
            ImGui::Text("Visible flakes: %d / %d",
                        static_cast<int>(std::max(0.0f, std::min(1.0f, PhysicalSnow_GetSnowfall() / 2.0f)) * kMaxFlakes), kMaxFlakes);
            ImGui::Separator();
            ImGui::TextWrapped("Random storms change snowfall density and wind. World snow coverage, vehicle accumulation and tire tracks are not implemented yet.");
        }
        ImGui::End();
    }
}

void Shutdown() {
    g_initialized = false;
}
}
