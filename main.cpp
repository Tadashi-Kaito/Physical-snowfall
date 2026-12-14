#include <mod/amlmod.h>
#include <mod/logger.h>
#include <plugin-sdk/game_sa/Events.h>
#include <plugin-sdk/game_sa/entity/Camera.h>
#include <plugin-sdk/game_sa/entity/PlayerPed.h>
#include <plugin-sdk/game_sa/entity/Vehicle.h>
#include <plugin-sdk/game_sa/engine/Draw.h>
#include <plugin-sdk/game_sa/base/Timer.h>
#include <plugin-sdk/game_sa/engine/World.h>
#include <plugin-sdk/game_sa/enum/SurfaceType.h>
#include <plugin-sdk/renderware/imgui/imgui_impl_renderware.h>
#include <plugin-sdk/renderware/RwRender.h>
#include <plugin-sdk/gta_base/DrawVertices.h>
#include <plugin-sdk/renderware/RwTexture.h>
#include <mod/texture_loader.h>
#include "include/physical_snow.h"
#include "src/snow_gui.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace {
float g_worldSnowUpdateAccumulator = 0.0f;
unsigned int g_surfaceSampleIndex = 0;

struct SnowSurfacePatch {
    CVector vertices[4]{};
    CVector center{};
    CVector normal{};
    unsigned char surface = 0;
    float compression = 0.0f;
    bool valid = false;
};
constexpr unsigned int kMaxSurfacePatches = 512;
constexpr unsigned int kMaxPowderParticles = 48;
struct SnowPowderParticle {
    CVector position{};
    CVector velocity{};
    float life = 0.0f;
    float maxLife = 0.0f;
    float size = 0.0f;
    bool active = false;
};
SnowPowderParticle g_powderParticles[kMaxPowderParticles]{};
unsigned int g_powderCursor = 0;
uint32_t g_powderSeed = 0x51A7u;
RwIm3DVertex g_snowVertices[(kMaxSurfacePatches + kMaxPowderParticles) * 6]{};
SnowSurfacePatch g_surfacePatches[kMaxSurfacePatches]{};
unsigned int g_nextSurfacePatch = 0;
unsigned int g_surfacePatchCount = 0;
unsigned int g_acceptedSurfaceSamples = 0;
unsigned int g_visibleSurfacePatches = 0;
unsigned int g_surfaceRenderCalls = 0;
float g_surfaceDebugTimer = 0.0f;

RwTexture* g_snowTexture = nullptr;
float g_textureRetryTimer = 0.0f;
bool EnsureSnowTexture() {
    if (g_snowTexture) return true;
    // Do not permanently latch a failed early load: Android game files may
    // become available after AML finishes mounting user data.
    g_textureRetryTimer += std::max(0.0f, std::min(CTimer::GetTimeStepInSeconds(), 0.25f));
    if (g_textureRetryTimer < 5.0f || !aml) return false;
    g_textureRetryTimer = 0.0f;
    const char* gameFiles = aml->GetAndroidDataPath();
    if (!gameFiles || !*gameFiles) return false;
    char path[512]{};
    std::snprintf(path, sizeof(path), "%s/DamzMods/PhysicalSnow/Textures/snow_surface.jpg", gameFiles);
    g_snowTexture = TextureLoader::LoadTextureFromFile(path);
    if (g_snowTexture) {
        RwTextureSetAddressing(g_snowTexture, rwTEXTUREADDRESSWRAP);
        logger->Info("Snow surface texture loaded: %s", path);
        return true;
    }
    logger->Info("Snow surface texture not ready; retrying: %s", path);
    return false;
}
void SetPatchGeometry(SnowSurfacePatch& patch, const CVector& center, const CVector& inputNormal) {
    CVector n = inputNormal;
    const float len = std::sqrt(n.x*n.x+n.y*n.y+n.z*n.z);
    if (!std::isfinite(len) || len < 0.001f) return;
    n.x/=len; n.y/=len; n.z/=len;
    CVector t{};
    if (std::fabs(n.z) < 0.8f) { t.x=-n.y; t.y=n.x; }
    else t.x=1.0f;
    const float tl=std::sqrt(t.x*t.x+t.y*t.y+t.z*t.z);
    if (tl < 0.001f) return;
    t.x/=tl; t.y/=tl; t.z/=tl;
    const CVector b(n.y*t.z-n.z*t.y, n.z*t.x-n.x*t.z, n.x*t.y-n.y*t.x);
    constexpr float h=0.82f;
    patch.center=center; patch.normal=n;
    patch.vertices[0]=CVector(center.x-t.x*h-b.x*h,center.y-t.y*h-b.y*h,center.z-t.z*h-b.z*h);
    patch.vertices[1]=CVector(center.x+t.x*h-b.x*h,center.y+t.y*h-b.y*h,center.z+t.z*h-b.z*h);
    patch.vertices[2]=CVector(center.x+t.x*h+b.x*h,center.y+t.y*h+b.y*h,center.z+t.z*h+b.z*h);
    patch.vertices[3]=CVector(center.x-t.x*h+b.x*h,center.y-t.y*h+b.y*h,center.z-t.z*h+b.z*h);
}



