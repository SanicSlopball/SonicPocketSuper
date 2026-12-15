#pragma once

#include <algorithm>
#include <cstdint>

// Small, renderer-independent world model primitives for the future native port.
// Coordinates are pixels in world space; fixed-point player coordinates are 16.16.
namespace native_world {

using Fixed = int64_t;
inline constexpr int kFixedShift = 16;
inline constexpr Fixed kFixedOne = Fixed{1} << kFixedShift;

constexpr Fixed from_pixels(int32_t pixels) noexcept {
    return Fixed(pixels) * kFixedOne;
}
constexpr int32_t floor_pixels(Fixed value) noexcept {
    // Floor toward negative infinity without negating value (which could overflow
    // for INT64_MIN). World coordinates are expected to fit the int32 pixel range.
    const Fixed q = value / kFixedOne;
    const Fixed r = value % kFixedOne;
    return static_cast<int32_t>(q - (r < 0 ? 1 : 0));
}

struct Camera {
    int32_t x = 0;
    int32_t y = 0;
};
struct WorldSize {
    int32_t width = 0;
    int32_t height = 0;
};
struct Viewport {
    int32_t width = 160;
    int32_t height = 152;
};
struct Bounds {
    int32_t left = 0;
    int32_t top = 0;
    int32_t right = 0;
    int32_t bottom = 0;
};
struct Object {
    int32_t x = 0;
    int32_t y = 0;
    int32_t half_width = 0;
    int32_t half_height = 0;
};

constexpr int32_t max_camera_x(WorldSize world, Viewport view) noexcept {
    return std::max<int32_t>(0, world.width - std::max<int32_t>(1, view.width));
}
constexpr int32_t max_camera_y(WorldSize world, Viewport view) noexcept {
    return std::max<int32_t>(0, world.height - std::max<int32_t>(1, view.height));
}
constexpr Camera clamp_camera(Camera desired, WorldSize world, Viewport view) noexcept {
    return {
        std::clamp(desired.x, 0, max_camera_x(world, view)),
        std::clamp(desired.y, 0, max_camera_y(world, view))
    };
}
constexpr Camera follow_target(int32_t target_x, int32_t target_y,
                               WorldSize world, Viewport view,
                               int32_t lead_x = 0, int32_t lead_y = 0) noexcept {
    const int32_t half_w = std::max<int32_t>(1, view.width) / 2;
    const int32_t half_h = std::max<int32_t>(1, view.height) / 2;
    return clamp_camera({target_x - half_w + lead_x, target_y - half_h + lead_y}, world, view);
}
constexpr Bounds visible_world_bounds(Camera camera, Viewport view,
                                      int32_t margin_x = 0, int32_t margin_y = 0) noexcept {
    return {camera.x - margin_x, camera.y - margin_y,
            camera.x + std::max<int32_t>(1, view.width) + margin_x,
            camera.y + std::max<int32_t>(1, view.height) + margin_y};
}
constexpr bool intersects(const Bounds &b, const Object &o) noexcept {
    return o.x + o.half_width >= b.left && o.x - o.half_width < b.right &&
           o.y + o.half_height >= b.top && o.y - o.half_height < b.bottom;
}
constexpr bool visible(const Object &o, Camera camera, Viewport view) noexcept {
    return intersects(visible_world_bounds(camera, view), o);
}
// Simulation/spawn query is intentionally separate from rendering visibility.
// margin_x should include object activation lead distance, not sprite padding.
constexpr bool in_activation_window(const Object &o, Camera camera, Viewport view,
                                    int32_t margin_x, int32_t margin_y) noexcept {
    return intersects(visible_world_bounds(camera, view, margin_x, margin_y), o);
}

} // namespace native_world
