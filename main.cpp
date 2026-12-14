#include <mod/amlmod.h>
#include <mod/logger.h>
#include <plugin-sdk/game_sa/Events.h>
#include <plugin-sdk/game_sa/entity/Camera.h>
#include <plugin-sdk/game_sa/base/Timer.h>
#include <plugin-sdk/renderware/imgui/imgui_impl_renderware.h>
#include "include/physical_snow.h"
#include "src/snow_gui.h"
#include <algorithm>
#include <cmath>

namespace {
float g_worldSnowUpdateAccumulator = 0.0f;

// Keep the spatial simulation bounded: update a small area around the active
// game camera four times per second instead of scanning the world every frame.
void UpdateWorldSnow(CCamera* camera) {
    if (!camera) return;

    const CVector* position = camera->GetGameCamPosition();
    if (!position) return;

    const float frameDt = CTimer::GetTimeStepInSeconds();
    if (!std::isfinite(frameDt) || frameDt <= 0.0f) return;

    g_worldSnowUpdateAccumulator += std::min(frameDt, 0.1f);
    if (g_worldSnowUpdateAccumulator < 0.25f) return;

    const float updateDt = std::min(g_worldSnowUpdateAccumulator, 0.25f);
    g_worldSnowUpdateAccumulator = 0.0f;

    PhysicalSnow_SetWeatherMultiplier(SnowGui::GetWorldSnowMultiplier());
    PhysicalSnow_UpdateWorldArea(
        position->x, position->y, 14.0f, updateDt, 1.0f,
        SnowGui::IsSnowfallEnabled(), false);
}
}

MYMOD(damz.physicalsnow, PhysicalSnow, 0.1, Damz)

ON_MOD_LOAD() {
    logger->SetTag("Physical Snow");
    logger->Info("Physical Snow AML plugin loading...");
    ImGui_ImplRenderWare_Init(SnowGui::Draw);
    Events::processCameraEvent += UpdateWorldSnow;
    Events::shutdownRwEvent += SnowGui::Shutdown;
    logger->Info("Physical Snow loaded; camera-area snow simulation hook installed.");
}
