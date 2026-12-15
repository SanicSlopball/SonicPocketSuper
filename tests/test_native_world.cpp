#include "apps/native_world.h"
#include <cassert>
#include <cstdint>

using namespace native_world;

int main() {
    // Fixed-point conversion must floor correctly for negative world coordinates.
    assert(floor_pixels(from_pixels(17)) == 17);
    assert(floor_pixels(from_pixels(-17)) == -17);
    assert(floor_pixels(-1) == -1);
    assert(floor_pixels(0) == 0);

    const WorldSize world{2048, 512};
    const Viewport native{160, 152};
    const Viewport wide{270, 152};

    // Wider view means the camera advances less before the world edge, and never
    // exposes outside the level. Tiny levels clamp to origin instead of underflow.
    assert(max_camera_x(world, native) == 1888);
    assert(max_camera_x(world, wide) == 1778);
    assert(clamp_camera({-5, -7}, world, wide).x == 0);
    assert(clamp_camera({9999, 9999}, world, wide).x == 1778);
    assert(clamp_camera({9999, 9999}, world, wide).y == 360);
    assert(max_camera_x({100, 100}, wide) == 0);

    // Follow target keeps the player near viewport center and respects bounds.
    const auto mid = follow_target(1000, 200, world, wide);
    assert(mid.x == 865 && mid.y == 124);
    const auto left = follow_target(10, 10, world, wide);
    assert(left.x == 0 && left.y == 0);

    // World-space visibility naturally reveals side objects in 270px mode without
    // moving their coordinates or inferring world position from a VRAM ring.
    const Camera cam{500, 100};
    const Object side_object{680, 130, 4, 4};
    const Object right_side{780, 130, 4, 4};
    assert(!visible(side_object, cam, native));
    assert(visible(side_object, cam, wide));
    assert(!visible(right_side, cam, wide));
    assert(in_activation_window(right_side, cam, wide, 240, 40));
    assert(!in_activation_window({1020, 130, 4, 4}, cam, wide, 240, 40));

    // Intersections include partially visible objects and reject edge-touching
    // objects whose far edge is exactly the exclusive right/bottom boundary.
    assert(visible({770, 130, 6, 4}, cam, wide));
    assert(!visible({770, 130, 0, 4}, cam, wide));
    return 0;
}
