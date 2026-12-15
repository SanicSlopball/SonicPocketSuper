#include "../ngpc/k2ge.h"
#include <cassert>
#include <cstdint>
#include <iostream>

int main()
{
    k2ge video;
    constexpr int pen = 17;
    const uint32_t addr = 0x0200 + pen * 2;
    video.write(addr, 0x34);
    video.write(addr + 1, 0x02); // RGB444 = 0x234
    video.set_palette_pen_override(pen, 0x0cf);
    assert(video.vram[addr] == 0xcf);
    assert(video.vram[addr + 1] == 0x00);
    // Game-side palette writes update the saved underlying value but the visible
    // palette RAM entry remains overridden until the Super session ends.
    video.write(addr, 0x56);
    video.write(addr + 1, 0x07);
    assert(video.vram[addr] == 0xcf);
    assert(video.vram[addr + 1] == 0x00);
    video.set_palette_pen_override(pen, 0x0df);
    assert(video.vram[addr] == 0xdf);
    assert(video.vram[addr + 1] == 0x00);
    video.clear_palette_pen_override();
    assert(video.vram[addr] == 0x56);
    assert(video.vram[addr + 1] == 0x07);
    {
        // Second slot: skin pen override is independent, restores the game's value.
        constexpr int skin = 21;
        const uint32_t a2 = 0x0200 + skin * 2;
        video.write(a2, 0xcf); video.write(a2 + 1, 0x02);
        video.set_palette_pen_override2(skin, 0x04af);
        assert(video.vram[a2] == 0xaf && video.vram[a2 + 1] == 0x04);
        video.write(a2, 0xcf); video.write(a2 + 1, 0x02);
        assert(video.vram[a2] == 0xaf && video.vram[a2 + 1] == 0x04);
        video.clear_palette_pen_override2();
        assert(video.vram[a2] == 0xcf && video.vram[a2 + 1] == 0x02);
    }
    std::cout << "K2GE_NATIVE_PALETTE_OVERRIDE_PRESERVE_RESTORE_PASS\n";
}
