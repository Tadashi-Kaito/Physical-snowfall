#pragma once

#ifdef __cplusplus
extern "C" {
#endif

float PhysicalSnow_GetBuildVersion(void);
void PhysicalSnow_SetSnowfall(float amount);
float PhysicalSnow_GetSnowfall(void);

// World-coordinate snow model. Coordinates and distances use GTA world units.
// The game integration layer must call UpdateWorldArea and query depth while rendering.
void PhysicalSnow_SetWorldSnowEnabled(bool enabled);
void PhysicalSnow_UpdateWorldArea(float x, float y, float radius, float delta_seconds,
                                  float exposure, bool snowing, bool warm_weather);
float PhysicalSnow_GetWorldSnowDepth(float x, float y);
void PhysicalSnow_StampTireTrack(float start_x, float start_y, float end_x, float end_y,
                                 float track_width, float compression);
void PhysicalSnow_ClearWorldSnow(void);

#ifdef __cplusplus
}
#endif