void RememberSurfacePointPatch(const CVector& center, const CVector& normal, unsigned char surface) {
    for (unsigned int i=0; i<kMaxSurfacePatches; ++i) {
        SnowSurfacePatch& patch=g_surfacePatches[i];
        if (!patch.valid || patch.surface!=surface) continue;
        const float dx=patch.center.x-center.x, dy=patch.center.y-center.y, dz=patch.center.z-center.z;
        if (dx*dx+dy*dy+dz*dz < 0.36f) { SetPatchGeometry(patch,center,normal); return; }
    }
    SnowSurfacePatch& patch=g_surfacePatches[g_nextSurfacePatch++ % kMaxSurfacePatches];
    if (!patch.valid && g_surfacePatchCount < kMaxSurfacePatches) ++g_surfacePatchCount;
    patch.surface=surface; patch.compression=0.0f;
    SetPatchGeometry(patch,center,normal); patch.valid=true;
}

float GetSnowRenderDistance() {
    // Follow GTA's live far-clip setting rather than a fixed plugin radius.
    const float farClip = CDraw::ms_fFarClipZ;
    if (std::isfinite(farClip) && farClip > 16.0f)
        return std::min(farClip, 2000.0f);
    return 300.0f;
}

void SpawnSnowPowder(const CVector& contact, const CVector& travel, unsigned int count, float strength) {
    const float travelLength = std::sqrt(travel.x * travel.x + travel.y * travel.y);
    const float tx = travelLength > 0.001f ? travel.x / travelLength : 1.0f;
    const float ty = travelLength > 0.001f ? travel.y / travelLength : 0.0f;
    const float sideX = -ty;
    const float sideY = tx;
    for (unsigned int i = 0; i < count; ++i) {
        g_powderSeed = g_powderSeed * 1664525u + 1013904223u;
        const float a = static_cast<float>((g_powderSeed >> 8) & 0xFFFFu) / 65535.0f;
        g_powderSeed = g_powderSeed * 1664525u + 1013904223u;
        const float b = static_cast<float>((g_powderSeed >> 8) & 0xFFFFu) / 65535.0f;
        SnowPowderParticle& p = g_powderParticles[g_powderCursor++ % kMaxPowderParticles];
        const float side = (a - 0.5f) * 2.0f;
        const float rear = (b - 0.25f) * 1.2f;
        p.position = CVector(contact.x + sideX * side * 0.12f,
                             contact.y + sideY * side * 0.12f,
                             contact.z + 0.035f);
        p.velocity = CVector(sideX * side * strength - tx * rear * strength * 0.25f,
                             sideY * side * strength - ty * rear * strength * 0.25f,
                             0.18f + b * strength * 0.75f);
        p.life = p.maxLife = 0.28f + a * 0.32f;
        p.size = 0.035f + b * 0.045f;
        p.active = true;
    }
}

void UpdateSnowPowder(float dt) {
    const float step = std::max(0.0f, std::min(dt, 0.25f));
    for (SnowPowderParticle& p : g_powderParticles) {
        if (!p.active) continue;
        p.life -= step;
        if (p.life <= 0.0f) { p.active = false; continue; }
        p.position.x += p.velocity.x * step;
        p.position.y += p.velocity.y * step;
        p.position.z += p.velocity.z * step;
        p.velocity.z -= 0.85f * step;
        p.velocity.x *= 0.985f;
        p.velocity.y *= 0.985f;
    }
}

