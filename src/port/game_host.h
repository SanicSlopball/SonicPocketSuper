// One frame of the game as the player gets it, shared by the SDL frontend and the headless
// runner so that what is tested is what ships.
//
// Each frame:
//   1. Super Sonic: the session sees the buttons (activation filters the jump press, the
//      transformation hang freezes input), the host claims the Super palette lines and holds
//      the player in mid-air while transforming.
//   2. The machine runs one frame (hooks: port/hooks.cpp for Super Sonic, ngpc/wide_sprites,
//      ngpc/drop_dash and ngpc/option_screen from Sonic Pocket Redux).
//   3. Super Sonic after the frame: death ends it, rings drain, the shield is hidden.
//   4. Cheats (session only) are written to work RAM.
//   5. The Super gold/skin pens are forced in the palette for the next frame.
//   6. Picture: the sprite table is matched to its objects (sprite_trace), the level's tile maps
//      are built for a wide view (level_map, wide_levels end fill), the sprite culling and arena
//      tests are told how far the view reaches (wide_sprites), and the frame is pushed to the
//      interpolator, which draws any point between this frame and the last.
#pragma once

#include "ngpc/k2ge_interp.h"
#include "ngpc/level_map.h"
#include "ngpc/machine.h"
#include "ngpc/sprite_trace.h"
#include "port/hooks.h"
#include "super_sonic_host.h"
#include "super_sonic_session.h"

#include <cstdint>
#include <memory>

namespace port {

struct Cheats
{
	bool rings = false;      // 999 rings
	bool lives = false;      // 99 lives
	bool emeralds = false;   // all six Chaos Emeralds
};

class GameHost
{
public:
	explicit GameHost(ngpc::Machine &machine);

	// The shape of the picture (original 160x152, 16:10 or 16:9). A wide one shows the level
	// beyond the screen's edges in levels and centres every other screen with black bars.
	void set_aspect(k2ge_render::Aspect aspect);
	k2ge_render::Aspect aspect() const { return m_aspect; }
	const k2ge_render::View &view() const { return m_view; }
	int width() const { return m_view.width; }

	// Pictures between the game's frames (on by default). Off: render() shows the game's own frames.
	void set_smoothing(bool on) { m_smoothing = on; }
	bool smoothing() const { return m_smoothing; }
	// In-between pictures placed to a quarter pixel (on by default).
	void set_subpixel(bool on);

	// Redux's drop dash (off by default).
	void set_drop_dash(bool on);
	bool drop_dash() const;

	// The Game Option screen's host rows (drop dash, frame rate, aspect). Off by default.
	void set_option_screen(bool on);

	SuperSonicSession &super_session() { return m_super; }
	const SuperSonicSession &super_session() const { return m_super; }
	Cheats cheats;

	// Runs one emulated frame with the buttons as read. Returns the buttons the game was given.
	uint8_t run_frame(uint8_t raw_buttons);

	// The picture `s` (0..1) of the way from the last frame to the next, view().width * 152 pixels.
	void render(double s, uint32_t *out) const;
	// The last frame as the game drew it (no in-between shift), in the current view.
	void render_as_drawn(uint32_t *out) const;

	// What the last frame said about the level (for tools).
	const ngpc::LevelRam &level_ram() const { return m_level_ram; }
	bool in_level() const { return m_in_level; }
	const k2ge_render::WideScene &scene() const { return *m_scene; }
	const ngpc::LevelMap &level_map() const { return m_level_map; }
	const SuperSonicHost &super_host() const { return m_super_host; }
	uint64_t frames_run() const { return m_frames; }
	ngpc::Machine &machine() { return m_machine; }

private:
	void apply_super_shield(uint8_t *ram, bool visual_active);
	void update_super_pens();
	void update_picture();

	ngpc::Machine &m_machine;
	Hooks m_hooks;
	SuperSonicSession m_super;
	SuperSonicHost m_super_host;
	bool m_hidden_shield = false;
	bool m_was_super_visual = false;

	k2ge_render::Aspect m_aspect = k2ge_render::Aspect::Original;
	k2ge_render::View m_view;
	bool m_smoothing = true;
	k2ge_render::Interpolator m_interpolator;
	ngpc::SpriteTrace m_sprite_trace;
	ngpc::LevelMap m_level_map;
	std::unique_ptr<k2ge_render::WideScene> m_scene;
	ngpc::LevelRam m_level_ram;
	bool m_in_level = false;
	bool m_finale = false;
	bool m_pushed = false;
	uint64_t m_frames = 0;
};

} // namespace port
