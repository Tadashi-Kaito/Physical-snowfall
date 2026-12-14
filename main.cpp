#include <mod/amlmod.h>
#include <mod/logger.h>
#include <plugin-sdk/game_sa/Events.h>
#include <plugin-sdk/game_sa/entity/Camera.h>
#include <plugin-sdk/game_sa/base/Timer.h>
#include <plugin-sdk/game_sa/engine/World.h>
#include <plugin-sdk/game_sa/enum/SurfaceType.h>
#include <plugin-sdk/renderware/imgui/imgui_impl_renderware.h>
#include <plugin-sdk/renderware/RwRender.h>
#include <plugin-sdk/gta_base/DrawVertices.h>
#include "include/physical_snow.h"
#include "src/snow_gui.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace {
float g_worldSnowUpdateAccumulator = 0.0f;
unsigned int g_surfaceSampleIndex = 0;

struct SnowSurfacePatch {
    CVector vertices[3]{};
    CVector center{};
    CVector normal{};
    unsigned char surface = 0;
    bool valid = false;
};
constexpr unsigned int kMaxSurfacePatches = 768;
RwIm3DVertex g_snowVertices[kMaxSurfacePatches * 3]{};
SnowSurfacePatch g_surfacePatches[kMaxSurfacePatches]{};
unsigned int g_nextSurfacePatch = 0;

void RememberSurfacePatch(const CStoredCollPoly& poly, const CVector& center,
                          const CVector& normal, unsigned char surface) {
    if (!poly.m_bIsActual) return;
    for (unsigned int i = 0; i < kMaxSurfacePatches; ++i) {
        SnowSurfacePatch& patch = g_surfacePatches[i];
        if (!patch.valid || patch.surface != surface) continue;
        const float dx = patch.center.x - center.x;
        const float dy = patch.center.y - center.y;
        const float dz = patch.center.z - center.z;
        if (dx * dx + dy * dy + dz * dz < 0.04f) {
            for (int v = 0; v < 3; ++v) patch.vertices[v] = poly.m_aMeshVertices[v];
            patch.center = center;
            patch.normal = normal;
            return;
        }
    }
    SnowSurfacePatch& patch = g_surfacePatches[g_nextSurfacePatch++ % kMaxSurfacePatches];
    for (int v = 0; v < 3; ++v) patch.vertices[v] = poly.m_aMeshVertices[v];
    patch.center = center;
    patch.normal = normal;
    patch.surface = surface;
    patch.valid = true;
}

void RememberSurfacePointPatch(const CVector& center, const CVector& inputNormal,
                                 unsigned char surface) {
    CVector normal = inputNormal;
    const float normalLength = std::sqrt(normal.x * normal.x + normal.y * normal.y +
                                         normal.z * normal.z);
    if (!std::isfinite(normalLength) || normalLength < 0.001f) return;
    normal.x /= normalLength; normal.y /= normalLength; normal.z /= normalLength;

    CVector tangent{};
    if (std::fabs(normal.z) < 0.8f) {
        tangent.x = -normal.y; tangent.y = normal.x; tangent.z = 0.0f;
    } else {
        tangent.x = 1.0f; tangent.y = 0.0f; tangent.z = 0.0f;
    }
    const float tangentLength = std::sqrt(tangent.x * tangent.x + tangent.y * tangent.y +
                                          tangent.z * tangent.z);
    if (tangentLength < 0.001f) return;
    tangent.x /= tangentLength; tangent.y /= tangentLength; tangent.z /= tangentLength;
    CVector bitangent(
        normal.y * tangent.z - normal.z * tangent.y,
        normal.z * tangent.x - normal.x * tangent.z,
        normal.x * tangent.y - normal.y * tangent.x);

    for (unsigned int i = 0; i < kMaxSurfacePatches; ++i) {
        SnowSurfacePatch& patch = g_surfacePatches[i];
        if (!patch.valid || patch.surface != surface) continue;
        const float dx = patch.center.x - center.x;
        const float dy = patch.center.y - center.y;
        const float dz = patch.center.z - center.z;
        if (dx * dx + dy * dy + dz * dz < 0.36f) {
            patch.center = center;
            patch.normal = normal;
            patch.vertices[0] = CVector(center.x + tangent.x * 0.9f,
                                        center.y + tangent.y * 0.9f,
                                        center.z + tangent.z * 0.9f);
            patch.vertices[1] = CVector(center.x - tangent.x * 0.9f + bitangent.x * 1.2f,
                                        center.y - tangent.y * 0.9f + bitangent.y * 1.2f,
                                        center.z - tangent.z * 0.9f + bitangent.z * 1.2f);
            patch.vertices[2] = CVector(center.x - tangent.x * 0.9f - bitangent.x * 1.2f,
                                        center.y - tangent.y * 0.9f - bitangent.y * 1.2f,
                                        center.z - tangent.z * 0.9f - bitangent.z * 1.2f);
            return;
        }
    }
    SnowSurfacePatch& patch = g_surfacePatches[g_nextSurfacePatch++ % kMaxSurfacePatches];
    patch.center = center;
    patch.normal = normal;
    patch.surface = surface;
    patch.vertices[0] = CVector(center.x + tangent.x * 0.9f,
                                center.y + tangent.y * 0.9f,
                                center.z + tangent.z * 0.9f);
    patch.vertices[1] = CVector(center.x - tangent.x * 0.9f + bitangent.x * 1.2f,
                                center.y - tangent.y * 0.9f + bitangent.y * 1.2f,
                                center.z - tangent.z * 0.9f + bitangent.z * 1.2f);
    patch.vertices[2] = CVector(center.x - tangent.x * 0.9f - bitangent.x * 1.2f,
                                center.y - tangent.y * 0.9f - bitangent.y * 1.2f,
                                center.z - tangent.z * 0.9f - bitangent.z * 1.2f);
    patch.valid = true;
}