void DrawSnowSurfacePatches(bool fromIdle) {
    (void)fromIdle;
    EnsureSnowTexture();
    RwIm3DVertex* vertices = g_snowVertices;
    unsigned int count = 0;
    unsigned int visiblePatches = 0;
    const CVector& camera = TheCamera.GetPosition();
    const float renderDistance = std::min(GetSnowRenderDistance(), 110.0f);
    const float renderDistanceSq = renderDistance * renderDistance;
    for (unsigned int i = 0; i < kMaxSurfacePatches; ++i) {
        const SnowSurfacePatch& patch = g_surfacePatches[i];
        if (!patch.valid) continue;
        const float dx = patch.center.x - camera.x;
        const float dy = patch.center.y - camera.y;
        const float dz = patch.center.z - camera.z;
        if (dx * dx + dy * dy + dz * dz > renderDistanceSq) continue;
        ++visiblePatches;
        // Static winter base layer: detected exposed surfaces are snow-covered
        // immediately. Dynamic depth only changes the opacity slightly.
        const float depth = PhysicalSnow_GetSurfaceSnowDepth(patch.center.x, patch.center.y, patch.center.z);
        const float baseAlpha = std::max(150.0f, std::min(225.0f, 165.0f + depth * 60.0f));
        const unsigned char alpha = static_cast<unsigned char>(
            std::max(75.0f, baseAlpha - patch.compression * 85.0f));
        constexpr int order[6] = {0,1,2,0,2,3};
        constexpr float uv[4][2] = {{0,0},{1,0},{1,1},{0,1}};
        for (int v=0; v<6; ++v) {
            const int corner=order[v];
            RwIm3DVertex& out=vertices[count++];
            const CVector& p=patch.vertices[corner];
            out.x=p.x+patch.normal.x*0.075f; out.y=p.y+patch.normal.y*0.075f; out.z=p.z+patch.normal.z*0.075f;
            out.normal.x=patch.normal.x; out.normal.y=patch.normal.y; out.normal.z=patch.normal.z;
            out.r=255; out.g=255; out.b=255; out.a=alpha;
            out.u=uv[corner][0]; out.v=uv[corner][1];
        }
    }
    // Short-lived powder flecks are emitted only by foot/tire contact.
    for (const SnowPowderParticle& p : g_powderParticles) {
        if (!p.active || count + 6 > (kMaxSurfacePatches + kMaxPowderParticles) * 6) continue;
        const float fade = std::max(0.0f, std::min(1.0f, p.life / p.maxLife));
        const unsigned char a = static_cast<unsigned char>(fade * 220.0f);
        const float h = p.size;
        const CVector corners[4] = {
            CVector(p.position.x - h, p.position.y - h, p.position.z),
            CVector(p.position.x + h, p.position.y - h, p.position.z),
            CVector(p.position.x + h, p.position.y + h, p.position.z),
            CVector(p.position.x - h, p.position.y + h, p.position.z)
        };
        constexpr int particleOrder[6] = {0,1,2,0,2,3};
        constexpr float particleUv[4][2] = {{0,0},{1,0},{1,1},{0,1}};
        for (int v = 0; v < 6; ++v) {
            const int corner = particleOrder[v];
            RwIm3DVertex& out = vertices[count++];
            const CVector& point = corners[corner];
            out.x = point.x; out.y = point.y; out.z = point.z;
            out.normal.x = 0.0f; out.normal.y = 0.0f; out.normal.z = 1.0f;
            out.r = 245; out.g = 248; out.b = 255; out.a = a;
            out.u = particleUv[corner][0]; out.v = particleUv[corner][1];
        }
    }
    g_surfaceDebugTimer += std::max(0.0f, std::min(CTimer::GetTimeStepInSeconds(), 0.25f));
    if (g_surfaceDebugTimer >= 8.0f) {
        g_surfaceDebugTimer = 0.0f;
        logger->Info("Snow surface diagnostics: patches=%u visible=%u vertices=%u texture=%s",
                     g_surfacePatchCount,
                     visiblePatches, count, g_snowTexture ? "loaded" : "fallback");
    }
    g_visibleSurfacePatches = visiblePatches;
    if (count == 0) return;
    ++g_surfaceRenderCalls;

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

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, g_snowTexture ? g_snowTexture->raster : nullptr);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void*)(intptr_t)1);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void*)(intptr_t)0);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void*)(intptr_t)1);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void*)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void*)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void*)rwCULLMODECULLNONE);

    if (RwIm3DTransform(vertices, count, nullptr, rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA | (g_snowTexture ? rwIM3D_VERTEXUV : 0))) {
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


CVector g_previousPedPosition{};
CVector g_previousVehiclePosition{};
bool g_havePreviousPedPosition = false;
bool g_havePreviousVehiclePosition = false;
float g_footstepDistance = 0.0f;

void CompressNearbySnow(const CVector& contact, float radius, float amount) {
    const float radiusSq = radius * radius;
    for (unsigned int i = 0; i < kMaxSurfacePatches; ++i) {
        SnowSurfacePatch& patch = g_surfacePatches[i];
        if (!patch.valid || patch.normal.z < 0.55f) continue;
        const float dx = patch.center.x - contact.x;
        const float dy = patch.center.y - contact.y;
        const float dz = patch.center.z - contact.z;
        if (std::fabs(dz) > 1.25f || dx * dx + dy * dy > radiusSq) continue;
        const float distance = std::sqrt(dx * dx + dy * dy);
        const float influence = 1.0f - std::min(1.0f, distance / radius);
        patch.compression = std::min(1.0f, patch.compression + amount * influence);
    }
}

bool FindContactSnowSurface(const CVector& position, CVector& outPoint) {
    CVector start(position.x, position.y, position.z + 1.2f);
    CColPoint hitPoint{};
    CEntity* hitEntity = nullptr;
    if (!CWorld::ProcessVerticalLine(start, position.z - 2.0f, hitPoint, hitEntity,
                                    true, false, false, true, false, false, nullptr))
        return false;
    if (!CanHoldSnow(hitPoint.GetSurfaceTypeA())) return false;
    const CVector& normal = hitPoint.GetNormal();
    const CVector& point = hitPoint.GetPosition();
    if (!std::isfinite(normal.z) || normal.z < 0.55f ||
        !std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z))
        return false;
    outPoint = point;
    return true;
}

