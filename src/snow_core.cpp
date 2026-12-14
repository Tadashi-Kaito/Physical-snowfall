#include <algorithm>
#include <cmath>
#include <cstdint>

namespace physical_snow {
namespace {
constexpr int kCellCount = 32768; // larger bounded cache keeps snow in recently visited areas
constexpr float kCellSize = 1.0f; // finer grid for footprints and individual tire widths
constexpr float kMaxUpdateRadius = 64.0f;
constexpr float kMaxDepth = 1.0f;

struct Settings {
    float snowfall_rate = 0.8f;
    float weather_multiplier = 1.0f;
    float accumulation_rate = 0.12f; // gradual buildup, tuned for visible progress over normal play
    float melt_rate = 0.001f;
    bool enabled = true;
};
struct SnowCell {
    int x = 0;
    int y = 0;
    int z = 0;
    float depth = 0.0f;
    uint32_t stamp = 0;
    bool occupied = false;
};
Settings settings{};
SnowCell cells[kCellCount]{};
uint32_t clock_stamp = 1;

float clampf(float v, float lo, float hi) {
    return std::max(lo, std::min(hi, v));
}
int cell_coord(float world) {
    return static_cast<int>(std::floor(world / kCellSize));
}
uint32_t hash_cell(int x, int y, int z) {
    uint32_t h = static_cast<uint32_t>(x) * 0x8DA6B343u;
    h ^= static_cast<uint32_t>(y) * 0xD8163841u;
    h ^= static_cast<uint32_t>(z) * 0xCB1AB31Fu;
    h ^= h >> 13;
    h *= 0x85EBCA6Bu;
    h ^= h >> 16;
    return h % (kCellCount / 4);
}

// Four-way set-associative cache avoids broken probe chains after eviction.
SnowCell* find_cell(int x, int y, int z, bool create) {
    const uint32_t base = hash_cell(x, y, z) * 4u;
    SnowCell* empty = nullptr;
    SnowCell* oldest = &cells[base];
    for (uint32_t i = 0; i < 4; ++i) {
        SnowCell& cell = cells[base + i];
        if (cell.occupied && cell.x == x && cell.y == y && cell.z == z) {
            cell.stamp = ++clock_stamp;
            return &cell;
        }
        if (!cell.occupied) {
            if (!empty) empty = &cell;
        } else if (cell.stamp < oldest->stamp) {
            oldest = &cell;
        }
    }
    if (!create) return nullptr;
    SnowCell* target = empty ? empty : oldest;
    *target = {x, y, z, 0.0f, ++clock_stamp, true};
    return target;
}
void compress_area(float center_x, float center_y, float radius_x, float radius_y,
                   float angle, float compression) {
    if (!settings.enabled || !std::isfinite(center_x) || !std::isfinite(center_y) ||
        !std::isfinite(radius_x) || !std::isfinite(radius_y) ||
        !std::isfinite(angle)) return;

    const float rx = clampf(radius_x, 0.05f, 3.0f);
    const float ry = clampf(radius_y, 0.05f, 4.0f);
    const float amount = clampf(compression, 0.0f, 1.0f);
    const float c = std::cos(angle);
    const float s = std::sin(angle);
    const float extent = std::max(rx, ry);
    const int min_x = cell_coord(center_x - extent);
    const int max_x = cell_coord(center_x + extent);
    const int min_y = cell_coord(center_y - extent);
    const int max_y = cell_coord(center_y + extent);

    for (int cy = min_y; cy <= max_y; ++cy) {
        for (int cx = min_x; cx <= max_x; ++cx) {
            const float px = (static_cast<float>(cx) + 0.5f) * kCellSize - center_x;
            const float py = (static_cast<float>(cy) + 0.5f) * kCellSize - center_y;
            const float local_x = px * c + py * s;
            const float local_y = -px * s + py * c;
            const float ellipse = (local_x * local_x) / (rx * rx) +
                                  (local_y * local_y) / (ry * ry);
            if (ellipse > 1.0f) continue;
            SnowCell* cell = find_cell(cx, cy, 0, false);
            if (cell) cell->depth *= (1.0f - amount);
        }
    }
}
} // namespace

void set_snowfall(float amount) { settings.snowfall_rate = clampf(amount, 0.0f, 2.0f); }
float get_snowfall() { return settings.snowfall_rate; }
void set_enabled(bool enabled) { settings.enabled = enabled; }
void set_weather_multiplier(float multiplier) {
    settings.weather_multiplier = clampf(multiplier, 0.0f, 2.5f);
}

void update_world_area(float world_x, float world_y, float radius,
                       float delta_seconds, float exposure,
                       bool snowing, bool warm_weather) {
    if (!settings.enabled || !std::isfinite(world_x) || !std::isfinite(world_y)) return;
    const float r = clampf(radius, 0.0f, kMaxUpdateRadius);
    const float dt = clampf(delta_seconds, 0.0f, 0.25f);
    const float exposed = clampf(exposure, 0.0f, 1.0f);
    if (dt <= 0.0f) return;

    const int min_x = cell_coord(world_x - r);
    const int max_x = cell_coord(world_x + r);
    const int min_y = cell_coord(world_y - r);
    const int max_y = cell_coord(world_y + r);
    const float radius_sq = r * r;

    for (int cy = min_y; cy <= max_y; ++cy) {
        for (int cx = min_x; cx <= max_x; ++cx) {
            const float sx = (static_cast<float>(cx) + 0.5f) * kCellSize;
            const float sy = (static_cast<float>(cy) + 0.5f) * kCellSize;
            const float dx = sx - world_x;
            const float dy = sy - world_y;
            const float distance_sq = dx * dx + dy * dy;
            if (r > 0.0f && distance_sq > radius_sq) continue;
            SnowCell* cell = find_cell(cx, cy, 0, snowing || warm_weather);
            if (!cell) continue;
            const float factor = r > 0.0f
                ? 1.0f - clampf(std::sqrt(distance_sq) / r, 0.0f, 1.0f) : 1.0f;
            if (snowing)
                cell->depth += settings.snowfall_rate * settings.weather_multiplier * settings.accumulation_rate *
                              exposed * factor * dt;
            else if (warm_weather)
                cell->depth -= settings.melt_rate * dt;
            cell->depth = clampf(cell->depth, 0.0f, kMaxDepth);
        }
    }
}

void accumulate_surface(float world_x, float world_y, float world_z, float delta_seconds, float exposure) {
    if (!settings.enabled || !std::isfinite(world_x) || !std::isfinite(world_y) ||
        !std::isfinite(world_z)) return;
    const float dt = clampf(delta_seconds, 0.0f, 0.25f);
    const float exposed = clampf(exposure, 0.0f, 1.0f);
    if (dt <= 0.0f || exposed <= 0.0f) return;
    SnowCell* cell = find_cell(cell_coord(world_x), cell_coord(world_y), cell_coord(world_z), true);
    if (!cell) return;
    cell->depth = clampf(cell->depth + settings.snowfall_rate * settings.weather_multiplier *
                         settings.accumulation_rate * exposed * dt, 0.0f, kMaxDepth);
}

float get_surface_snow_depth(float world_x, float world_y, float world_z) {
    if (!std::isfinite(world_x) || !std::isfinite(world_y) || !std::isfinite(world_z)) return 0.0f;
    const SnowCell* cell = find_cell(cell_coord(world_x), cell_coord(world_y),
                                     cell_coord(world_z), false);
    return cell ? cell->depth : 0.0f;
}

float get_world_snow_depth(float world_x, float world_y) {
    if (!std::isfinite(world_x) || !std::isfinite(world_y)) return 0.0f;
    const SnowCell* cell = find_cell(cell_coord(world_x), cell_coord(world_y), 0, false);
    return cell ? cell->depth : 0.0f;
}

// Width is the measured width of ONE tire, not the vehicle's total axle width.
// The caller supplies each wheel's own world-space path and tire dimensions.
void stamp_tire_track(float start_x, float start_y, float end_x, float end_y,
                      float tire_width, float compression) {
    if (!settings.enabled || !std::isfinite(start_x) || !std::isfinite(start_y) ||
        !std::isfinite(end_x) || !std::isfinite(end_y)) return;
    const float dx = end_x - start_x;
    const float dy = end_y - start_y;
    const float length = std::sqrt(dx * dx + dy * dy);
    const float width = clampf(tire_width, 0.08f, 1.2f);
    const float amount = clampf(compression, 0.0f, 1.0f);
    const int steps = std::max(1, static_cast<int>(std::ceil(length / 0.35f)));
    const float nx = length > 0.001f ? -dy / length : 0.0f;
    const float ny = length > 0.001f ? dx / length : 1.0f;
    for (int i = 0; i <= steps; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(steps);
        const float px = start_x + dx * t;
        const float py = start_y + dy * t;
        const int side_steps = std::max(1, static_cast<int>(std::ceil(width / 0.15f)));
        for (int side = -side_steps; side <= side_steps; ++side) {
            const float offset = static_cast<float>(side) * (width / (2.0f * side_steps));
            SnowCell* cell = find_cell(cell_coord(px + nx * offset),
                                       cell_coord(py + ny * offset), 0, false);
            if (cell) cell->depth *= (1.0f - amount);
        }
    }
}

// A footprint is an oriented ellipse. Dimensions are supplied from the
// character's shoe/footprint profile and can differ between ped models.
void stamp_footprint(float center_x, float center_y, float foot_width,
                     float foot_length, float heading_radians, float compression) {
    compress_area(center_x, center_y, foot_width * 0.5f,
                  foot_length * 0.5f, heading_radians, compression);
}

void clear_world_snow() {
    for (int i = 0; i < kCellCount; ++i) cells[i] = SnowCell{};
    clock_stamp = 1;
}
} // namespace physical_snow

