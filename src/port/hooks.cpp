#include "port/hooks.h"
#include "port/runtime.h"
#include "port/super_sprites.h"
#include "cpu/tlcs900/instruction_hook.h"
#include <cstdio>
#include <cstdlib>

namespace port {

namespace {

// Level start: the act gate for Super Sonic is reopened.
constexpr uint32_t kInitLevel = 0x291833;
// Act-end sequence (runs from the moment the end-of-act score card starts): Super Sonic is ended there in every level
// except Chaotic Space (levels 13 and 14), where the game itself keeps Sonic Super.
constexpr uint32_t kActEndSequence = 0x3DB153;

// Super Sonic
constexpr uint32_t kDeathNormal = 0x39A9BF, kDeathDrown = 0x39AA16;
constexpr uint32_t kPlrSprWord = 0x3D3A2C, kPlrSprApply = 0x3D3A51;
constexpr uint32_t kIsPlrAttacking = 0x39D052;
constexpr uint32_t kWalkConverge = 0x399F0D;
constexpr uint32_t kCheckInvinc = 0x39C3AC;
constexpr uint32_t kPlayInvincMusic = 0x39CE5F;
constexpr uint32_t kMonitorReward = 0x39D00B;
constexpr uint32_t kTakeHitGuard = 0x39CB15;

bool gate_debug() { static const bool on = std::getenv("GATEDBG") != nullptr; return on; }

Cpu *as_cpu(tlcs900_device &cpu) { return static_cast<Cpu *>(&cpu); }

void ret(Cpu *c)
{
    c->op_RET();
    c->m_prefetch_clear = true;
}

void on_init_level(tlcs900_device &cpu, void *)
{
    if (gate_debug()) std::fprintf(stderr, "GATE InitLevel level=%u\n", unsigned(as_cpu(cpu)->RDMEM(0x67D2)));
    rt::set_super_activation_blocked(false);
}

void on_act_end(tlcs900_device &cpu, void *)
{
    static const bool keep = std::getenv("SUPERKEEPATACTEND") != nullptr;
    const uint8_t level = uint8_t(as_cpu(cpu)->RDMEM(0x67D2));
    if (gate_debug()) std::fprintf(stderr, "GATE ActEnd level=%u super=%d\n", unsigned(level), rt::super_visual_active() ? 1 : 0);
    if (!keep && level != 13 && level != 14) {
        rt::set_super_activation_blocked(true);
        if (rt::super_visual_active()) rt::request_super_death_deactivation();
    }
}

void on_death(tlcs900_device &, void *)
{
    if (rt::super_visual_active()) rt::request_super_death_deactivation();
}

void on_plr_spr_word(tlcs900_device &cpu, void *) { rt::super_note_player_sprite_word(as_cpu(cpu)); }
void on_plr_spr_apply(tlcs900_device &cpu, void *) { rt::super_apply_player_sprite(as_cpu(cpu)); }

void on_is_plr_attacking(tlcs900_device &cpu, void *)
{
    // Report "attacking" (C=0, carry set) and return, as SCCBR C9 + SRL C9,1 would.
    if (!rt::super_active()) return;
    Cpu *c = as_cpu(cpu);
    *c->get_reg8_current(0xC9) = 1;
    c->m_p2_reg8 = c->get_reg8_current(0xC9);
    c->m_imm1.d = 1;
    c->m_op = 0xEF;
    c->op_SRLBIR();
    ret(c);
}

void on_walk_converge(tlcs900_device &cpu, void *) // Speed Shoes target/acceleration pair
{
    if (!rt::super_active()) return;
    Cpu *c = as_cpu(cpu);
    c->m_xix.w.l = 0x0F00;
    c->m_xix.w.h = 0x0040;
}

void on_check_invinc(tlcs900_device &cpu, void *) { rt::sync_super_invincibility(as_cpu(cpu)); }

void on_play_invinc_music(tlcs900_device &cpu, void *) // no invincibility track while Super
{
    if (rt::super_visual_active()) ret(as_cpu(cpu));
}

void on_monitor_reward(tlcs900_device &cpu, void *) // no Invincibility (3) / Speed Shoes (5) monitors while Super
{
    Cpu *c = as_cpu(cpu);
    const uint8_t kind = *c->get_reg8_current(0xC9);
    if (rt::super_visual_active() && (kind == 3 || kind == 5)) ret(c);
}

void on_take_hit(tlcs900_device &cpu, void *) // Plr_TakeHit: keep the 600-frame timer and skip damage while Super
{
    if (!rt::super_visual_active()) return;
    Cpu *c = as_cpu(cpu);
    c->WRMEMW(0x6746, 0x0258);
    c->m_pc.d = 0x39CBA1;
    c->m_prefetch_clear = true;
}

bool g_installed = false;

} // namespace

void Hooks::install()
{
    (void)m_machine;
    if (g_installed) return; // the hook table is global: once per process
    g_installed = true;
    tlcs900_hook::add(kInitLevel, on_init_level);
    tlcs900_hook::add(kActEndSequence, on_act_end);
    tlcs900_hook::add(kDeathNormal, on_death);
    tlcs900_hook::add(kDeathDrown, on_death);
    tlcs900_hook::add(kPlrSprWord, on_plr_spr_word);
    tlcs900_hook::add(kPlrSprApply, on_plr_spr_apply);
    tlcs900_hook::add(kIsPlrAttacking, on_is_plr_attacking);
    tlcs900_hook::add(kWalkConverge, on_walk_converge);
    tlcs900_hook::add(kCheckInvinc, on_check_invinc);
    tlcs900_hook::add(kPlayInvincMusic, on_play_invinc_music);
    tlcs900_hook::add(kMonitorReward, on_monitor_reward);
    tlcs900_hook::add(kTakeHitGuard, on_take_hit);
}

} // namespace port
