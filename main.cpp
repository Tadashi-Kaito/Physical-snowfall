#include <mod/amlmod.h>
#include <mod/logger.h>
#include <plugin-sdk/game_sa/Events.h>
#include <plugin-sdk/renderware/imgui/imgui_impl_renderware.h>
#include "src/snow_gui.h"

MYMOD(damz.physicalsnow, PhysicalSnow, 0.1, Damz)

ON_MOD_LOAD() {
    logger->SetTag("Physical Snow");
    logger->Info("Physical Snow AML plugin loading...");
    ImGui_ImplRenderWare_Init(SnowGui::Draw);
    Events::shutdownRwEvent += SnowGui::Shutdown;
    logger->Info("Physical Snow loaded; snow world rendering is not implemented yet.");
}
