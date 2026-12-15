// Host-side Super Sonic effects that act on work RAM at frame boundaries:
//  * the 30-frame transformation hang (player object frozen in mid-air),
//  * the Super palette lines (palette collection IDs 0x110 body / 0x112 second layer),
//    claimed through the game's own PalObj_Sprite table so its palette refresh
//    uploads them, plus the Last Utopia transformation flash (0x110 <-> 0x111).
// Work RAM is mapped at 0x4000, so RAM-array offset = address - 0x4000.
#pragma once

#include "port/super_sprites.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>

class SuperSonicHost {
public:
    static constexpr uint32_t PalObjSprite = 0x4D68 - 0x4000; // 16 sprite palette lines, 8 bytes each
    static constexpr uint32_t PlayerX = 0x6719 - 0x4000;      // 16.8 fixed point, 3 bytes
    static constexpr uint32_t PlayerY = 0x671D - 0x4000;      // 16.8 fixed point, 3 bytes
    static constexpr uint32_t PlayerSpeeds = 0x6720 - 0x4000; // ground speed, X velocity, Y velocity
    static constexpr uint16_t BodyPalette = 0x110;
    static constexpr uint16_t FlashPalette = 0x111;
    static constexpr uint16_t SecondPalette = 0x112;

    int body_line() const { return m_body; }
    int second_line() const { return m_second; }
    bool hanging() const { return m_hanging; }

    // Call after SuperSonicSession::begin_frame and before the emulated frame.
    // `transforming` is SuperSonicSession::transforming() sampled at that point.
    void pre_frame(uint8_t *ram, bool super_active, bool transforming, unsigned flash_tick)
    {
        if (!super_active) {
            release_palettes(ram);
            end_hang();
            return;
        }
        // r108: outside the transformation the body line keeps alternating 0x110 (gold) / 0x111 (white) every frame,
        // which is exactly what the game itself does to Super Sonic in the Chaotic Space boss fight (level 13, traced:
        // PalObj_Sprite body entry toggles each frame). SUPERNOCYCLE=1 restores the old steady gold.
        // In normal stages the game refreshes sprite palettes only every second frame, so a per-frame toggle would
        // alias to steady gold there; toggling every 2 frames gives the visible gold/white alternation.
        const bool flash = transforming ? (flash_tick & 1) != 0 : (chaotic_cycle_enabled() && ((flash_tick >> 1) & 1) != 0);
        const uint16_t body_id = flash ? FlashPalette : BodyPalette;
        claim_palettes(ram, body_id);
        rt::set_super_palette_lines(m_body, m_second);
        rt::set_super_transforming(transforming);
        if (transforming) {
            if (!m_hanging) {
                m_hanging = true;
                queue_transform_sfx(ram);
                std::memcpy(m_x, ram + PlayerX, 3);
                std::memcpy(m_y, ram + PlayerY, 3);
            }
            std::memset(ram + PlayerSpeeds, 0, 6);
        } else {
            end_hang();
        }
    }

    // Call after the emulated frame, before the next one begins.
    void post_frame(uint8_t *ram)
    {
        if (!m_hanging) return;
        std::memcpy(ram + PlayerX, m_x, 3);
        std::memcpy(ram + PlayerY, m_y, 3);
        std::memset(ram + PlayerSpeeds, 0, 6);
    }

    void release_palettes(uint8_t *ram)
    {
        for (int line : {m_body, m_second}) {
            if (line < 0) continue;
            uint8_t *e = ram + PalObjSprite + line * 8;
            e[0] = 0xFF; e[1] = 0xFF; e[3] = 0; e[6] = 0; e[7] = 0;
        }
        m_body = m_second = -1;
        rt::set_super_palette_lines(-1, -1);
        rt::set_super_transforming(false);
    }

    // Transformation sound: one of the game's own SFX ids, pushed into the game's 16-byte sound queue
    // (0x69EC, write index 0x69FD) exactly like the game's own calls. SUPER_SFX=hex picks another id, SUPER_SFX=0 = none.
    static uint8_t transform_sfx_id()
    {
        static const int id = [] {
            const char *e = std::getenv("SUPER_SFX");
            return e && *e ? int(std::strtol(e, nullptr, 16)) & 0xFF : int(DefaultTransformSfx);
        }();
        return uint8_t(id);
    }
    static bool chaotic_cycle_enabled()
    {
        static const bool on = std::getenv("SUPERNOCYCLE") == nullptr;
        return on;
    }
    static constexpr uint8_t DefaultTransformSfx = 0x18;

private:
    static void queue_transform_sfx(uint8_t *ram)
    {
        const uint8_t id = transform_sfx_id();
        if (id == 0) return;
        uint8_t &wp = ram[SoundQueueWrite];
        ram[SoundQueue + (wp & 15)] = id;
        wp = uint8_t((wp + 1) & 15);
    }
    static constexpr uint32_t SoundQueue = 0x69EC - 0x4000;      // 16 pending sound ids
    static constexpr uint32_t SoundQueueWrite = 0x69FD - 0x4000; // write index 0..15

    void end_hang()
    {
        m_hanging = false;
        rt::set_super_transforming(false);
    }

    static bool is_free(const uint8_t *e) { return e[6] == 0; }

    int find_free(uint8_t *ram, int skip) const
    {
        for (int line = 15; line >= 0; --line) {
            if (line == skip) continue;
            if (is_free(ram + PalObjSprite + line * 8)) return line;
        }
        return -1;
    }

    void claim_one(uint8_t *ram, int &line, int other, uint16_t id)
    {
        if (line >= 0) {
            uint8_t *e = ram + PalObjSprite + line * 8;
            const bool owned = e[6] != 0 && (e[0] | (e[1] << 8)) != 0xFFFF;
            if (!owned) line = -1; // level change / palette reset dropped our slot
        }
        if (line < 0) line = find_free(ram, other);
        if (line < 0) return;
        uint8_t *e = ram + PalObjSprite + line * 8;
        e[0] = uint8_t(id & 0xFF);
        e[1] = uint8_t(id >> 8);
        e[3] = 0; // no fade
        e[6] = 1; // reference count: keeps the game from reusing this line
        e[7] = 0;
    }

    void claim_palettes(uint8_t *ram, uint16_t body_id)
    {
        claim_one(ram, m_body, m_second, body_id);
        claim_one(ram, m_second, m_body, SecondPalette);
    }

    int m_body = -1;
    int m_second = -1;
    bool m_hanging = false;
    uint8_t m_x[3] = {};
    uint8_t m_y[3] = {};
};