void UpdateContactSnow(float dt) {
    UpdateSnowPowder(dt);
    const float recovery = std::max(0.0f, dt) * 0.025f;
    for (unsigned int i = 0; i < kMaxSurfacePatches; ++i) {
        SnowSurfacePatch& patch = g_surfacePatches[i];
        if (patch.valid) patch.compression = std::max(0.0f, patch.compression - recovery);
    }

    CPlayerPed* ped = FindPlayerPed(0);
    if (!ped) {
        g_havePreviousPedPosition = false;
        g_havePreviousVehiclePosition = false;
        return;
    }

    CVehicle* vehicle = FindPlayerVehicle(0, false);
    if (vehicle) {
        const CVector current = vehicle->GetPosition();
        if (g_havePreviousVehiclePosition) {
            const float dx = current.x - g_previousVehiclePosition.x;
            const float dy = current.y - g_previousVehiclePosition.y;
            const float distance = std::sqrt(dx * dx + dy * dy);
            const CVector forward = vehicle->GetForward();
            const CVector right = vehicle->GetRight();
            const int steps = std::max(1, std::min(12, static_cast<int>(std::ceil(distance / 0.35f))));
            for (int step = 0; step <= steps; ++step) {
                const float t = static_cast<float>(step) / static_cast<float>(steps);
                const float x = g_previousVehiclePosition.x + dx * t;
                const float y = g_previousVehiclePosition.y + dy * t;
                for (int axle = -1; axle <= 1; axle += 2) {
                    for (int side = -1; side <= 1; side += 2) {
                        CVector wheel(x + forward.x * axle * 0.85f + right.x * side * 0.68f,
                                      y + forward.y * axle * 0.85f + right.y * side * 0.68f,
                                      current.z);
                        CVector contact{};
                        if (FindContactSnowSurface(wheel, contact)) {
                            CompressNearbySnow(contact, 0.42f, 0.42f);
                            if (step == steps) {
                                const CVector travel(dx, dy, 0.0f);
                                SpawnSnowPowder(contact, travel, 3, 0.85f);
                            }
                        }
                    }
                }
            }
        }
        if (g_havePreviousVehiclePosition) {
            const CVector forward = vehicle->GetForward();
            const CVector right = vehicle->GetRight();
            const CVector wheelLeft(current.x - forward.x * 0.85f - right.x * 0.68f,
                                    current.y - forward.y * 0.85f - right.y * 0.68f, current.z);
            const CVector wheelRight(current.x + forward.x * 0.85f + right.x * 0.68f,
                                     current.y + forward.y * 0.85f + right.y * 0.68f, current.z);
            PhysicalSnow_StampTireTrack(g_previousVehiclePosition.x - forward.x * 0.85f - right.x * 0.68f,
                                        g_previousVehiclePosition.y - forward.y * 0.85f - right.y * 0.68f,
                                        wheelLeft.x, wheelLeft.y, 0.32f, 0.55f);
            PhysicalSnow_StampTireTrack(g_previousVehiclePosition.x + forward.x * 0.85f + right.x * 0.68f,
                                        g_previousVehiclePosition.y + forward.y * 0.85f + right.y * 0.68f,
                                        wheelRight.x, wheelRight.y, 0.32f, 0.55f);
        }
        g_previousVehiclePosition = current;
        g_havePreviousVehiclePosition = true;
        g_havePreviousPedPosition = false;
        return;
    }

    const CVector current = ped->GetPosition();
    if (g_havePreviousPedPosition) {
        const float dx = current.x - g_previousPedPosition.x;
        const float dy = current.y - g_previousPedPosition.y;
        const float distance = std::sqrt(dx * dx + dy * dy);
        if (distance > 0.0001f) {
            g_footstepDistance += distance;
            const float speed = std::sqrt(ped->m_vecMoveSpeed.x * ped->m_vecMoveSpeed.x +
                                          ped->m_vecMoveSpeed.y * ped->m_vecMoveSpeed.y);
            if (speed > 0.012f && g_footstepDistance >= 0.48f) {
                const CVector forward = ped->GetForward();
                const CVector right = ped->GetRight();
                const float side = ((static_cast<int>(g_footstepDistance / 0.48f) & 1) ? 0.14f : -0.14f);
                CVector foot(current.x - forward.x * 0.18f + right.x * side,
                             current.y - forward.y * 0.18f + right.y * side,
                             current.z);
                CVector contact{};
                if (FindContactSnowSurface(foot, contact)) {
                    CompressNearbySnow(contact, 0.34f, 0.30f);
                    const CVector travel(dx, dy, 0.0f);
                    SpawnSnowPowder(contact, travel, 2, 0.48f);
                    PhysicalSnow_StampFootprint(contact.x, contact.y, 0.22f, 0.34f,
                                                std::atan2(forward.y, forward.x), 0.35f);
                }
                g_footstepDistance = std::fmod(g_footstepDistance, 0.48f);
            }
        }
    }
    g_previousPedPosition = current;
    g_havePreviousPedPosition = true;
    g_havePreviousVehiclePosition = false;
}

