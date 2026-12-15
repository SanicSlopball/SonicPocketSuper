// Interpreter hooks: the whole port is "run the original ROM, patch a few places".
// A hook runs just before the instruction at its address executes (cpu/tlcs900/instruction_hook.h,
// shared with the Redux modules: several hooks may sit at one address). Hooks may change
// registers/memory, or redirect the PC (to skip or return early); the interpreter then
// executes whatever is at the new PC. The frontend and the headless runner both install
// these through port::GameHost, so what is tested is what ships.
//
// r112: this table holds Super Sonic and the act gates only. Widescreen (sprite culling,
// object range, arenas, level ends) is ngpc/wide_sprites + ngpc/wide_levels.
#pragma once
#include "ngpc/machine.h"
#include <cstdint>

namespace port {

class Hooks {
public:
    explicit Hooks(ngpc::Machine &machine) : m_machine(machine) {}
    // Registers the hooks (once per process; the hook table is global).
    void install();

private:
    ngpc::Machine &m_machine;
};

} // namespace port