void DrawSnowSurfacePatches() {
    RwIm3DVertex* vertices = g_snowVertices;
    unsigned int count = 0;
    const CVector& camera = TheCamera.GetPosition();
    for (unsigned int i = 0; i < kMaxSurfacePatches; ++i) {
        const SnowSurfacePatch& patch = g_surfacePatches[i];
        if (!patch.valid) continue;
        const float dx = patch.center.x - camera.x;
        const float dy = patch.center.y - camera.y;
        const float dz = patch.center.z - camera.z;
        if (dx * dx + dy * dy + dz * dz > 55.0f * 55.0f) continue;
        const float depth = PhysicalSnow_GetSurfaceSnowDepth(patch.center.x, patch.center.y, patch.center.z);
        if (depth < 0.002f) continue;
        const unsigned char alpha = static_cast<unsigned char>(
            std::max(35.0f, std::min(225.0f, 35.0f + depth * 190.0f)));
        for (int v = 0; v < 3; ++v) {
            RwIm3DVertex& out = vertices[count++];
            const CVector& p = patch.vertices[v];
            out.x = p.x + patch.normal.x * 0.012f;
            out.y = p.y + patch.normal.y * 0.012f;
            out.z = p.z + patch.normal.z * 0.012f;
            out.normal.x = patch.normal.x;
            out.normal.y = patch.normal.y;
            out.normal.z = patch.normal.z;
            out.r = 238; out.g = 246; out.b = 255; out.a = alpha;
            out.u = 0.0f; out.v = 0.0f;
        }
    }
    if (count == 0) return;

    RwRaster* oldTexture = nullptr;
    RwBool oldZTest = 1, oldZWrite = 1, oldVertexAlpha = 0;
    RwBlendFunction oldSrc = rwBLENDSRCALPHA, oldDst = rwBLENDINVSRCALPHA;
    RwCullMode oldCull = rwCULLMODECULLBACK;
    RwRenderStateGet(rwRENDERSTATETEXTURERASTER, &oldTexture);
    RwRenderStateGet(rwRENDERSTATEZTESTENABLE, &oldZTest);
    RwRenderStateGet(rwRENDERSTATEZWRITEENABLE, &oldZWrite);
    RwRenderStateGet(rwRENDERSTATEVERTEXALPHAENABLE, &oldVertexAlpha);
    RwRenderStateGet(rwRENDERSTATESRCBLEND, &oldSrc);
    RwRenderStateGet(rwRENDERSTATEDESTBLEND, &oldDst);
    RwRenderStateGet(rwRENDERSTATECULLMODE, &oldCull);

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, nullptr);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void*)(intptr_t)1);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void*)(intptr_t)0);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void*)(intptr_t)1);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void*)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void*)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void*)rwCULLMODECULLNONE);

    if (RwIm3DTransform(vertices, count, nullptr, rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA)) {
        RwIm3DRenderPrimitive(rwPRIMTYPETRILIST);
        RwIm3DEnd();
    }

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, oldTexture);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void*)(intptr_t)oldZTest);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void*)(intptr_t)oldZWrite);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void*)(intptr_t)oldVertexAlpha);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void*)(intptr_t)oldSrc);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void*)(intptr_t)oldDst);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void*)(intptr_t)oldCull);
}


