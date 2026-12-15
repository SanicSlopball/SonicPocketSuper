#pragma once

#include <array>
#include <cstdint>

// Presentation-only gold palette cycle. This is deliberately isolated from
// emulated palette RAM: the live NGPC player palette slot/flash table has not
// been proven from the available generated source, so this is a controlled
// visual approximation rather than a claim of native palette emulation.
namespace super_palette_cycle {

// Each row is shadow, midtone, highlight. Four 6-frame phases provide a warm
// gold -> pale flash -> gold -> deeper amber cycle without changing game state.
inline constexpr std::array<std::array<uint32_t, 3>, 4> kGoldRamps{{
    {{0xffb66a08u, 0xffffbd00u, 0xffffed83u}},
    {{0xffd58a18u, 0xffffe7a0u, 0xffffffffu}},
    {{0xffb66a08u, 0xffffbd00u, 0xffffed83u}},
    {{0xff914f00u, 0xffffaa00u, 0xffffd65au}},
}};

constexpr uint8_t phase(uint64_t frame_number)
{
    return uint8_t((frame_number / 6u) & 3u);
}

constexpr uint8_t shade_from_blue(uint32_t pixel)
{
    const uint8_t blue = uint8_t(pixel & 0xffu);
    return blue < 125 ? 0 : (blue < 185 ? 1 : 2);
}

constexpr uint32_t blue_to_gold(uint32_t original_pixel, uint64_t frame_number)
{
    return kGoldRamps[phase(frame_number)][shade_from_blue(original_pixel)];
}

// Apply the same palette cycle to yellow/gold pixels in the custom sprite art,
// while retaining transparent pixels, outlines, red shoes, skin, and neutral
// highlights. Gold levels are selected from the source pixel's green channel.
constexpr uint32_t flash_gold_asset_pixel(uint32_t pixel, uint64_t frame_number)
{
    if ((pixel >> 24) == 0) return pixel;
    const int r = int((pixel >> 16) & 0xffu);
    const int g = int((pixel >> 8) & 0xffu);
    const int b = int(pixel & 0xffu);
    if (r < 130 || g < 65 || b > 190 || r < g || g < b + 12) return pixel;
    const uint8_t shade = g < 135 ? 0 : (g < 200 ? 1 : 2);
    return kGoldRamps[phase(frame_number)][shade];
}

} // namespace super_palette_cycle
