#include <mod/amlmod.h>
#include <mod/logger.h>
#include <plugin-sdk/game_sa/Events.h>
#include <plugin-sdk/renderware/imgui/imgui_impl_renderware.h>
#include "src/snow_gui.h"

MYMOD(damz.physicalsnow, PhysicalSnow, 0.1, Damz)

void ShutdownPhysicalSnow() {
    SnowGui::Shutdown();
}

ON_MOD_LOAD() {
    logger->SetTag("Physical Snow");
    logger->Info("Physical Snowfall AML plugin loading...");
    ImGui_ImplRenderWare_Init(SnowGui::Draw);
    Events::shutdownRwEvent += ShutdownPhysicalSnow;
    logger->Info("Physical Snowfall loaded; screen-space snowfall controls installed.");
}
