#include "apps/native_collision.h"
#include <cassert>
#include <cstddef>
#include <stdexcept>
int main() {
    using namespace native_collision;
    // Original byte interpretation from BGCollChk1: 0x7f is the empty sentinel,
    // while negative values (high bit set) are surface candidates.
    assert(is_empty_collision_byte(0x7f));
    assert(!has_negative_surface_value(0x7f));
    assert(!has_negative_surface_value(0x00));
    assert(has_negative_surface_value(0x80));
    assert(has_negative_surface_value(0xff));
    assert(signed_collision_value(0x7f) == 127);
    assert(signed_collision_value(0x80) == -128);
    assert(signed_collision_value(0xff) == -1);
    // BGCollChk1/3 negative-surface branch and BGCollChk2/4 signed-positive
    // branch are different; zero and the 0x7f sentinel must not be conflated.
    assert(!is_negative_scan_hit(0x7f));
    assert(!is_negative_scan_hit(0x00));
    assert(is_negative_scan_hit(0x80));
    assert(is_negative_scan_hit(0xff));
    assert(!is_positive_scan_hit(0x00));
    assert(is_positive_scan_hit(0x01));
    assert(is_positive_scan_hit(0x7e));
    assert(!is_positive_scan_hit(0x7f)); // sentinel has signed value +127, but callers test it first
    assert(!is_positive_scan_hit(0x80));
    // Per-byte scan directions match the assembly pointer and coordinate
    // increments. Sentinel row/column skipping is intentionally not abstracted.
    auto step = scan_step(ScanRoutine::HorizontalNegative);
    assert(step.mask_byte_stride == -1 && step.world_coordinate_stride == -1);
    assert(step.candidate(0xff) && !step.candidate(0x01));
    step = scan_step(ScanRoutine::HorizontalPositive);
    assert(step.mask_byte_stride == 1 && step.world_coordinate_stride == 1);
    assert(step.candidate(0x01) && !step.candidate(0xff));
    step = scan_step(ScanRoutine::VerticalNegative);
    assert(step.mask_byte_stride == 8 && step.world_coordinate_stride == -1);
    assert(step.candidate(0x80));
    step = scan_step(ScanRoutine::VerticalPositive);
    assert(step.mask_byte_stride == -8 && step.world_coordinate_stride == 1);
    assert(step.candidate(0x7e) && !step.candidate(0x7f));

    // Bounded scan tests exercise real sentinel skip behavior across tile edges.
    struct Samples { int32_t origin; uint8_t values[24]; } samples{0, {}};
    auto sampler = [](void* opaque, int32_t coordinate) -> uint8_t {
        auto* data = static_cast<Samples*>(opaque);
        const int32_t index = coordinate - data->origin;
        return index < 0 || index >= 24 ? uint8_t{0x7f} : data->values[index];
    };
    for (auto& value : samples.values) value = 0x7f;
    samples.values[0] = 0x7f;
    samples.values[8] = 0x7f;
    samples.values[16] = 0x01;
    auto scan = scan_line(ScanRoutine::HorizontalPositive, 0, 24, 1,
                          &samples, sampler);
    // Starting at tile edge: the first sentinel skips 8 positions, then the
    // next sentinel skips another 8, and the signed hit is reached at x=16.
    assert(scan.hit && scan.coordinate == 16 && scan.raw_value == 0x01);
    assert(scan.samples == 3 && scan.sentinel_skips == 2);
    assert(scan.correction == 17);
    for (auto& value : samples.values) value = 0x7f;
    scan = scan_line(ScanRoutine::HorizontalPositive, 3, 4, 1,
                     &samples, sampler);
    // A sentinel with only four requested samples remaining triggers fallback;
    // the assembly doesn't sample through the rest of that tile.
    assert(!scan.hit && scan.samples == 1 && scan.sentinel_skips == 0);
    samples.values[0] = 0x01;
    scan = scan_line(ScanRoutine::HorizontalPositive, 0, 8, 1,
                     &samples, sampler);
    assert(scan.hit && scan.coordinate == 0 && scan.correction == 1);
    bool bad_direction = false;
    try { (void)scan_line(ScanRoutine::HorizontalPositive, 0, 1, 0, &samples, sampler); }
    catch (const std::invalid_argument&) { bad_direction = true; }
    assert(bad_direction);
    bool mismatched_direction = false;
    try { (void)scan_line(ScanRoutine::HorizontalNegative, 0, 1, 1, &samples, sampler); }
    catch (const std::invalid_argument&) { mismatched_direction = true; }
    assert(mismatched_direction);
    bool invalid_routine = false;
    try { (void)scan_line(static_cast<ScanRoutine>(0xff), 0, 1, 1, &samples, sampler); }
    catch (const std::invalid_argument&) { invalid_routine = true; }
    assert(invalid_routine);

    // Two-probe wrappers carry the chosen correction and surface byte as one
    // result. Missing probes must not mask a valid correction.
    const CollisionCorrection left{3, 0x40, true};
    const CollisionCorrection right{-2, 0x80, true};
    auto chosen = select_probe(left, right, ProbeSelection::SmallerCorrection);
    assert(chosen.hit && chosen.delta == -2 && chosen.surface == 0x80);
    chosen = select_probe(left, right, ProbeSelection::LargerCorrection);
    assert(chosen.hit && chosen.delta == 3 && chosen.surface == 0x40);
    chosen = select_probe(CollisionCorrection{}, right, ProbeSelection::LargerCorrection);
    assert(chosen.hit && chosen.delta == -2 && chosen.surface == 0x80);
    chosen = select_probe(left, CollisionCorrection{}, ProbeSelection::SmallerCorrection);
    assert(chosen.hit && chosen.delta == 3 && chosen.surface == 0x40);
    chosen = select_probe(CollisionCorrection{}, CollisionCorrection{},
                          ProbeSelection::SmallerCorrection);
    assert(!chosen.hit);
    // The original assembly's inclusive GE/LE comparisons choose probe two
    // on equal corrections; surface metadata must follow that same probe.
    chosen = select_probe(CollisionCorrection{4, 0x11, true},
                          CollisionCorrection{4, 0x22, true},
                          ProbeSelection::LargerCorrection);
    assert(chosen.hit && chosen.delta == 4 && chosen.surface == 0x22);
    chosen = select_probe(CollisionCorrection{-4, 0x33, true},
                          CollisionCorrection{-4, 0x44, true},
                          ProbeSelection::SmallerCorrection);
    assert(chosen.hit && chosen.delta == -4 && chosen.surface == 0x44);

    // Exhaustive mapping checks: each coordinate maps to one byte in 8x8 mask.
    assert(collision_mask_index(0, 0) == 63);
    assert(collision_mask_index(7, 7) == 0);
    assert(collision_mask_index(3, 5) == 20);
    assert(collision_mask_index(8, 8) == 63);
    bool seen[64] = {};
    for (uint32_t y = 0; y < 8; ++y) for (uint32_t x = 0; x < 8; ++x) {
        const auto i = collision_mask_index(x, y);
        assert(i < 64 && !seen[i]); seen[i] = true;
    }
    for (bool v : seen) assert(v);

    const auto& flat = profile(0);
    assert(flat.x_offset == 64 && flat.y_offset == 64);
    for (size_t i = 0; i < 64; ++i) {
        assert(flat.mask_a[i] == 0x7f);
        assert(flat.mask_b[i] == 0x7f);
    }
    // Verify tile-to-profile indirection and H-flip pointer selection. The
    // chosen mask byte is indexed with the exact reversed 8x8 calculation.
    native_level_data::TileCollisionLookup lookup;
    lookup.profile_ids = {4};
    native_level_data::TileEntry normal{0, 0, false, false};
    auto q = sample_tile(lookup, normal, false, 7, 0);
    assert(q.tile_id == 0 && q.profile_id == 4 && q.mask_index == 56);
    assert(q.x_offset == 32 && q.y_offset == 32);
    assert(q.value == profile(4).mask_a[56]);
    native_level_data::TileEntry flipped{0, 0, true, true};
    q = sample_tile(lookup, flipped, false, 3, 5);
    assert(q.mask_index == 20 && q.vertical_flip);
    assert(q.value == profile(4).mask_b[20]);
    // TileID2CollVal tests only flag bit 7 for horizontal mirroring. A V-flip
    // flag (bit 6) is preserved as metadata but does not invert collision data.
    const native_level_data::TileEntry vertical_only{0, 0, true, false};
    const auto vertical_sample = sample_tile(lookup, vertical_only, false, 3, 5);
    const auto normal_sample = sample_tile(lookup, normal, false, 3, 5);
    assert(vertical_sample.vertical_flip);
    assert(vertical_sample.mask_index == normal_sample.mask_index);
    assert(vertical_sample.value == normal_sample.value);
    assert(vertical_sample.profile_id == normal_sample.profile_id);
    q = sample_tile(lookup, flipped, true, 7, 0);
    assert(q.value == profile(4).mask_a[56]);
    bool bad_tile = false;
    try { (void)sample_tile(lookup, native_level_data::TileEntry{1,0,false,false}, false, 0, 0); }
    catch (const std::out_of_range&) { bad_tile = true; }
    assert(bad_tile);

    native_level_data::LevelTileLookup level;
    level.blocks.width = 1; level.blocks.height = 1;
    level.blocks.cells.assign(1, 0); level.block_tiles.assign(16, 0);
    auto world = lookup_world_pixel(level, lookup, 9, 0);
    assert(world.profile_id == 4);
    assert(world.tile_x == 1 && world.tile_y_top_down == 3);
    assert(world.pixel_x_in_tile == 1 && world.pixel_y_in_tile_top_down == 7);
    assert(world.tile.tile_id == 0);
    // End-to-end world pixel -> tile -> profile -> mask byte. At world Y=0
    // the bottom row maps to top-down tile row 7, then back to bottom-up local
    // Y=0 for GetCollDataPtr's reversed byte index.
    const auto world_mask = lookup_world_mask_pixel(level, lookup, 9, 0, false);
    assert(world_mask.profile_id == 4 && world_mask.tile_id == 0);
    assert(world_mask.mask_index == collision_mask_index(1, 0));
    assert(world_mask.value == profile(4).mask_a[world_mask.mask_index]);
    bool bad_world = false;
    try { (void)lookup_world_pixel(level, lookup, 0, 32); }
    catch (const std::out_of_range&) { bad_world = true; }
    assert(bad_world);
    bool bad_world_x = false;
    try { (void)lookup_world_pixel(level, lookup, 32, 0); }
    catch (const std::out_of_range&) { bad_world_x = true; }
    assert(bad_world_x);

    // Exercise every pixel in a multi-block synthetic level, including both
    // horizontal-flip states and the top/bottom world-coordinate boundaries.
    native_level_data::LevelTileLookup multi;
    multi.blocks.width = 2; multi.blocks.height = 2;
    multi.blocks.cells = {0, 1, 2, 3};
    multi.block_tiles.resize(4 * 16);
    for (size_t block = 0; block < 4; ++block) {
        for (size_t slot = 0; slot < 16; ++slot) {
            const uint16_t tile_id = static_cast<uint16_t>((block * 16 + slot) % 1);
            const uint16_t flags = ((slot & 1) ? 0x8000 : 0) | ((slot & 2) ? 0x4000 : 0);
            multi.block_tiles[block * 16 + slot] = static_cast<uint16_t>(tile_id | flags);
        }
    }
    for (uint32_t y = 0; y < multi.tile_height() * 8; ++y) {
        for (uint32_t x = 0; x < multi.tile_width() * 8; ++x) {
            const auto sample = lookup_world_mask_pixel(multi, lookup, x, y, false);
            assert(sample.profile_id == 4);
            assert(sample.mask_index < 64);
            const auto world_sample = lookup_world_pixel(multi, lookup, x, y);
            const auto& expected_mask = world_sample.tile.horizontal_flip
                ? profile(4).mask_b : profile(4).mask_a;
            assert(sample.value == expected_mask[sample.mask_index]);
        }
    }

    assert(native_collision_data::profiles.size() == 56);
    bool saw_non_sentinel = false, saw_positive = false;
    for (const auto& p : native_collision_data::profiles) {
        for (int i = 0; i < 64; ++i) for (bool b : {false, true}) {
            const int value = (b ? p.mask_b : p.mask_a)[i];
            saw_non_sentinel |= value != 0x7f;
            saw_positive |= value > 0 && value != 0x7f;
        }
    }
    assert(saw_non_sentinel && saw_positive);
    assert(profile(4).x_offset == 32 && profile(4).y_offset == 32);
    assert(profile(4).mask_a[56] == 0xff);
    assert(profile(4).mask_b[56] == 1);
    assert(profile(22).x_offset == -128 && profile(22).y_offset == -128);
    assert(profile(22).mask_b[0] == 0xf8);
    bool threw = false;
    try { (void)profile(56); } catch (const std::out_of_range&) { threw = true; }
    assert(threw);
}
