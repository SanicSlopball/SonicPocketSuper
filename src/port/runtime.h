// Shared state between the emulator hooks (src/port/hooks.cpp) and the frontend.
// Header-only; everything lives in namespace rt so the Super Sonic modules keep their API.
#pragma once
#include "ngpc/ngpc_cpu.h"
#include <atomic>
#include <cstdint>

using Cpu = ngpc_cpu;

namespace rt {

// ---- Super Sonic (frontend-owned session state, read by hooks) ----
inline std::atomic_bool g_super_active{false};
inline std::atomic_bool g_super_visual_active{false};
inline std::atomic_bool g_super_death_pending{false};
inline void set_super_active(bool v) { g_super_active.store(v, std::memory_order_release); }
inline bool super_active() { return g_super_active.load(std::memory_order_acquire); }
inline void set_super_visual_active(bool v) { g_super_visual_active.store(v, std::memory_order_release); }
inline bool super_visual_active() { return g_super_visual_active.load(std::memory_order_acquire); }
inline void request_super_death_deactivation() { g_super_death_pending.store(true, std::memory_order_release); }
// Set when the end-of-act sequence starts (not in Chaotic Space); cleared when the next level/act starts.
// While set, the Super transformation cannot be (re)started, so the score card always shows normal Sonic.
inline std::atomic_bool g_super_blocked{false};
inline void set_super_activation_blocked(bool v) { g_super_blocked.store(v, std::memory_order_release); }
inline bool super_activation_blocked() { return g_super_blocked.load(std::memory_order_acquire); }
inline bool take_super_death_deactivation() { return g_super_death_pending.exchange(false, std::memory_order_acq_rel); }
// Keeps the game's native invincibility timer/flag in step with the Super session.
void sync_super_invincibility(Cpu *c);

// Widescreen, frame interpolation and the drop dash live in src/ngpc (wide_sprites, level_map,
// k2ge_interp, drop_dash: from Sonic Pocket Redux) and are driven by port/game_host.h.

} // namespace rt
