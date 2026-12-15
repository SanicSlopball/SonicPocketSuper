#include "port/super_sprites.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include "port/runtime.h"

#include <atomic>

namespace rt {

namespace {

// ROM is mapped at 0x200000; sprite collections are addressed by file offset.
constexpr uint32_t RomBase = 0x200000;
constexpr uint32_t SpriteTilePool = RomBase + 0x00CB34; // 16 bytes per 8x8 2bpp tile
constexpr uint32_t CurPlayerChr = 0x67B1;               // 0 = Sonic

struct PoseRom { uint16_t body; uint16_t second; };
constexpr PoseRom kPoseRom[int(SuperPose::Count)] = {
    {0x6E7A, 0x6E9C}, // 043C + 043D
    {0x6EAE, 0x6EEE}, // 043E + 0440
    {0x6F1A, 0x701A}, // 0442 + 044A
    {0x6FFC, 0x70AC}, // 0449 + 0451
    {0x6FDA, 0x7096}, // 0448 + 0450
    {0x6F9A, 0x706E}, // 0446 + 044E  (drawn with the vertical mirror toggled, see super_apply_player_sprite)
    {0x6ED0, 0x6F00}, // 043F + 0441
};
PoseRom pose_rom(int pose) { return kPoseRom[pose]; }

} // namespace

uint8_t super_pose_mirror_toggle(SuperPose pose)
{
    static const bool steep_old = std::getenv("SUPERSTEEPOLD") != nullptr;
    return (pose == SuperPose::Steep && !steep_old) ? uint8_t(0x40) : uint8_t(0);
}

namespace {

std::atomic_bool g_transforming{false};
std::atomic_int g_body_line{-1};
std::atomic_int g_second_line{-1};
uint16_t g_pending_word = 0; // game thread only

SuperPoseBounds g_bounds[int(SuperPose::Count)];

int8_t s8(uint8_t v) { return int8_t(v); }

// Accumulates the opaque-pixel bounds of one sprite collection.
void accumulate(Cpu *c, uint16_t offset, SuperPoseBounds &b)
{
    const uint32_t base = RomBase + offset;
    const unsigned count = c->RDMEMW(base);
    uint32_t p = base + 2;
    unsigned done = 0;
    auto add_tile = [&](unsigned tile, int x, int y) {
        const uint32_t t = SpriteTilePool + tile * 16u;
        int lo_x = 8, hi_x = -1, lo_y = 8, hi_y = -1;
        for (int row = 0; row < 8; ++row) {
            const unsigned w = c->RDMEM(t + row * 2) | (unsigned(c->RDMEM(t + row * 2 + 1)) << 8);
            for (int col = 0; col < 8; ++col) {
                if (((w >> ((7 - col) * 2)) & 3) == 0) continue;
                if (col < lo_x) lo_x = col;
                if (col > hi_x) hi_x = col;
                if (row < lo_y) lo_y = row;
                if (row > hi_y) hi_y = row;
            }
        }
        if (hi_x < 0) return;
        const int x0 = x + lo_x, x1 = x + hi_x + 1, y0 = y + lo_y, y1 = y + hi_y + 1;
        if (!b.valid) { b.min_x = x0; b.max_x = x1; b.min_y = y0; b.max_y = y1; b.valid = true; return; }
        if (x0 < b.min_x) b.min_x = x0;
        if (x1 > b.max_x) b.max_x = x1;
        if (y0 < b.min_y) b.min_y = y0;
        if (y1 > b.max_y) b.max_y = y1;
    };
    while (done < count && done < 64) {
        const unsigned first = c->RDMEMW(p);
        if (first == 0xFFFF) {
            const unsigned n = c->RDMEMW(p + 2);
            const unsigned tile = c->RDMEMW(p + 4);
            const int x = s8(c->RDMEM(p + 6)), y = s8(c->RDMEM(p + 7));
            for (unsigned i = 0; i < n; ++i) add_tile(tile + i, x, y + int(i) * 8);
            done += n ? n : 1;
            p += 8;
        } else {
            add_tile(first, s8(c->RDMEM(p + 2)), s8(c->RDMEM(p + 3)));
            ++done;
            p += 4;
        }
    }
}

int floor_div2(int v) { return v >= 0 ? v / 2 : -((-v + 1) / 2); }

} // namespace

void set_super_transforming(bool transforming) { g_transforming.store(transforming, std::memory_order_release); }
bool super_transforming() { return g_transforming.load(std::memory_order_acquire); }
void set_super_palette_lines(int body_line, int second_line)
{
    g_body_line.store(body_line, std::memory_order_release);
    g_second_line.store(second_line, std::memory_order_release);
}

int super_pose_for_player_sprite(unsigned id)
{
    constexpr int flat[4] = {int(SuperPose::FlatA), int(SuperPose::FlatB), int(SuperPose::FlatC), int(SuperPose::FlatB)};
    // Only the "spinning red wheel" run frames are replaced. Walking/jogging frames
    // (0x00-0x0B) and the run-up-slope walking frames (0x17-0x2E) keep Sonic's normal
    // art, so he walks first and floats once the legs turn into the wheel.
    if (id >= 0x0E && id <= 0x11) return flat[(id - 0x0E) & 3];  // wheel, flat ground
    if (id >= 0x2F && id <= 0x32) return int(SuperPose::Slope22); // wheel, shallow slope
    if (id >= 0x37 && id <= 0x3A) return int(SuperPose::Slope45); // wheel, 45 degrees
    if (id >= 0x33 && id <= 0x36) return int(SuperPose::Steep);   // wheel, steep/loop
    return -1;
}

SuperPoseBounds super_pose_bounds(Cpu *c, SuperPose pose)
{
    SuperPoseBounds &b = g_bounds[int(pose)];
    if (!b.valid) {
        accumulate(c, pose_rom(int(pose)).body, b);
        accumulate(c, pose_rom(int(pose)).second, b);
    }
    return b;
}

void super_pose_center_offset(const SuperPoseBounds &b, uint8_t mirror_flags, int &dx, int &dy)
{
    dx = dy = 0;
    if (!b.valid) return;
    int x0 = b.min_x, x1 = b.max_x, y0 = b.min_y, y1 = b.max_y;
    if (mirror_flags & 0x80) { const int t = x0; x0 = -x1; x1 = -t; } // CopySprites: x -> -(x + 8)
    if (mirror_flags & 0x40) { const int t = y0; y0 = -y1; y1 = -t; }
    dx = -floor_div2(x0 + x1);
    dy = -floor_div2(y0 + y1);
}

void super_note_player_sprite_word(Cpu *c)
{
    g_pending_word = c->m_xhl[c->m_regbank].w.l;
}

void super_apply_player_sprite(Cpu *c)
{
    if (!super_visual_active()) return;
    if (c->RDMEM(CurPlayerChr) != 0) return; // Sonic only
    const int body_line = g_body_line.load(std::memory_order_acquire);
    const int second_line = g_second_line.load(std::memory_order_acquire);
    if (body_line < 0 || second_line < 0) return;

    const unsigned id = g_pending_word & 0x3FFF;
    const bool second_layer = (g_pending_word & 0x8000) != 0;
    const int pose = super_transforming() ? int(SuperPose::Transform) : super_pose_for_player_sprite(id);
    static const bool keep_art = std::getenv("SUPERKEEPSONICART") != nullptr; // diagnostic: Sonic's own art
    if (keep_art && pose >= 0 && !super_transforming()) return;
    if (pose < 0) {
        // r109: every other Sonic frame (standing, walking, ball, spring, hurt, ...) keeps its own art but is drawn with
        // the Super palette lines, so the gold/white flash covers all of Super Sonic's frames. The pen layouts match
        // (traced: Sonic body 0fff/0f55/0000 vs Super 0fff/00df/0000, second layer skin/red/dark in the same order).
        static const bool keep_blue = std::getenv("SUPERNORECOLOR") != nullptr;
        if (!keep_blue) c->m_xwa[c->m_regbank].b.h = uint8_t(second_layer ? second_line : body_line);
        return;
    }

    auto &wa = c->m_xwa[c->m_regbank];
    auto &hl = c->m_xhl[c->m_regbank];
    const uint8_t flags = wa.b.l; // sprite flags: 0x80 mirror H, 0x40 mirror V
    // Transformation pose is never mirrored: it is an upright standing pose.
    uint8_t mirror = super_transforming() ? uint8_t(0) : uint8_t(flags & 0xC0);
    if (super_transforming()) wa.b.l = uint8_t(flags & ~0xC0);
    // r110: Sonic's own 0x33-0x36 art faces the opposite way to the Super art (the game draws it H-mirrored while
    // running right). With the same flags, Super pose 0446 (a 135-degree frame) came out on his head on loops and steep
    // slopes. Toggling the vertical mirror gives the matching angle and keeps the left/right facing.
    // Traced in level 3 (frames 2462-2468): Sonic art feet down-left/head up-right; r109 feet up; r110 matches.
    // SUPERSTEEPOLD=1 = r109 behaviour.
    if (!super_transforming()) {
        const uint8_t toggle = super_pose_mirror_toggle(SuperPose(pose));
        mirror ^= toggle;
        wa.b.l = uint8_t(wa.b.l ^ toggle);
    }

    if (static std::FILE *plog = std::getenv("SUPERPOSELOG") ? (std::string(std::getenv("SUPERPOSELOG")) == "-" ? stderr : std::fopen(std::getenv("SUPERPOSELOG"), "w")) : nullptr; plog)
        std::fprintf(plog, "%02x %d %02x %04x %d xv=%d yv=%d ang=%02x\n", id, int(second_layer), flags, hl.w.l, pose, int16_t(c->RDMEMW(0x6722)), int16_t(c->RDMEMW(0x6724)), c->RDMEM(0x6718)), std::fflush(plog);
    const SuperPoseBounds b = super_pose_bounds(c, SuperPose(pose));
    int dx = 0, dy = 0;
    super_pose_center_offset(b, mirror, dx, dy);

    hl.w.l = second_layer ? pose_rom(pose).second : pose_rom(pose).body;
    wa.b.h = uint8_t(second_layer ? second_line : body_line);
    c->m_xix.w.l = uint16_t(c->m_xix.w.l + dx);
    c->m_xiy.w.l = uint16_t(c->m_xiy.w.l + dy);
}

} // namespace rt
