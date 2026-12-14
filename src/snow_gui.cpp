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

    // Fixed-size particle pool: no per-frame heap allocations.
    struct Flake { float x, y, speed, radius, drift, phase; };
    constexpr int kMaxFlakes = 220;
    Flake g_flakes[kMaxFlakes]{};
    bool g_initialized = false;
    uint32_t g_rng = 0xD4A12B37u;

    float Random01() {
        g_rng = g_rng * 1664525u + 1013904223u;
        return static_cast<float>((g_rng >> 8) & 0x00FFFFFFu) / 16777215.0f;
    }

    void Initialize() {
        for (int i = 0; i < kMaxFlakes; ++i) {
            g_flakes[i] = { Random01(), Random01(), 0.12f + Random01() * 0.48f,
                            0.7f + Random01() * 1.5f, Random01() * 0.16f,
                            Random01() * 6.2831853f };
        }
        g_initialized = true;
    }

    void DrawSnowfall() {
        if (!g_enabled) return;
        ImGuiIO& io = ImGui::GetIO();
        const float width = io.DisplaySize.x;
        const float height = io.DisplaySize.y;
        if (width <= 1.0f || height <= 1.0f) return;
        if (!g_initialized) Initialize();

        const float intensity = std::max(0.0f, std::min(1.0f, PhysicalSnow_GetSnowfall()));
        const int active = static_cast<int>(intensity * kMaxFlakes);
        const float dt = std::max(0.0f, std::min(io.DeltaTime, 0.05f));
        ImDrawList* draw = ImGui::GetBackgroundDrawList();

        for (int i = 0; i < active; ++i) {
            Flake& f = g_flakes[i];
            f.y += f.speed * dt * (0.45f + intensity) ;
            f.x += (g_wind + std::sin(f.phase + f.y * 8.0f) * f.drift) * dt;
            if (f.y > 1.02f) { f.y = -0.02f; f.x = Random01(); }
            if (f.x < -0.02f) f.x = 1.02f;
            if (f.x > 1.02f) f.x = -0.02f;

            const float alpha = 0.48f + 0.42f * (f.radius / 2.2f);
            const ImU32 color = ImGui::GetColorU32(ImVec4(1.0f, 1.0f, 1.0f, alpha));
            draw->AddCircleFilled(ImVec2(f.x * width, f.y * height),
                                  f.radius, color, 6);
        }
    }
}

void Draw() {
    DrawSnowfall();

    // Keep a compact launcher on screen so the settings window can always
    // be reopened after pressing its title-bar close button.
    ImGui::SetNextWindowPos(ImVec2(18.0f, 82.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowBgAlpha(0.78f);
    // The launcher keeps its title bar so the player can drag it to a safe
    // screen position. Its position is managed by ImGui instead of being
    // forced every frame.
    if (ImGui::Begin("Snow Launcher (drag header)", nullptr,
                     ImGuiWindowFlags_AlwaysAutoResize |
                     ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoCollapse)) {
        if (ImGui::Button(g_menu_open ? "Hide settings" : "Open settings"))
            g_menu_open = !g_menu_open;
    }
    ImGui::End();

    if (g_menu_open) {
        if (ImGui::Begin("Physical Snow - Damz", &g_menu_open)) {
            ImGui::TextUnformatted("GTA SA Android 2.10 | ARM64");
            ImGui::Checkbox("Enable snowfall", &g_enabled);
            float amount = PhysicalSnow_GetSnowfall();
            if (ImGui::SliderFloat("Snowfall density", &amount, 0.0f, 1.0f, "%.2f"))
                PhysicalSnow_SetSnowfall(amount);
            ImGui::SliderFloat("Wind", &g_wind, -0.8f, 0.8f, "%.2f");
            ImGui::Text("Visible flakes: %d / %d",
                        static_cast<int>(PhysicalSnow_GetSnowfall() * kMaxFlakes), kMaxFlakes);
            ImGui::Separator();
            ImGui::TextWrapped("This build renders screen-space snowfall. World snow coverage, vehicle accumulation and tire tracks are not implemented yet.");
        }
        ImGui::End();
    }
}

void Shutdown() {
    g_initialized = false;
}
}
