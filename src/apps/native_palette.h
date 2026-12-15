#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <vector>

// Loads the disassembly's palette collection and per-plane palette assignment
// table. The assignment table has 16 palette IDs followed by 0xffff. Each ID
// selects a four-color palette in the shared collection (matching 2bpp tile
// pixels). RGB444 is decoded in the same channel order as K2GE: R in bits 0-3,
// G in 4-7, B in 8-11.
namespace native_palette {
struct Rgb8 { uint8_t r=0, g=0, b=0; };
using Palette = std::array<Rgb8, 64>; // 16 palette banks * 4 pens

inline std::vector<uint8_t> read_file(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) throw std::runtime_error("cannot open palette resource: " + path.string());
    auto end = in.tellg();
    if (end < 0 || (uint64_t(end) & 1)) throw std::runtime_error("palette resource must contain 16-bit words: " + path.string());
    std::vector<uint8_t> bytes(static_cast<size_t>(end));
    in.seekg(0);
    if (!bytes.empty() && !in.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(bytes.size())))
        throw std::runtime_error("short palette resource read: " + path.string());
    return bytes;
}

inline uint16_t word_at(const std::vector<uint8_t>& bytes, size_t word) {
    const size_t off = word * 2;
    if (off + 1 >= bytes.size()) throw std::out_of_range("palette word outside resource");
    return uint16_t(bytes[off]) | (uint16_t(bytes[off+1]) << 8);
}

inline Palette load_plane(const std::filesystem::path& collection_path,
                          const std::filesystem::path& assignment_path) {
    const auto collection = read_file(collection_path);
    const auto assignments = read_file(assignment_path);
    if (assignments.size() != 34 || word_at(assignments, 16) != 0xffff)
        throw std::runtime_error("plane palette assignment must contain 16 IDs and a final 0xffff terminator: " + assignment_path.string());
    constexpr size_t words_per_palette = 4;
    const size_t collection_words = collection.size()/2;
    Palette out{};
    for (size_t bank=0; bank<16; ++bank) {
        const uint16_t id = word_at(assignments, bank);
        const size_t first = size_t(id) * words_per_palette;
        if (first + words_per_palette > collection_words)
            throw std::runtime_error("plane palette ID exceeds palette collection: " + assignment_path.string());
        for (size_t pen=0; pen<4; ++pen) {
            const uint16_t c = word_at(collection, first+pen);
            auto expand = [](uint16_t n) { const uint8_t v=uint8_t(n & 0x0f); return uint8_t((v<<4)|v); };
            out[bank*4+pen] = {expand(c), expand(c>>4), expand(c>>8)};
        }
    }
    return out;
}
} // namespace native_palette
