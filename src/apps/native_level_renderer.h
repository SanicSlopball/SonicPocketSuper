#pragma once

#include "apps/native_level_data.h"
#include "apps/native_palette.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <vector>

// Native, emulator-independent tile-plane rasterizer. Output pixels are palette
// slots (palette_bank * 4 + 2bpp pen), not RGB colors; mapping the game's plane
// palette list into live RGB444 values is deliberately a separate step.
namespace native_level_renderer {
struct Image8 {
    uint32_t width = 0, height = 0;
    std::vector<uint8_t> pixels;
    bool valid() const noexcept { return width && height && uint64_t(width)*height == pixels.size(); }
    uint8_t at(uint32_t x, uint32_t y) const {
        if (!valid() || x >= width || y >= height) throw std::out_of_range("image coordinate outside viewport");
        return pixels[size_t(y)*width+x];
    }
};

inline std::vector<uint8_t> load_bytes(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary | std::ios::ate);
    if (!in) throw std::runtime_error("cannot open tile data: " + p.string());
    const auto n = in.tellg();
    if (n < 0 || (uint64_t(n) % 16) != 0) throw std::runtime_error("tile data size is not a multiple of 16 bytes: " + p.string());
    std::vector<uint8_t> b(static_cast<size_t>(n)); in.seekg(0);
    if (!b.empty() && !in.read(reinterpret_cast<char*>(b.data()), std::streamsize(b.size()))) throw std::runtime_error("short tile-data read: " + p.string());
    return b;
}

inline uint8_t tile_pen(const uint8_t* pattern, uint32_t x, uint32_t y, bool hflip, bool vflip) noexcept {
    const uint32_t sx = hflip ? 7-x : x, sy = vflip ? 7-y : y;
    const uint16_t row = uint16_t(pattern[sy*2]) | (uint16_t(pattern[sy*2+1]) << 8);
    return uint8_t((row >> ((7-sx)*2)) & 3);
}

inline Image8 render(const native_level_data::LevelTileLookup& level,
                     const std::filesystem::path& tile_data_path,
                     int32_t camera_x, int32_t camera_y,
                     uint32_t viewport_width, uint32_t viewport_height) {
    if (!level.blocks.valid() || viewport_width == 0 || viewport_height == 0 ||
        uint64_t(viewport_width)*viewport_height > SIZE_MAX)
        throw std::invalid_argument("invalid level or viewport dimensions");
    const auto tiles = load_bytes(tile_data_path);
    const size_t tile_count = tiles.size()/16;
    Image8 out{viewport_width, viewport_height, std::vector<uint8_t>(size_t(viewport_width)*viewport_height, 0)};
    for (uint32_t py=0; py<viewport_height; ++py) {
        const int64_t wy = int64_t(camera_y) + py;
        if (wy < 0 || wy >= int64_t(level.tile_height())*8) continue;
        const uint32_t ty = uint32_t(wy)/8, in_y = uint32_t(wy)%8;
        // A tile-map word is shared by eight horizontal pixels. Cache the
        // current word/pattern for this scanline instead of re-reading the
        // block plane and map for every pixel (important for wide viewports).
        uint32_t cached_tx = UINT32_MAX;
        native_level_data::TileEntry cached_entry{};
        const uint8_t* cached_pattern = nullptr;
        for (uint32_t px=0; px<viewport_width; ++px) {
            const int64_t wx = int64_t(camera_x) + px;
            if (wx < 0 || wx >= int64_t(level.tile_width())*8) continue;
            const uint32_t tx = uint32_t(wx)/8, in_x = uint32_t(wx)%8;
            if (tx != cached_tx) {
                cached_entry = level.tile_at(tx, ty);
                if (cached_entry.tile_id >= tile_count)
                    throw std::runtime_error("tile entry references missing pattern data");
                cached_pattern = tiles.data()+size_t(cached_entry.tile_id)*16;
                cached_tx = tx;
            }
            const uint8_t pen = tile_pen(cached_pattern, in_x, in_y,
                                         cached_entry.horizontal_flip, cached_entry.vertical_flip);
            out.pixels[size_t(py)*viewport_width+px] = uint8_t(cached_entry.palette_bank*4 + pen);
        }
    }
    return out;
}

// Convert palette-slot pixels to a portable RGB image. This deliberately
// accepts the palette explicitly: callers must supply the palette mapping for
// the plane being rendered, rather than silently assuming global palette RAM.
struct ImageRgb8 {
    uint32_t width = 0, height = 0;
    std::vector<uint8_t> pixels; // interleaved RGB
    bool valid() const noexcept { return width && height && uint64_t(width)*height*3 == pixels.size(); }
};

inline ImageRgb8 colorize(const Image8& indexed, const native_palette::Palette& palette) {
    if (!indexed.valid()) throw std::invalid_argument("invalid indexed image");
    ImageRgb8 out{indexed.width, indexed.height, std::vector<uint8_t>(indexed.pixels.size()*3)};
    for (size_t i=0; i<indexed.pixels.size(); ++i) {
        const auto slot = indexed.pixels[i];
        if (slot >= palette.size()) throw std::out_of_range("indexed pixel exceeds palette slots");
        out.pixels[i*3] = palette[slot].r;
        out.pixels[i*3+1] = palette[slot].g;
        out.pixels[i*3+2] = palette[slot].b;
    }
    return out;
}

inline void write_ppm(const ImageRgb8& img, const std::filesystem::path& path) {
    if (!img.valid()) throw std::invalid_argument("invalid RGB image");
    std::ofstream out(path, std::ios::binary|std::ios::trunc);
    if (!out) throw std::runtime_error("cannot create image: " + path.string());
    out << "P6\n" << img.width << ' ' << img.height << "\n255\n";
    out.write(reinterpret_cast<const char*>(img.pixels.data()), std::streamsize(img.pixels.size()));
    if (!out) throw std::runtime_error("failed writing RGB image: " + path.string());
}

inline void write_pgm(const Image8& img, const std::filesystem::path& path) {
    if (!img.valid()) throw std::invalid_argument("invalid indexed image");
    std::ofstream out(path, std::ios::binary|std::ios::trunc);
    if (!out) throw std::runtime_error("cannot create image: " + path.string());
    out << "P5\n" << img.width << ' ' << img.height << "\n63\n";
    for (uint8_t v: img.pixels) out.put(char(v));
    if (!out) throw std::runtime_error("failed writing image: " + path.string());
}
} // namespace native_level_renderer