// Only surfaces that can reasonably retain snow are accepted. Object collision is
// enabled for static world props such as trees; vehicles and peds remain excluded.
bool CanHoldSnow(unsigned char surface) {
    switch (surface) {
    case SURFACE_TARMAC:
    case SURFACE_TARMAC_FUCKED:
    case SURFACE_TARMAC_REALLYFUCKED:
    case SURFACE_PAVEMENT:
    case SURFACE_PAVEMENT_FUCKED:
    case SURFACE_PAINTED_GROUND:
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
    case SURFACE_VEGETATION:
    case SURFACE_FLOWERBED:
    case SURFACE_HEDGE:
    case SURFACE_MUD_WET:
    case SURFACE_MUD_DRY:
    case SURFACE_DIRT:
    case SURFACE_DIRTTRACK:
    case SURFACE_ROCK_DRY:
    case SURFACE_ROCK_WET:
    case SURFACE_CONCRETE_BEACH:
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
    case SURFACE_WOOD_SOLID:
    case SURFACE_WOOD_THIN:
    case SURFACE_WOOD_BENCH:
    case SURFACE_FLOORBOARD:
    case SURFACE_STAIRSWOOD:
    case SURFACE_THICK_METAL_PLATE:
    case SURFACE_CONTAINER:
    case SURFACE_FLOORMETAL:
    case SURFACE_FLOORCONCRETE:
    case SURFACE_THIN_METAL_SHEET:
    case SURFACE_P_BUSHY:
    case SURFACE_P_BUSHYMIX:
    case SURFACE_P_BUSHYDRY:
    case SURFACE_P_BUSHYMID:
    case SURFACE_P_FORESTSTUMPS:
    case SURFACE_P_FORESTSTICKS:
    case SURFACE_P_FORRESTLEAVES:
    case SURFACE_P_FORRESTDRY:
        return true;
    default:
        return false;
    }
}

// Spread collision queries over several camera updates instead of issuing a
// dense ray grid in one frame. Objects are sampled for tree/prop surfaces.
void SampleGroundSnow(const CVector& cameraPosition, float dt) {
    constexpr int kGridSide = 7;
    constexpr int kGridCount = kGridSide * kGridSide;
    constexpr int kSamplesPerUpdate = 12;
    constexpr float kSpacing = 2.5f;

    for (int i = 0; i < kSamplesPerUpdate; ++i) {
        const unsigned int index = g_surfaceSampleIndex++ % kGridCount;
        const int gx = static_cast<int>(index % kGridSide) - kGridSide / 2;
        const int gy = static_cast<int>(index / kGridSide) - kGridSide / 2;
        CVector start(cameraPosition.x + gx * kSpacing,
                      cameraPosition.y + gy * kSpacing,
                      cameraPosition.z + 80.0f);
        CColPoint hitPoint{};
        CEntity* hitEntity = nullptr;
        CStoredCollPoly storedPoly{};
        const bool hit = CWorld::ProcessVerticalLine(
            start, start.z - 120.0f, hitPoint, hitEntity,
            true, false, false, true, false, false, &storedPoly);
        if (!hit || !CanHoldSnow(hitPoint.GetSurfaceTypeA())) continue;

        const float normalZ = hitPoint.GetNormal().z;
        if (!std::isfinite(normalZ) || normalZ < 0.55f) continue;
        const float exposure = std::max(0.0f, std::min(1.0f, normalZ));
        const CVector& hitPosition = hitPoint.GetPosition();
        const CVector& hitNormal = hitPoint.GetNormal();
        if (!std::isfinite(hitPosition.x) || !std::isfinite(hitPosition.y) ||
            !std::isfinite(hitPosition.z)) continue;
        PhysicalSnow_AccumulateSurface(hitPosition.x, hitPosition.y, hitPosition.z, dt, exposure);
        RememberSurfacePatch(storedPoly, hitPosition, hitNormal, hitPoint.GetSurfaceTypeA());
    }

    // Vertical rays only find upward-facing surfaces. Add a small, time-sliced
    // horizontal sample fan so building facades and tree trunks can receive snow.
    constexpr float directions[4][2] = {
        {1.0f, 0.0f}, {-1.0f, 0.0f}, {0.0f, 1.0f}, {0.0f, -1.0f}
    };
    constexpr float heights[2] = {1.0f, 3.0f};
    for (int h = 0; h < 2; ++h) {
        for (int d = 0; d < 4; ++d) {
            const CVector start(cameraPosition.x, cameraPosition.y,
                                cameraPosition.z + heights[h]);
            const CVector end(start.x + directions[d][0] * 10.0f,
                              start.y + directions[d][1] * 10.0f,
                              start.z);
            CColPoint hitPoint{};
            CEntity* hitEntity = nullptr;
            const bool hit = CWorld::ProcessLineOfSight(
                start, end, hitPoint, hitEntity,
                true, false, false, true, false, false, false, false);
            if (!hit || !CanHoldSnow(hitPoint.GetSurfaceTypeA())) continue;

            const CVector& normal = hitPoint.GetNormal();
            if (!std::isfinite(normal.x) || !std::isfinite(normal.y) ||
                !std::isfinite(normal.z) || std::fabs(normal.z) > 0.45f) continue;
            const CVector& point = hitPoint.GetPosition();
            if (!std::isfinite(point.x) || !std::isfinite(point.y) ||
                !std::isfinite(point.z)) continue;
            // Side-facing surfaces collect more slowly than upward-facing ground.
            constexpr float kSideExposure = 0.22f;
            PhysicalSnow_AccumulateSurface(point.x, point.y, point.z, dt, kSideExposure);
            RememberSurfacePointPatch(point, normal, hitPoint.GetSurfaceTypeA());
        }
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
    Events::roadsRenderEvent.after += DrawSnowSurfacePatches;
    Events::shutdownRwEvent += SnowGui::Shutdown;
    logger->Info("Physical Snow loaded; time-sliced ground collision sampler installed.");
}
