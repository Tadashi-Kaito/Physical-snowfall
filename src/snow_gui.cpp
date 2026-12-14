#include "snow_gui.h"
#include "../include/physical_snow.h"
#include <plugin-sdk/renderware/imgui/imgui_impl_renderware.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace SnowGui {
namespace {
    bool g_enabled = true;
    bool g_menu_open = false;
    float g_wind = 0.12f;
    float g_flake_scale = 1.0f;
    bool g_launcher_dragged = false;
    ImVec2 g_icon_center(39.0f, 103.0f);
    bool g_have_icon_position = false;

    struct Flake { float x, y, speed, radius, drift, phase; };
    constexpr int kMaxFlakes = 300;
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

    void DrawSnowfall() {
        ImGuiIO& io = ImGui::GetIO();
        const float width = io.DisplaySize.x;
        const float height = io.DisplaySize.y;
        if (width <= 1.0f || height <= 1.0f) return;
        if (!g_initialized) Initialize();
        if (!g_enabled) return;

        const float dt = std::max(0.0f, std::min(io.DeltaTime, 0.05f));
        const float intensity = std::max(0.0f, std::min(2.0f, PhysicalSnow_GetSnowfall()));
        const int active = static_cast<int>((intensity / 2.0f) * kMaxFlakes);
        ImDrawList* draw = ImGui::GetBackgroundDrawList();

        for (int i = 0; i < active; ++i) {
            Flake& f = g_flakes[i];
            f.y += f.speed * dt * (0.65f + intensity * 0.45f);
            f.x += (g_wind + std::sin(f.phase + f.y * 8.0f) * f.drift) * dt;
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
        const ImVec2 menuPos(openRight ? g_icon_center.x + 25.0f
                                       : g_icon_center.x - 25.0f,
                             std::max(92.0f, std::min(io.DisplaySize.y - 92.0f,
                                                     g_icon_center.y)));
        ImGui::SetNextWindowPos(menuPos, ImGuiCond_Always,
                                ImVec2(openRight ? 0.0f : 1.0f, 0.5f));
        ImGui::SetNextWindowBgAlpha(0.94f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 9.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 10.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(7.0f, 7.0f));

        if (ImGui::Begin("Snowfall", &g_menu_open,
                         ImGuiWindowFlags_AlwaysAutoResize |
                         ImGuiWindowFlags_NoCollapse |
                         ImGuiWindowFlags_NoSavedSettings)) {
            ImGui::Checkbox("Snowfall", &g_enabled);
            float amount = PhysicalSnow_GetSnowfall();
            if (ImGui::SliderFloat("Density", &amount, 0.0f, 2.0f, "%.1f"))
                PhysicalSnow_SetSnowfall(amount);
            ImGui::SliderFloat("Flake size", &g_flake_scale, 0.5f, 2.0f, "%.1f");
            ImGui::SliderFloat("Wind", &g_wind, -0.8f, 0.8f, "%.1f");
            ImGui::TextDisabled("Damz");
        }
        ImGui::End();
        ImGui::PopStyleVar(4);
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
