#include <mod/amlmod.h>
#include <mod/logger.h>
#include <plugin-sdk/game_sa/Events.h>
#include <plugin-sdk/game_sa/entity/Camera.h>
#include <plugin-sdk/game_sa/base/Timer.h>
#include <plugin-sdk/game_sa/engine/World.h>
#include <plugin-sdk/game_sa/enum/SurfaceType.h>
#include <plugin-sdk/renderware/imgui/imgui_impl_renderware.h>
#include "include/physical_snow.h"
#include "src/snow_gui.h"
#include <algorithm>
#include <cmath>

namespace {
float g_worldSnowUpdateAccumulator = 0.0f;
unsigned int g_surfaceSampleIndex = 0;

// Only surfaces that can reasonably retain snow are accepted. In particular,
// water, vehicles, peds, glass and most small props are excluded.
bool CanHoldSnow(unsigned char surface) {
    switch (surface) {
    case SURFACE_TARMAC:
    case SURFACE_TARMAC_FUCKED:
    case SURFACE_TARMAC_REALLYFUCKED:
    case SURFACE_PAVEMENT:
    case SURFACE_PAVEMENT_FUCKED:
    case SURFACE_GRAVEL:
    case SURFACE_FUCKED_CONCRETE:
    case SURFACE_GRASS_SHORT_LUSH:
    case SURFACE_GRASS_MEDIUM_LUSH:
    case SURFACE_GRASS_LONG_LUSH:
    case SURFACE_GRASS_SHORT_DRY:
    case SURFACE_GRASS_MEDIUM_DRY:
    case SURFACE_GRASS_LONG_DRY:
    case SURFACE_GOLFGRASS_ROUGH:
    case SURFACE_GOLFGRASS_SMOOTH:
    case SURFACE_MEADOW:
    case SURFACE_WASTEGROUND:
    case SURFACE_WOODLANDGROUND:
    case SURFACE_MUD_WET:
    case SURFACE_MUD_DRY:
    case SURFACE_DIRT:
    case SURFACE_DIRTTRACK:
    case SURFACE_ROCK_DRY:
    case SURFACE_ROCK_WET:
    case SURFACE_P_SAND:
    case SURFACE_P_SAND_DENSE:
    case SURFACE_P_SAND_COMPACT:
    case SURFACE_P_GRASS_SHORT:
    case SURFACE_P_GRASS_MEADOW:
    case SURFACE_P_GRASS_DRY:
    case SURFACE_P_WOODLAND:
    case SURFACE_P_WOODDENSE:
    case SURFACE_P_ROADSIDE:
    case SURFACE_P_CONCRETE:
    case SURFACE_P_MOUNTAIN:
    case SURFACE_P_MARSH:
    case SURFACE_P_GRASSWEEDS:
    case SURFACE_P_GRASSDRYTALL:
    case SURFACE_P_GRASSLUSHTALL:
    case SURFACE_P_GRASSLOW:
    case SURFACE_P_DIRTROCKY:
    case SURFACE_P_DIRTWEEDS:
    case SURFACE_PARKGRASS:
        return true;
    default:
        return false;
    }
}

// Spread collision queries over several camera updates instead of issuing a
// dense ray grid in one frame. This keeps the per-frame workload predictable.
void SampleGroundSnow(const CVector& cameraPosition, float dt) {
    constexpr int kGridSide = 5;
    constexpr int kGridCount = kGridSide * kGridSide;
    constexpr int kSamplesPerUpdate = 8;
    constexpr float kSpacing = 2.5f;

    for (int i = 0; i < kSamplesPerUpdate; ++i) {
        const unsigned int index = g_surfaceSampleIndex++ % kGridCount;
        const int gx = static_cast<int>(index % kGridSide) - kGridSide / 2;
        const int gy = static_cast<int>(index / kGridSide) - kGridSide / 2;
        CVector start(cameraPosition.x + gx * kSpacing,
                      cameraPosition.y + gy * kSpacing,
                      cameraPosition.z + 35.0f);
        CColPoint hitPoint{};
        CEntity* hitEntity = nullptr;
        CStoredCollPoly storedPoly{};
        const bool hit = CWorld::ProcessVerticalLine(
            start, start.z - 120.0f, hitPoint, hitEntity,
            true, false, false, false, false, false, &storedPoly);
        if (!hit || !CanHoldSnow(hitPoint.GetSurfaceTypeA())) continue;

        const float normalZ = hitPoint.GetNormal().z;
        if (!std::isfinite(normalZ) || normalZ < 0.55f) continue;
        const float exposure = std::max(0.0f, std::min(1.0f, normalZ));
        PhysicalSnow_AccumulateSurface(hitPoint.GetPosition().x,
                                       hitPoint.GetPosition().y,
                                       dt, exposure);
    }
}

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
    if (SnowGui::IsSnowfallEnabled())
        SampleGroundSnow(*position, updateDt);
}
}

MYMOD(damz.physicalsnow, PhysicalSnow, 0.1, Damz)

ON_MOD_LOAD() {
    logger->SetTag("Physical Snow");
    logger->Info("Physical Snow AML plugin loading...");
    ImGui_ImplRenderWare_Init(SnowGui::Draw);
    Events::processCameraEvent += UpdateWorldSnow;
    Events::shutdownRwEvent += SnowGui::Shutdown;
    logger->Info("Physical Snow loaded; time-sliced ground collision sampler installed.");
}
