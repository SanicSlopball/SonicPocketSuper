#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

// Data-only native loader for the disassembly's decoded block-plane files.
// The plane files are little-endian 16-bit block IDs in row-major order.
// This does not emulate K2GE/VRAM and intentionally does not guess how a block
// ID expands into 8x8 tile attributes; that mapping is a separate data layer.
namespace native_level_data {

struct BlockPlane {
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<uint16_t> cells;

    bool valid() const noexcept {
        return width != 0 && height != 0 &&
               uint64_t(width) * uint64_t(height) == cells.size();
    }

    uint16_t at(uint32_t x, uint32_t y) const {
        if (!valid() || x >= width || y >= height)
            throw std::out_of_range("block-plane coordinate outside level");
        return cells[size_t(y) * width + x];
    }

    static BlockPlane load(const std::filesystem::path& path,
                           uint32_t expected_width, uint32_t expected_height) {
        if (!expected_width || !expected_height ||
            uint64_t(expected_width) * expected_height >
                std::numeric_limits<size_t>::max() / sizeof(uint16_t))
            throw std::invalid_argument("invalid block-plane dimensions");
        std::ifstream in(path, std::ios::binary | std::ios::ate);
        if (!in) throw std::runtime_error("cannot open block plane: " + path.string());
        const auto end = in.tellg();
        const uint64_t expected_bytes = uint64_t(expected_width) * expected_height * 2;
        if (end < 0 || uint64_t(end) != expected_bytes)
            throw std::runtime_error("block-plane size mismatch: " + path.string());
        in.seekg(0);
        std::vector<uint8_t> raw(static_cast<size_t>(expected_bytes), uint8_t{});
        if (!in.read(reinterpret_cast<char*>(raw.data()), std::streamsize(raw.size())))
            throw std::runtime_error("short read from block plane: " + path.string());
        BlockPlane out;
        out.width = expected_width;
        out.height = expected_height;
        out.cells.resize(size_t(expected_width) * expected_height);
        for (size_t i = 0; i < out.cells.size(); ++i)
            out.cells[i] = static_cast<uint16_t>(uint16_t(raw[i * 2]) | (uint16_t(raw[i * 2 + 1]) << 8));
        return out;
    }
};


// Tile collision file: one little-endian collision-profile ID per tile
// pattern, terminated by 0xffff. The profile geometry itself lives in the
// game's shared CollisionData table; this loader preserves the indirection
// without pretending those profile shapes have already been ported.
struct TileCollisionLookup {
    std::vector<uint16_t> profile_ids;

    static TileCollisionLookup load(const std::filesystem::path& path) {
        std::ifstream in(path, std::ios::binary | std::ios::ate);
        if (!in) throw std::runtime_error("cannot open tile collision data: " + path.string());
        const auto end = in.tellg();
        if (end < 2 || (uint64_t(end) % 2) != 0)
            throw std::runtime_error("tile collision data must contain aligned words: " + path.string());
        in.seekg(0);
        std::vector<uint8_t> raw(static_cast<size_t>(end));
        if (!in.read(reinterpret_cast<char*>(raw.data()), std::streamsize(raw.size())))
            throw std::runtime_error("short read from tile collision data: " + path.string());
        TileCollisionLookup out;
        bool terminated = false;
        for (size_t i = 0; i < raw.size(); i += 2) {
            const uint16_t value = uint16_t(raw[i]) | (uint16_t(raw[i + 1]) << 8);
            if (value == 0xffff) {
                if (i + 2 != raw.size())
                    throw std::runtime_error("bytes follow tile collision terminator: " + path.string());
                terminated = true;
                break;
            }
            out.profile_ids.push_back(value);
        }
        if (!terminated) throw std::runtime_error("missing tile collision terminator: " + path.string());
        return out;
    }

