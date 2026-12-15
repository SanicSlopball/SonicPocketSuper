// ROM-driven checks for the Super Sonic sprite substitution tables and centering.
//   test-super-sprites cartridge.ngc
#include "ngpc/machine.h"
#include "port/super_sprites.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>
#include <vector>

static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++failures; std::printf("FAIL %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

int main(int argc, char **argv)
{
    if (argc < 2) return 77;
    std::ifstream f(argv[1], std::ios::binary);
    std::vector<uint8_t> rom((std::istreambuf_iterator<char>(f)), {});
    if (rom.size() != 0x200000) return 77;
    ngpc::Machine m;
    if (!m.load_cartridge(rom).empty()) return 2;
    m.boot();
    Cpu *c = &m.cpu();

    // Run tables (right/left, 128 words each at 0x398F86, 0x399086) hold exactly the
    // spinning-red-wheel frames: every one of them gets a Super pose. Walking tables
    // (0x398D86, 0x398E86) must keep Sonic's own sprites.
    auto collect = [&](uint32_t t0, uint32_t t1) {
        std::set<unsigned> ids;
        for (uint32_t t : {t0, t1})
            for (int i = 0; i < 128; ++i) ids.insert(c->RDMEMW(t + i * 2) & 0x3FFF);
        return ids;
    };
    for (unsigned id : collect(0x398F86, 0x399086)) CHECK(rt::super_pose_for_player_sprite(id) >= 0, "run (wheel) sprite %02X has no Super pose", id);
    for (unsigned id : collect(0x398D86, 0x398E86)) CHECK(rt::super_pose_for_player_sprite(id) < 0, "walking sprite %02X must not be replaced", id);
    for (unsigned id : {0u, 0x09u, 0x0Au, 0x0Bu, 0x0Cu, 0x0Du, 0x12u, 0x13u, 0x14u, 0x15u, 0x16u, 0x3Bu, 0x73u, 0x74u})
        CHECK(rt::super_pose_for_player_sprite(id) < 0, "sprite %02X must not be replaced", id);
    CHECK(rt::super_pose_for_player_sprite(0x0E) == int(rt::SuperPose::FlatA), "0x0E");
    CHECK(rt::super_pose_for_player_sprite(0x2F) == int(rt::SuperPose::Slope22), "0x2F");
    CHECK(rt::super_pose_for_player_sprite(0x37) == int(rt::SuperPose::Slope45), "0x37");
    CHECK(rt::super_pose_for_player_sprite(0x33) == int(rt::SuperPose::Steep), "0x33");

    // r110 orientation: the shoes (second layer, pen 2) of each replacement must point the same way as in Sonic's own
    // frame (within 50 degrees) after the game's mirror flags plus the pose's own toggle. Sonic collections: ROM file
    // offsets the game passes for IDs 0x33-0x36 / 0x2F / 0x37 (traced). r109 drew Steep with the shoes up (60-80 degrees off).
    auto feet_angle = [&](uint16_t body, uint16_t second, uint8_t flags) {
        double sx = 0, sy = 0, ax = 0, ay = 0; int sn = 0, an = 0;
        for (int layer = 0; layer < 2; ++layer) {
            const uint32_t base = 0x200000u + (layer ? second : body);
            const unsigned count = c->RDMEMW(base); uint32_t p = base + 2; unsigned done = 0;
            auto add = [&](unsigned tile, int x, int y) {
                const uint32_t t = 0x200000u + 0xCB34u + tile * 16u;
                for (int row = 0; row < 8; ++row) {
                    const unsigned w = c->RDMEM(t + row * 2) | (unsigned(c->RDMEM(t + row * 2 + 1)) << 8);
                    for (int col = 0; col < 8; ++col) {
                        const unsigned pen = (w >> ((7 - col) * 2)) & 3;
                        if (!pen) continue;
                        ax += x + col; ay += y + row; ++an;
                        if (layer == 1 && pen == 2) { sx += x + col; sy += y + row; ++sn; }
                    }
                }
            };
            while (done < count && done < 64) {
                const unsigned first = c->RDMEMW(p);
                if (first == 0xFFFF) {
                    const unsigned n = c->RDMEMW(p + 2), tile = c->RDMEMW(p + 4);
                    for (unsigned i = 0; i < n; ++i) add(tile + i, int8_t(c->RDMEM(p + 6)), int8_t(c->RDMEM(p + 7)) + int(i) * 8);
                    done += n ? n : 1; p += 8;
                } else { add(first, int8_t(c->RDMEM(p + 2)), int8_t(c->RDMEM(p + 3))); ++done; p += 4; }
            }
        }
        double vx = sx / (sn ? sn : 1) - ax / (an ? an : 1), vy = sy / (sn ? sn : 1) - ay / (an ? an : 1);
        if (flags & 0x80) vx = -vx;
        if (flags & 0x40) vy = -vy;
        return std::atan2(vy, vx) * 180.0 / 3.14159265358979;
    };
    struct { uint16_t body, second; rt::SuperPose pose; uint16_t sbody, ssecond; } cases[] = {
        {0x147C, 0x1570, rt::SuperPose::Steep, 0x6F9A, 0x706E},
        {0x14A2, 0x158A, rt::SuperPose::Steep, 0x6F9A, 0x706E},
        {0x14C8, 0x15A0, rt::SuperPose::Steep, 0x6F9A, 0x706E},
        {0x14EE, 0x15BA, rt::SuperPose::Steep, 0x6F9A, 0x706E},
        {0x13F0, 0x1514, rt::SuperPose::Slope22, 0x6FFC, 0x70AC},
        {0x15D4, 0x1668, rt::SuperPose::Slope45, 0x6FDA, 0x7096},
    };
    for (const auto &k : cases)
        for (uint8_t flags : {uint8_t(0x10), uint8_t(0x90), uint8_t(0x50), uint8_t(0xD0)}) {
            const double o = feet_angle(k.body, k.second, flags);
            const double n = feet_angle(k.sbody, k.ssecond, uint8_t(flags ^ rt::super_pose_mirror_toggle(k.pose)));
            double d = std::fmod(n - o + 540.0, 360.0) - 180.0;
            CHECK(std::fabs(d) <= 50.0, "pose %d flags %02X: shoes point %.0f deg away from Sonic's frame", int(k.pose), flags, d);
        }

    // Centering: after the offset the opaque bounding box must be centred on the
    // object origin (the collision-box centre) for all four mirror combinations.
    for (int p = 0; p < int(rt::SuperPose::Count); ++p) {
        const rt::SuperPoseBounds b = rt::super_pose_bounds(c, rt::SuperPose(p));
        CHECK(b.valid && b.max_x > b.min_x && b.max_y > b.min_y, "pose %d has no pixels", p);
        std::printf("pose %d bounds x[%d,%d) y[%d,%d) size %dx%d\n", p, b.min_x, b.max_x, b.min_y, b.max_y,
                    b.max_x - b.min_x, b.max_y - b.min_y);
        for (uint8_t flags : {uint8_t(0), uint8_t(0x80), uint8_t(0x40), uint8_t(0xC0)}) {
            int dx = 0, dy = 0;
            rt::super_pose_center_offset(b, flags, dx, dy);
            int x0 = b.min_x, x1 = b.max_x, y0 = b.min_y, y1 = b.max_y;
            if (flags & 0x80) { const int t = x0; x0 = -x1; x1 = -t; }
            if (flags & 0x40) { const int t = y0; y0 = -y1; y1 = -t; }
            const int twice_cx = x0 + x1 + 2 * dx, twice_cy = y0 + y1 + 2 * dy;
            CHECK(twice_cx >= -1 && twice_cx <= 1 && twice_cy >= -1 && twice_cy <= 1,
                  "pose %d flags %02X not centred (2cx=%d 2cy=%d)", p, flags, twice_cx, twice_cy);
        }
    }
    std::printf(failures ? "FAILED\n" : "all Super sprite checks passed\n");
    return failures ? 1 : 0;
}
