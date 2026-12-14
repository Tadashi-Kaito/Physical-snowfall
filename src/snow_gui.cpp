#include "snow_gui.h"
#include "../include/physical_snow.h"
#include <plugin-sdk/renderware/imgui/imgui_impl_renderware.h>

namespace SnowGui {
namespace { bool g_open = true; }

void Draw() {
    if (ImGui::Begin("Physical Snow - Damz", &g_open)) {
        ImGui::TextUnformatted("GTA SA Android 2.10 | ARM64");
        float amount = PhysicalSnow_GetSnowfall();
        if (ImGui::SliderFloat("Snowfall amount", &amount, 0.0f, 1.0f, "%.2f"))
            PhysicalSnow_SetSnowfall(amount);
        ImGui::TextUnformatted("Snow accumulation, surface coverage and tire tracks are not connected yet.");
    }
    ImGui::End();
}
void Shutdown() {}
}