extern "C" __attribute__((visibility("default")))
float PhysicalSnow_GetBuildVersion() { return 0.3f; }
extern "C" __attribute__((visibility("default")))
void PhysicalSnow_SetSnowfall(float amount) { physical_snow::set_snowfall(amount); }
extern "C" __attribute__((visibility("default")))
float PhysicalSnow_GetSnowfall() { return physical_snow::get_snowfall(); }
extern "C" __attribute__((visibility("default")))
void PhysicalSnow_SetWorldSnowEnabled(bool enabled) { physical_snow::set_enabled(enabled); }
extern "C" __attribute__((visibility("default")))
void PhysicalSnow_SetWeatherMultiplier(float multiplier) { physical_snow::set_weather_multiplier(multiplier); }
extern "C" __attribute__((visibility("default")))
void PhysicalSnow_UpdateWorldArea(float x, float y, float radius, float delta_seconds,
                                  float exposure, bool snowing, bool warm_weather) {
    physical_snow::update_world_area(x, y, radius, delta_seconds, exposure, snowing, warm_weather);
}
extern "C" __attribute__((visibility("default")))
void PhysicalSnow_AccumulateSurface(float x, float y, float z, float dt, float exposure) {
    physical_snow::accumulate_surface(x, y, z, dt, exposure);
}
extern "C" __attribute__((visibility("default")))
float PhysicalSnow_GetSurfaceSnowDepth(float x, float y, float z) {
    return physical_snow::get_surface_snow_depth(x, y, z);
}
extern "C" __attribute__((visibility("default")))
float PhysicalSnow_GetWorldSnowDepth(float x, float y) {
    return physical_snow::get_world_snow_depth(x, y);
}
extern "C" __attribute__((visibility("default")))
void PhysicalSnow_StampTireTrack(float start_x, float start_y, float end_x, float end_y,
                                 float tire_width, float compression) {
    physical_snow::stamp_tire_track(start_x, start_y, end_x, end_y, tire_width, compression);
}
extern "C" __attribute__((visibility("default")))
void PhysicalSnow_StampFootprint(float x, float y, float foot_width, float foot_length,
                                 float heading_radians, float compression) {
    physical_snow::stamp_footprint(x, y, foot_width, foot_length, heading_radians, compression);
}
extern "C" __attribute__((visibility("default")))
void PhysicalSnow_ClearWorldSnow() { physical_snow::clear_world_snow(); }
