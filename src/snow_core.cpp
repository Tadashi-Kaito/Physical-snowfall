#include <algorithm>
#include <cmath>

namespace physical_snow {
namespace {
float snowfall_rate = 0.8f;
}

void set_snowfall(float amount) {
    if (!std::isfinite(amount)) return;
    snowfall_rate = std::max(0.0f, std::min(2.0f, amount));
}

float get_snowfall() {
    return snowfall_rate;
}
} // namespace physical_snow

extern "C" __attribute__((visibility("default")))
float PhysicalSnow_GetBuildVersion() { return 0.4f; }

extern "C" __attribute__((visibility("default")))
void PhysicalSnow_SetSnowfall(float amount) {
    physical_snow::set_snowfall(amount);
}

extern "C" __attribute__((visibility("default")))
float PhysicalSnow_GetSnowfall() {
    return physical_snow::get_snowfall();
}
