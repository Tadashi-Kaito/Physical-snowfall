#pragma once
#ifdef __cplusplus
extern "C" {
#endif
float PhysicalSnow_GetBuildVersion(void);
void PhysicalSnow_SetSnowfall(float amount);
float PhysicalSnow_GetSnowfall(void);
void PhysicalSnow_SetWorldSnowEnabled(bool enabled);
void PhysicalSnow_SetWeatherMultiplier(float multiplier);
void PhysicalSnow_UpdateWorldArea(float x, float y, float radius, float delta_seconds,
                                  float exposure, bool snowing, bool warm_weather);
void PhysicalSnow_AccumulateSurface(float x, float y, float z, float delta_seconds, float exposure);
float PhysicalSnow_GetSurfaceSnowDepth(float x, float y, float z);
float PhysicalSnow_GetWorldSnowDepth(float x, float y);
// tire_width is the width of an individual tire in GTA world units.
// Call once per wheel path; do not pass the full axle/vehicle width.
void PhysicalSnow_StampTireTrack(float start_x, float start_y, float end_x, float end_y,
                                 float tire_width, float compression);
// Footprint dimensions come from the pedestrian model/profile; heading is radians.
void PhysicalSnow_StampFootprint(float x, float y, float foot_width, float foot_length,
                                 float heading_radians, float compression);
void PhysicalSnow_ClearWorldSnow(void);
#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
extern "C" {
#endif
unsigned int PhysicalSnow_DebugPatchCount(void);
unsigned int PhysicalSnow_DebugVisiblePatchCount(void);
unsigned int PhysicalSnow_DebugAcceptedSamples(void);
unsigned int PhysicalSnow_DebugRenderCalls(void);
bool PhysicalSnow_DebugTextureLoaded(void);
#ifdef __cplusplus
}
#endif
