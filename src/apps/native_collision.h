#pragma once

#include "apps/native_collision_profiles.generated.h"
#include "apps/native_level_data.h"
#include <cstdint>
#include <optional>
#include <stdexcept>

// Data/query layer for the original 8x8 collision masks. Each CollisonDef in
// spa.asm points to two 64-byte masks; these are not 10-sample height profiles.
// Collision response and object movement are intentionally separate/unimplemented.
namespace native_collision {
// Collision bytes are signed in the original TLCS-900 routines: 0x7f is the
// empty/no-collision sentinel, and a set high bit marks the negative surface
// values recognized by BGCollChk1 (AND L,L; JR MI at 0x39C03A). This only
// classifies the byte; the caller's scan/response rules differ by direction.
inline bool is_empty_collision_byte(uint8_t value) noexcept { return value == 0x7f; }
inline bool has_negative_surface_value(uint8_t value) noexcept {
    return value != 0x7f && (value & 0x80u) != 0;
}
inline int16_t signed_collision_value(uint8_t value) noexcept {
    return value < 0x80u ? static_cast<int16_t>(value)
                         : static_cast<int16_t>(static_cast<int>(value) - 256);
}
// Directional predicates observed in the original scan loops. BGCollChk1/3
// take the high-bit-set branch (JR MI); BGCollChk2/4 use signed CP value,0
// followed by JR GT. These predicates intentionally do not implement the
// scan's coordinate stepping, sentinel skip length, or response callbacks.
inline bool is_negative_scan_hit(uint8_t value) noexcept {
    return !is_empty_collision_byte(value) && signed_collision_value(value) < 0;
}
inline bool is_positive_scan_hit(uint8_t value) noexcept {
    return !is_empty_collision_byte(value) && signed_collision_value(value) > 0;
}

// Per-routine scan mechanics confirmed directly from BGCollChk1..4. These
// descriptors intentionally cover only the ordinary per-byte loop step; the
// 0x7f sentinel path skips the remainder of a mask row/column and is handled
// separately by the original routines. Do not use these as a complete physics
// solver or to infer a collision response.
enum class ScanRoutine : uint8_t { HorizontalNegative, HorizontalPositive,
                                   VerticalNegative, VerticalPositive };
struct ScanStep {
    int8_t mask_byte_stride; // byte pointer movement inside the 8x8 mask
    int8_t world_coordinate_stride; // WA (horizontal) or BC (vertical)
    bool (*candidate)(uint8_t) noexcept;
};
inline bool is_valid_scan_routine(ScanRoutine routine) noexcept {
    switch (routine) {
    case ScanRoutine::HorizontalNegative:
    case ScanRoutine::HorizontalPositive:
    case ScanRoutine::VerticalNegative:
    case ScanRoutine::VerticalPositive:
        return true;
    }
    return false;
}
inline ScanStep scan_step(ScanRoutine routine) noexcept {
    switch (routine) {
    case ScanRoutine::HorizontalNegative: return {-1, -1, is_negative_scan_hit}; // BGCollChk1
    case ScanRoutine::HorizontalPositive: return {+1, +1, is_positive_scan_hit}; // BGCollChk2
    case ScanRoutine::VerticalNegative: return {+8, -1, is_negative_scan_hit};    // BGCollChk3
    case ScanRoutine::VerticalPositive: return {-8, +1, is_positive_scan_hit};    // BGCollChk4
    }
    return {0, 0, nullptr};
}

// Bounded scan control-flow model for BGCollChk1..4. A coordinate-aware
// sampler resolves the current tile/mask at every probe, as GetCollDataPtr
// does in the original. Surface-angle lookup and player response remain the
// caller's responsibility.
struct ScanResult {
    bool hit = false;
    int32_t correction = 0;
    int32_t coordinate = 0;
    uint8_t raw_value = 0x7f;
    uint8_t samples = 0;
    uint8_t sentinel_skips = 0;
};
using CollisionByteSampler = uint8_t (*)(void*, int32_t);

inline ScanResult scan_line(ScanRoutine routine, int32_t coordinate, uint8_t count,
                            int32_t direction, void* context,
                            CollisionByteSampler sampler) {
    if (!sampler) throw std::invalid_argument("collision scan requires a sampler");
    if (!is_valid_scan_routine(routine))
        throw std::invalid_argument("invalid collision scan routine");
    const auto step = scan_step(routine);
    if (direction != -1 && direction != 1)
        throw std::invalid_argument("collision scan direction must be -1 or +1");
    if (direction != step.world_coordinate_stride)
        throw std::invalid_argument("collision scan direction does not match routine");
    ScanResult result;
    if (count == 0) return result;
    int32_t remaining = count;
    int32_t accumulated = 0;
    while (remaining > 0) {
        const uint8_t value = sampler(context, coordinate);
        ++result.samples;
        if (is_empty_collision_byte(value)) {
            // H = 7 - (coordinate & 7); the sentinel path skips H+1 probes.
            const int32_t skip = 8 - (coordinate & 7);
            if (remaining <= skip) return result; // original fallback branch
            remaining -= skip;
            coordinate += direction * skip;
            accumulated += step.world_coordinate_stride * skip;
            ++result.sentinel_skips;
            continue;
        }
        if (step.candidate(value)) {
            result.hit = true;
            result.correction = signed_collision_value(value) + accumulated;
            result.coordinate = coordinate;
            result.raw_value = value;
            return result;
        }
        --remaining;
        if (remaining == 0) return result; // original fallback branch
        coordinate += direction;
        accumulated += step.world_coordinate_stride;
    }
    return result;
}

// A scan result is a correction plus its associated surface/angle byte (E in
// the original routines). Two-probe wrappers must select the pair together;
// selecting only HL would silently associate the wrong surface metadata.
struct CollisionCorrection {
    int16_t delta = 0;
    uint8_t surface = 0;
    bool hit = false;
};
enum class ProbeSelection : uint8_t { SmallerCorrection, LargerCorrection };
inline CollisionCorrection select_probe(CollisionCorrection first,
                                         CollisionCorrection second,
                                         ProbeSelection policy) noexcept {
    if (!first.hit) return second;
    if (!second.hit) return first;
    // The original wrappers use inclusive conditions (CP HL,IX; RET GE / LE),
    // so the second probe wins exact ties as well as strictly better values.
    // Keep the surface byte paired with the chosen correction.
    const bool choose_second = policy == ProbeSelection::SmallerCorrection
        ? second.delta <= first.delta : second.delta >= first.delta;
    return choose_second ? second : first;
}

// Reproduce the byte offset computed by GetCollDataPtr at 0x39C026.
// Original bottom-up object coordinates: row = 7-(Y&7), column = 7-(X&7).
inline uint8_t collision_mask_index(uint32_t x_px, uint32_t y_bottom_up_px) noexcept {
    const uint8_t row = static_cast<uint8_t>(7u - (y_bottom_up_px & 7u));
    const uint8_t column = static_cast<uint8_t>(7u - (x_px & 7u));
    return static_cast<uint8_t>(row * 8u + column);
}
inline const native_collision_data::Profile& profile(uint16_t id) {
    if (id >= native_collision_data::profiles.size())
        throw std::out_of_range("collision profile ID outside extracted table");
    return native_collision_data::profiles[id];
}
inline uint8_t mask_byte(const native_collision_data::Profile& p, bool mask_b,
                         uint32_t x_px, uint32_t y_bottom_up_px) noexcept {
    const auto& mask = mask_b ? p.mask_b : p.mask_a;
    return static_cast<uint8_t>(mask[collision_mask_index(x_px, y_bottom_up_px)]);
}

struct TileMaskSample {
    uint16_t tile_id = 0;
    uint16_t profile_id = 0;
    uint8_t mask_index = 0;
    uint8_t value = 0x7f;
    bool vertical_flip = false; // retained as tile metadata; original collision lookup ignores V-flip
    int8_t x_offset = 0;
    int8_t y_offset = 0;
};

// Resolve a tile's collision indirection and exact byte from the selected
// 64-byte mask. TileID2CollVal checks flag bit 7 (H-flip) and selects the second
// 10-byte collision record; it does not mirror the mask index. The routine does
// not check flag bit 6 (V-flip), so collision lookup preserves the same mask and
// index for vertical-flipped tiles. This is original-code behavior, not a guess.
inline TileMaskSample sample_tile(const native_level_data::TileCollisionLookup& lookup,
                                  const native_level_data::TileEntry& tile,
                                  bool mask_b, uint32_t x_px, uint32_t y_bottom_up_px) {
    const uint16_t id = lookup.profile_for_tile(tile.tile_id);
    const auto& p = profile(id);
    const bool selected_mask_b = mask_b != tile.horizontal_flip;
    return {tile.tile_id, id, collision_mask_index(x_px, y_bottom_up_px),
            mask_byte(p, selected_mask_b, x_px, y_bottom_up_px), tile.vertical_flip,
            p.x_offset, p.y_offset};
}

struct WorldCollisionLookup {
    native_level_data::TileEntry tile{};
    uint16_t profile_id = 0;
    uint32_t tile_x = 0;
    uint32_t tile_y_top_down = 0;
    uint8_t pixel_x_in_tile = 0;
    uint8_t pixel_y_in_tile_top_down = 0;
};
inline WorldCollisionLookup lookup_world_pixel(
        const native_level_data::LevelTileLookup& level,
        const native_level_data::TileCollisionLookup& collision,
        uint32_t world_x_px, uint32_t world_y_bottom_up) {
    const uint64_t height_px = uint64_t(level.tile_height()) * 8;
    if (!height_px || world_y_bottom_up >= height_px)
        throw std::out_of_range("world collision Y coordinate outside level");
    const uint32_t y_top_down = static_cast<uint32_t>(height_px - 1 - world_y_bottom_up);
    const auto tile = level.tile_at_world_pixel(world_x_px, world_y_bottom_up);
    const uint16_t id = collision.profile_for_tile(tile.tile_id);
    (void)profile(id);
    return {tile, id, world_x_px / 8, y_top_down / 8,
            static_cast<uint8_t>(world_x_px & 7), static_cast<uint8_t>(y_top_down & 7)};
}

// Complete data lookup from world coordinate to the selected raw collision
// byte. Convert tile-local top-down Y back to the bottom-up within-tile
// coordinate expected by GetCollDataPtr. V-flip is intentionally not applied:
// TileID2CollVal only tests the H-flip flag (bit 7).
inline TileMaskSample lookup_world_mask_pixel(
        const native_level_data::LevelTileLookup& level,
        const native_level_data::TileCollisionLookup& collision,
        uint32_t world_x_px, uint32_t world_y_bottom_up, bool mask_b) {
    const auto world = lookup_world_pixel(level, collision, world_x_px, world_y_bottom_up);
    const uint32_t local_y_bottom_up = 7u - world.pixel_y_in_tile_top_down;
    return sample_tile(collision, world.tile, mask_b,
                       world.pixel_x_in_tile, local_y_bottom_up);
}
} // namespace native_collision
