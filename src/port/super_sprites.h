// Super Sonic player-sprite substitution.
//
// The game submits every player sprite through AddPlayerSprObj (0x3D3A38):
// the caller passes a player-sprite ID (bit 15 selects the second palette
// layer) and the routine looks the ID up in Player_SprList before jumping to
// AddSpriteObject (0x23C224). Two hooks in the recompiled function remember the
// ID (0x3D3A2C) and, just before the final jump (0x3D3A51), swap in a Super
// Sonic sprite collection taken from the Chaotic Space Super Sonic table
// (sprite IDs 0x043C-0x0451). The sprite tile data lives in the ROM-wide sprite
// tile pool, so these sprites work in every level; only palettes need setup
// (done by the host through PalObj_Sprite, see apps/super_sonic_host.h).
#pragma once

#include "ngpc/ngpc_cpu.h"

#include <cstdint>

using Cpu = ngpc_cpu;

namespace rt {

// Pairs of (body layer, second palette layer) sprite-collection ROM offsets.
enum class SuperPose : int {
    FlatA = 0,   // 043C + 043D
    FlatB,       // 043E + 0440
    FlatC,       // 0442 + 044A
    Slope22,     // 0449 + 0451  (replaces the 0x17-0x1E / 0x2F-0x32 art family)
    Slope45,     // 0448 + 0450  (replaces the 0x27-0x2E / 0x37-0x3A art family)
    Steep,       // 0446 + 044E  (replaces the 0x33-0x36 art family; drawn with the V mirror toggled since r110)
    Transform,   // 043F + 0441  (Last Utopia "become Super" pose)
    Count
};

// Which Super pose replaces a Sonic walk/run sprite ID, or -1 when the ID is
// not a walk/run frame. Flat frames cycle through the three flat poses.
int super_pose_for_player_sprite(unsigned id);

// Mirror bits XORed into the game's sprite flags for a pose (r110: 0x40 for Steep, whose Super art faces the
// opposite way to Sonic's 0x33-0x36 art; SUPERSTEEPOLD=1 gives 0).
uint8_t super_pose_mirror_toggle(SuperPose pose);

// Host-owned state. The lines are VDP sprite palette lines (PalObj_Sprite slots)
// that hold palette 0x110 (body) and 0x112 (second layer).
void set_super_transforming(bool transforming);
bool super_transforming();
void set_super_palette_lines(int body_line, int second_line);

// Pose geometry: bounding box of the opaque pixels of both layers, in
// object-relative pixels (x right, y down), before mirroring.
struct SuperPoseBounds {
    int min_x, max_x, min_y, max_y; // max is exclusive
    bool valid;
};
SuperPoseBounds super_pose_bounds(Cpu *c, SuperPose pose);

// Offset that centres a pose's opaque bounding box on the player's collision-box
// centre (the object origin) for the given sprite mirror flags (0x80 = H, 0x40 = V).
void super_pose_center_offset(const SuperPoseBounds &b, uint8_t mirror_flags, int &dx, int &dy);

// Hooks called from the recompiled AddPlayerSprObj.
void super_note_player_sprite_word(Cpu *c);
void super_apply_player_sprite(Cpu *c);

} // namespace rt