    uint16_t profile_for_tile(uint16_t tile_id) const {
        if (tile_id >= profile_ids.size())
            throw std::out_of_range("tile ID has no collision profile");
        return profile_ids[tile_id];
    }
};

struct TileEntry {
    uint16_t tile_id = 0;
    uint8_t palette_bank = 0;
    bool vertical_flip = false;
    bool horizontal_flip = false;
};

// Each 32x32 block is 4x4 8x8 tile-map words (16 little-endian words).
// Word semantics are taken from the reference K2GE renderer: tile ID bits 0-8,
// palette-bank bits 9-12, vertical flip bit 14, horizontal flip bit 15.
struct LevelTileLookup {
    BlockPlane blocks;
    std::vector<uint16_t> block_tiles;

    static LevelTileLookup load(const std::filesystem::path& plane_path,
                                const std::filesystem::path& tile_map_path,
                                uint32_t width_blocks, uint32_t height_blocks) {
        LevelTileLookup level;
        level.blocks = BlockPlane::load(plane_path, width_blocks, height_blocks);
        std::ifstream in(tile_map_path, std::ios::binary | std::ios::ate);
        if (!in) throw std::runtime_error("cannot open block tile map: " + tile_map_path.string());
        const auto end = in.tellg();
        if (end < 0 || (uint64_t(end) % 32) != 0)
            throw std::runtime_error("block tile map size is not a multiple of 32 bytes: " + tile_map_path.string());
        in.seekg(0);
        std::vector<uint8_t> raw(static_cast<size_t>(end), uint8_t{});
        if (!in.read(reinterpret_cast<char*>(raw.data()), std::streamsize(raw.size())))
            throw std::runtime_error("short read from block tile map: " + tile_map_path.string());
        level.block_tiles.resize(raw.size() / 2);
        for (size_t i = 0; i < level.block_tiles.size(); ++i)
            level.block_tiles[i] = static_cast<uint16_t>(uint16_t(raw[i * 2]) | (uint16_t(raw[i * 2 + 1]) << 8));
        for (const auto id : level.blocks.cells) {
            if (size_t(id) >= level.block_tiles.size() / 16)
                throw std::runtime_error("block plane references missing block definition: " + plane_path.string());
        }
        return level;
    }

    uint32_t tile_width() const noexcept { return blocks.width * 4; }
    uint32_t tile_height() const noexcept { return blocks.height * 4; }

    TileEntry tile_at(uint32_t tile_x, uint32_t tile_y) const {
        if (!blocks.valid() || tile_x >= tile_width() || tile_y >= tile_height())
            throw std::out_of_range("tile coordinate outside level");
        const uint32_t bx = tile_x / 4, by = tile_y / 4;
        const uint16_t block_id = blocks.at(bx, by);
        const size_t slot = size_t(block_id) * 16 + size_t(tile_y % 4) * 4 + (tile_x % 4);
        const uint16_t word = block_tiles.at(slot);
        return {static_cast<uint16_t>(word & 0x01ff),
                static_cast<uint8_t>((word & 0x1e00) >> 9),
                (word & 0x4000) != 0,
                (word & 0x8000) != 0};
    }


    // Resolve a world pixel coordinate using the original GetCollValue /
    // GetLevelTileXY convention. X is left-to-right; collision callers provide
    // Y bottom-up, while the decoded level planes are stored top-down. The
    // original routine converts Y with level_height_px - 1 - y before
    // selecting a 32px block and its 8px tile. This returns tile attributes,
    // not a collision height or player response.
    TileEntry tile_at_world_pixel(uint32_t world_x_px, uint32_t world_y_bottom_up) const {
        if (!blocks.valid())
            throw std::logic_error("cannot query an invalid level block plane");
        const uint64_t width_px = uint64_t(tile_width()) * 8;
        const uint64_t height_px = uint64_t(tile_height()) * 8;
        if (world_x_px >= width_px || world_y_bottom_up >= height_px)
            throw std::out_of_range("world pixel coordinate outside level");
        const uint32_t top_down_y_px = static_cast<uint32_t>(height_px - 1 - world_y_bottom_up);
        return tile_at(world_x_px / 8, top_down_y_px / 8);
    }
};

} // namespace native_level_data
