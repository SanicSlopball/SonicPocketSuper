#include "port/runtime.h"

namespace rt {

// The game has one playable player task at 0x6708. Preserve its pre-Super invincibility
// state exactly, then restore only the timer and bit 6 so other task flags stay untouched.
static bool g_snapshot_valid = false;
static uint16_t g_saved_timer = 0;
static bool g_saved_flag = false;

void sync_super_invincibility(Cpu *c)
{
    if (!c) return;
    constexpr uint32_t player_task = 0x6708;
    constexpr uint32_t invinc_timer = player_task + 0x3E; // 0x6746
    constexpr uint32_t task_flags = player_task + 0x0B;   // bit 6 is native invincibility
    constexpr uint8_t invinc_bit = 0x40;
    const bool active = super_active();
    uint8_t flags = c->RDMEM(task_flags);
    if (active) {
        if (!g_snapshot_valid) {
            g_saved_timer = c->RDMEMW(invinc_timer);
            g_saved_flag = (flags & invinc_bit) != 0;
            g_snapshot_valid = true;
        }
        // CheckInvinc runs on the normal player update cadence. Keep the
        // pre-Super timer's remaining duration advancing in parallel so a
        // power-up that was already active is not accidentally paused by Super.
        if (g_saved_timer > 0)
            --g_saved_timer;
        c->WRMEMW(invinc_timer, 0x0258);
        c->WRMEM(task_flags, uint8_t(flags | invinc_bit));
    } else if (g_snapshot_valid) {
        c->WRMEMW(invinc_timer, g_saved_timer);
        flags = c->RDMEM(task_flags);
        flags = g_saved_flag ? uint8_t(flags | invinc_bit) : uint8_t(flags & ~invinc_bit);
        c->WRMEM(task_flags, flags);
        g_snapshot_valid = false;
        g_saved_timer = 0;
        g_saved_flag = false;
    }
}


} // namespace rt
