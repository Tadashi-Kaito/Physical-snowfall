#include <algorithm>

namespace physical_snow {
struct Settings {
    float snowfall_rate = 0.8f;
    float accumulation_rate = 0.02f;
    float melt_rate = 0.001f;
};
static Settings settings{};

static float clamp01(float value) {
    return std::max(0.0f, std::min(1.0f, value));
}
struct Surface { float depth = 0.0f; };

// Simulation core only: game integration must provide time, exposure,
// weather state and render the resulting surface depth.
void update_surface(Surface& surface, float delta_seconds,
                    float exposure, bool snowing, bool warm_weather) {
    const float dt = std::max(0.0f, std::min(delta_seconds, 0.25f));
    const float exposed = clamp01(exposure);
    if (snowing)
        surface.depth += settings.snowfall_rate * settings.accumulation_rate * exposed * dt;
    else if (warm_weather)
        surface.depth -= settings.melt_rate * dt;
    surface.depth = clamp01(surface.depth);
}
}

extern "C" __attribute__((visibility("default")))
float PhysicalSnow_GetBuildVersion() { return 0.1f; }

extern "C" __attribute__((visibility("default")))
void PhysicalSnow_SetSnowfall(float amount) {
    physical_snow::settings.snowfall_rate = std::max(0.0f, std::min(2.0f, amount));
}

extern "C" __attribute__((visibility("default")))
float PhysicalSnow_GetSnowfall() { return physical_snow::settings.snowfall_rate; }
