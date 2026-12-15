#include "apps/native_level_data.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <stdexcept>

using namespace native_level_data;

int main(int argc, char** argv) {
    const auto tmp = std::filesystem::temp_directory_path() / "spa_native_plane_test.bin";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        const unsigned char bytes[] = {0x34, 0x12, 0xCD, 0xAB, 0x01, 0x00, 0xFF, 0x00};
        out.write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
    }
    auto plane = BlockPlane::load(tmp, 2, 2);
    assert(plane.valid() && plane.width == 2 && plane.height == 2);
    assert(plane.at(0, 0) == 0x1234 && plane.at(1, 0) == 0xABCD);
    assert(plane.at(0, 1) == 0x0001 && plane.at(1, 1) == 0x00FF);
    bool out_of_range = false;
    try { (void)plane.at(2, 0); } catch (const std::out_of_range&) { out_of_range = true; }
    assert(out_of_range);
    bool wrong_size = false;
    try { (void)BlockPlane::load(tmp, 3, 2); } catch (const std::runtime_error&) { wrong_size = true; }
    assert(wrong_size);
    std::filesystem::remove(tmp);

    const auto coll_tmp = std::filesystem::temp_directory_path() / "spa_native_collision_test.bin";
    {
        std::ofstream out(coll_tmp, std::ios::binary | std::ios::trunc);
        const unsigned char bytes[] = {0x02, 0x00, 0x09, 0x00, 0xFF, 0xFF};
        out.write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
    }
    auto coll = TileCollisionLookup::load(coll_tmp);
    assert(coll.profile_ids.size() == 2);
    assert(coll.profile_for_tile(0) == 2 && coll.profile_for_tile(1) == 9);
    bool missing_profile = false;
    try { (void)coll.profile_for_tile(2); } catch (const std::out_of_range&) { missing_profile = true; }
    assert(missing_profile);
    std::filesystem::remove(coll_tmp);

    // Verify the original collision coordinate convention: level map rows are
    // top-down, but collision queries pass a bottom-up Y coordinate.
    LevelTileLookup synthetic;
    synthetic.blocks.width = 1;
    synthetic.blocks.height = 2;
    synthetic.blocks.cells = {0, 1};
    synthetic.block_tiles.resize(32);
    for (uint16_t i = 0; i < 32; ++i) synthetic.block_tiles[i] = i;
    // Bottom-up Y=0 maps to the final top-down pixel row (block row 1).
    assert(synthetic.tile_at_world_pixel(0, 0).tile_id == 28);
    // Bottom-up Y=31 is the top pixel of the bottom block; Y=32 crosses
    // into the upper block. Tile IDs encode row-major positions in each block.
    assert(synthetic.tile_at_world_pixel(0, 31).tile_id == 16);
    assert(synthetic.tile_at_world_pixel(0, 32).tile_id == 12);
    assert(synthetic.tile_at_world_pixel(8, 0).tile_id == 29);
    bool bad_world_coord = false;
    try { (void)synthetic.tile_at_world_pixel(0, 64); }
    catch (const std::out_of_range&) { bad_world_coord = true; }
    assert(bad_world_coord);

    if (argc == 2) {
        const auto root = std::filesystem::path(argv[1]) / "level";
        const auto real = BlockPlane::load(root / "1-1_BlkPlane1.bin", 200, 31);
        assert(real.valid() && real.cells.size() == 6200);
        auto level = LevelTileLookup::load(root / "1-1_BlkPlane1.bin", root / "1-1_BlkTileMap.bin", 200, 31);
        auto collisions = TileCollisionLookup::load(root / "1-1_Coll.bin");
        assert(level.tile_width() == 800 && level.tile_height() == 124);
        assert(collisions.profile_ids.size() == 447); // final 0xffff word is the terminator
        // Every decoded tile entry must point into the available 16-byte tile set.
        const size_t tile_count = std::filesystem::file_size(root / "1-1_TileData.bin") / 16;
        for (uint32_t y = 0; y < level.tile_height(); ++y) {
            for (uint32_t x = 0; x < level.tile_width(); ++x) {
                const auto t = level.tile_at(x, y);
                assert(t.tile_id < tile_count);
                assert(t.palette_bank < 16);
                assert(t.tile_id < collisions.profile_ids.size());
            }
        }
        bool bad_tile_coord = false;
        try { (void)level.tile_at(level.tile_width(), 0); } catch (const std::out_of_range&) { bad_tile_coord = true; }
        assert(bad_tile_coord);
    }
    return 0;
}