// Spread collision queries over several camera updates instead of issuing a
// dense ray grid in one frame. Objects are sampled for tree/prop surfaces.
void SampleGroundSnow(const CVector& centerPosition, float dt) {
    // Sample around the player rather than the elevated camera. A wider grid
    // gives the renderer actual ground patches in the visible play area.
    constexpr int kGridSide = 17;
    constexpr int kGridCount = kGridSide * kGridSide;
    constexpr int kSamplesPerUpdate = 10;
    constexpr float kSpacing = 1.25f;

    // Center-out spiral: the first collision queries always cover the player's
    // immediate road/ground instead of starting at a distant grid corner.
    for (int i = 0; i < kSamplesPerUpdate; ++i) {
        const unsigned int index = g_surfaceSampleIndex++ % kGridCount;
        const int ring = static_cast<int>(std::ceil((std::sqrt(static_cast<float>(index + 1)) - 1.0f) * 0.5f));
        const int edge = ring * 2;
        const int maximum = (edge + 1) * (edge + 1) - 1;
        const int offset = maximum - static_cast<int>(index);
        int gx = 0, gy = 0;
        if (ring > 0) {
            if (offset < edge) { gx = ring; gy = -ring + offset; }
            else if (offset < edge * 2) { gx = ring - (offset - edge); gy = ring; }
            else if (offset < edge * 3) { gx = -ring; gy = ring - (offset - edge * 2); }
            else { gx = -ring + (offset - edge * 3); gy = -ring; }
        }
        CVector start(centerPosition.x + gx * kSpacing,
                      centerPosition.y + gy * kSpacing,
                      centerPosition.z + 80.0f);
        CColPoint hitPoint{};
        CEntity* hitEntity = nullptr;
        const bool hit = CWorld::ProcessVerticalLine(
            start, centerPosition.z - 20.0f, hitPoint, hitEntity,
            true, false, false, true, false, false, nullptr);
        if (!hit || !CanHoldSnow(hitPoint.GetSurfaceTypeA())) continue;
        ++g_acceptedSurfaceSamples;

        const CVector& hitNormal = hitPoint.GetNormal();
        const float normalZ = hitNormal.z;
        if (!std::isfinite(normalZ) || normalZ < 0.55f) continue;
        const float exposure = std::max(0.0f, std::min(1.0f, normalZ));
        const CVector& hitPosition = hitPoint.GetPosition();
        if (!std::isfinite(hitPosition.x) || !std::isfinite(hitPosition.y) ||
            !std::isfinite(hitPosition.z)) continue;
        if (SnowGui::IsSnowfallEnabled())
            PhysicalSnow_AccumulateSurface(hitPosition.x, hitPosition.y, hitPosition.z, dt, exposure);
        // Remember exposed surfaces even with snowfall particles disabled: the
        // winter-map base coating is independent from the snowfall toggle.
        RememberSurfacePointPatch(hitPosition, hitNormal, hitPoint.GetSurfaceTypeA());
    }

    // Vertical rays only find upward-facing surfaces. Add a small, time-sliced
    // horizontal sample fan so building facades and tree trunks can receive snow.
    constexpr float directions[4][2] = {
        {1.0f, 0.0f}, {-1.0f, 0.0f}, {0.0f, 1.0f}, {0.0f, -1.0f}
    };
    // Four cardinal facade/prop probes are throttled to every other world
    // update to avoid the old 16 line-of-sight queries per tick.
    static unsigned int sideProbeTick = 0;
    if ((++sideProbeTick & 3u) == 0u) {
        for (int d = 0; d < 4; ++d) {
            const CVector start(centerPosition.x, centerPosition.y,
                                centerPosition.z + 1.0f);
            const CVector end(start.x + directions[d][0] * 6.0f,
                              start.y + directions[d][1] * 6.0f,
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
            constexpr float kSideExposure = 0.22f;
            if (SnowGui::IsSnowfallEnabled())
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
    CVector sampleCenter = *position;
    if (CPlayerPed* ped = FindPlayerPed(0))
        sampleCenter = ped->GetPosition();
    SampleGroundSnow(sampleCenter, updateDt);
    UpdateContactSnow(updateDt);
}

} // namespace

extern "C" unsigned int PhysicalSnow_DebugPatchCount() { return g_surfacePatchCount; }
extern "C" unsigned int PhysicalSnow_DebugVisiblePatchCount() { return g_visibleSurfacePatches; }
extern "C" unsigned int PhysicalSnow_DebugAcceptedSamples() { return g_acceptedSurfaceSamples; }
extern "C" unsigned int PhysicalSnow_DebugRenderCalls() { return g_surfaceRenderCalls; }
extern "C" bool PhysicalSnow_DebugTextureLoaded() { return g_snowTexture != nullptr; }

MYMOD(damz.physicalsnow, PhysicalSnow, 0.1, Damz)

void ShutdownPhysicalSnow() {
    if (g_snowTexture) { RwTextureDestroy(g_snowTexture); g_snowTexture=nullptr; }
    SnowGui::Shutdown();
}

ON_MOD_LOAD() {
    logger->SetTag("Physical Snow");
    logger->Info("Physical Snow AML plugin loading...");
    ImGui_ImplRenderWare_Init(SnowGui::Draw);
    Events::processCameraEvent += UpdateWorldSnow;
    Events::frameEndEvent.before += DrawSnowSurfacePatches;
    Events::shutdownRwEvent += ShutdownPhysicalSnow;
    logger->Info("Physical Snow loaded; textured surface overlay and time-sliced sampler installed.");
}
