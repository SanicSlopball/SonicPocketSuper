#include "port/game_host.h"

#include "ngpc/drop_dash.h"
#include "ngpc/hook_call.h"
#include "ngpc/option_screen.h"
#include "ngpc/wide_levels.h"
#include "ngpc/wide_sprites.h"
#include "port/runtime.h"

#include <algorithm>
#include <array>
#include <cstring>

namespace port {

namespace {

// Work RAM is mapped at 0x4000: these are offsets into Machine::work_ram().
constexpr uint32_t PLAYER_FLAGS = 0x6713 - 0x4000;   // bit 1: airborne, bit 5: shield
constexpr uint32_t RINGS = 0x67A8 - 0x4000;          // word
constexpr uint32_t LIVES = 0x67AF - 0x4000;
constexpr uint32_t EMERALDS = 0x6A64 - 0x4000;       // six bits
constexpr uint8_t SHIELD_FLAG = 0x20;

unsigned rings_of(const uint8_t *ram) { return unsigned(ram[RINGS]) | (unsigned(ram[RINGS + 1]) << 8); }

void set_rings(uint8_t *ram, unsigned rings)
{
	ram[RINGS] = uint8_t(rings & 0xff);
	ram[RINGS + 1] = uint8_t((rings >> 8) & 0xff);
}

// Sonic's normal cream/tan skin pen (face and chest) is RGB444 0x2cf. Find the live pen of that
// exact colour under his sprite pixels, from the native frame's sprite pen record.
int find_sonic_skin_pen(const k2ge &video)
{
	constexpr int W = k2ge::SCREEN_WIDTH, H = k2ge::SCREEN_HEIGHT;
	std::array<unsigned, 64> counts{};
	const int center = W / 3;
	for (int y = 18; y < H - 2; ++y)
		for (int x = std::max(0, center - 28); x <= std::min(W - 1, center + 28); ++x)
		{
			const size_t at = size_t(y) * W + x;
			if (!video.sprite_mask[at]) continue;
			const uint8_t pen = video.sprite_pen_mask[at];
			if (pen >= counts.size()) continue;
			const uint16_t rgb = uint16_t(video.vram[0x200 + pen * 2] | (uint16_t(video.vram[0x201 + pen * 2] & 0x0f) << 8));
			if (rgb == 0x02cf) ++counts[pen];
		}
	int best = -1;
	unsigned best_count = 0;
	for (int pen = 0; pen < int(counts.size()); ++pen)
		if (counts[pen] > best_count) { best_count = counts[pen]; best = pen; }
	return best_count >= 2 ? best : -1;
}

// The single live blue pen of Sonic's sprite pixels (discovered from the sprite pen record).
int find_sonic_blue_pen(const k2ge &video)
{
	constexpr int W = k2ge::SCREEN_WIDTH, H = k2ge::SCREEN_HEIGHT;
	std::array<unsigned, 64> counts{};
	const int center = W / 3;
	for (int y = 18; y < H - 2; ++y)
		for (int x = std::max(0, center - 28); x <= std::min(W - 1, center + 28); ++x)
		{
			const size_t at = size_t(y) * W + x;
			if (!video.sprite_mask[at]) continue;
			const uint8_t pen = video.sprite_pen_mask[at];
			if (pen >= counts.size()) continue;
			const uint16_t rgb = uint16_t(video.vram[0x200 + pen * 2] | (uint16_t(video.vram[0x201 + pen * 2]) << 8));
			const int r = rgb & 0x0f, g = (rgb >> 4) & 0x0f, b = (rgb >> 8) & 0x0f;
			if (b >= 6 && b > r && b > g) ++counts[pen];
		}
	int best = -1;
	unsigned best_count = 0;
	for (int pen = 0; pen < int(counts.size()); ++pen)
		if (counts[pen] > best_count) { best_count = counts[pen]; best = pen; }
	return best_count >= 4 ? best : -1;
}

// RGB444 gold for the Super body pen, alternating every 6 frames.
uint16_t super_gold(uint64_t frame) { return ((frame / 6u) & 1u) ? 0x00df : 0x00cf; }

} // namespace

GameHost::GameHost(ngpc::Machine &machine)
	: m_machine(machine), m_hooks(machine), m_view(k2ge_render::aspect_view(k2ge_render::Aspect::Original)),
	  m_interpolator(m_view), m_sprite_trace(machine), m_level_map(machine.cartridge()),
	  m_scene(std::make_unique<k2ge_render::WideScene>())
{
	m_hooks.install();
	// Hooks that call the game's PlaySound (drop dash, option rows) send the interpreter there.
	ngpc::set_hook_redirect(ngpc::redirect_interpreted);
	set_aspect(k2ge_render::Aspect::Original);
}

void GameHost::set_aspect(k2ge_render::Aspect aspect)
{
	m_aspect = aspect;
	m_view = k2ge_render::aspect_view(aspect);
	m_interpolator.set_view(m_view);
	ngpc::set_wide_sprite_margin((m_view.width - 160 + 1) / 2);
	if (m_view.width == 160)
		ngpc::extend_level_ends(m_machine, ngpc::LevelRam(), false);   // the cartridge as it was made
}

void GameHost::set_subpixel(bool on) { m_interpolator.set_subpixel(on); }

void GameHost::set_drop_dash(bool on) { ngpc::set_drop_dash(on); }
bool GameHost::drop_dash() const { return ngpc::drop_dash_enabled(); }

void GameHost::set_option_screen(bool on) { ngpc::set_option_screen(on); }

void GameHost::apply_super_shield(uint8_t *ram, bool visual_active)
{
	// The shield is hidden while Super and given back afterwards.
	if (visual_active)
	{
		if (!m_was_super_visual)
			m_hidden_shield = (ram[PLAYER_FLAGS] & SHIELD_FLAG) != 0;
		if (ram[PLAYER_FLAGS] & SHIELD_FLAG)
			m_hidden_shield = true;
		ram[PLAYER_FLAGS] &= uint8_t(~SHIELD_FLAG);
	}
	else if (m_was_super_visual)
	{
		if (m_hidden_shield)
			ram[PLAYER_FLAGS] |= SHIELD_FLAG;
		m_hidden_shield = false;
	}
	m_was_super_visual = visual_active;
}

uint8_t GameHost::run_frame(uint8_t raw_buttons)
{
	uint8_t *ram = m_machine.work_ram();

	// ---- Super Sonic, before the frame ----
	const bool airborne = (ram[PLAYER_FLAGS] & 0x02) != 0;
	const bool activated = m_super.begin_frame(raw_buttons, airborne && !rt::super_activation_blocked(), rings_of(ram));
	const bool hang = m_super.transforming();
	// Gameplay effects begin only after the transformation; the colours at once.
	rt::set_super_active(m_super.active && m_super.transform_frames == 0);
	rt::set_super_visual_active(m_super.active);
	apply_super_shield(ram, m_super.active);
	// The activation press must not also be the game's second-jump action, and input is
	// ignored while Sonic hangs in mid-air during the transformation.
	const uint8_t game_buttons = hang ? uint8_t(0)
			: (activated ? uint8_t(raw_buttons & ~SuperSonicSession::JumpMask) : raw_buttons);
	m_super_host.pre_frame(ram, m_super.active, hang, unsigned(m_frames));
	m_machine.set_buttons(game_buttons);

	m_machine.run_frame();
	++m_frames;

	// ---- Super Sonic, after the frame ----
	m_super_host.post_frame(ram);
	if (rt::take_super_death_deactivation())
	{
		m_super.deactivate();
		rt::set_super_active(false);
		rt::set_super_visual_active(false);
		apply_super_shield(ram, false);
	}
	const unsigned rings = rings_of(ram);
	if (m_super.end_frame(rings))
	{
		const unsigned left = rings ? rings - 1 : 0;
		set_rings(ram, left);
		if (!left)
			m_super.deactivate();
	}
	rt::set_super_active(m_super.active && m_super.transform_frames == 0);
	rt::set_super_visual_active(m_super.active);
	apply_super_shield(ram, m_super.active);

	// ---- Cheats (session only; the save is untouched) ----
	if (cheats.rings)
		set_rings(ram, 999);
	if (cheats.lives)
		ram[LIVES] = 99;
	if (cheats.emeralds)
		ram[EMERALDS] = 0x3F;

	update_super_pens();
	update_picture();
	return game_buttons;
}

void GameHost::update_super_pens()
{
	// The palette RAM override takes effect from the next frame drawn.
	k2ge &video = m_machine.video();
	if (m_super.active)
	{
		const int blue = video.palette_pen_override_index() >= 0 ? video.palette_pen_override_index() : find_sonic_blue_pen(video);
		if (blue >= 0)
			video.set_palette_pen_override(blue, super_gold(m_frames - 1));
		// The cream/tan skin matches the floating Super sprite's skin (0x4af).
		const int skin = video.palette_pen_override2_index() >= 0 ? video.palette_pen_override2_index() : find_sonic_skin_pen(video);
		if (skin >= 0)
			video.set_palette_pen_override2(skin, 0x04af);
	}
	else
	{
		video.clear_palette_pen_override();
		video.clear_palette_pen_override2();
	}
}

void GameHost::update_picture()
{
	const bool wide_view = m_view.width != 160;
	if (!m_smoothing && !wide_view)
	{
		m_finale = false;
		m_in_level = false;
		m_pushed = false;
		return;
	}
	m_sprite_trace.collect();
	const k2ge_render::Frame &frame = m_machine.video().frame();
	ngpc::LevelRam level_ram;
	if (wide_view)
		level_ram = ngpc::read_level_ram(m_machine, m_finale);
	m_finale = level_ram.finale;
	m_level_ram = level_ram;
	// The level's last 64 pixels are unfinished: in a wide view they get the same floor as
	// before them, and are put back for the original.
	ngpc::extend_level_ends(m_machine, level_ram, wide_view);
	m_in_level = wide_view && m_level_map.build(frame, level_ram, *m_scene);
	// Where the camera is locked the game keeps the player to the screen and the first boss to
	// a little more: in a wide view they get its width.
	const int extra = m_view.width - 160;
	ngpc::set_wide_arena(wide_view && ngpc::wide_arena(level_ram), extra / 2, extra - extra / 2);
	ngpc::track_wide_view(m_in_level ? m_scene.get() : nullptr, extra);
	m_interpolator.push(frame, m_sprite_trace.match(frame.vram.data() + 0x800), m_in_level ? m_scene.get() : nullptr);
	m_pushed = true;
}

void GameHost::render(double s, uint32_t *out) const
{
	if (!m_pushed)
	{
		std::memcpy(out, m_machine.framebuffer(), sizeof(uint32_t) * k2ge::SCREEN_WIDTH * k2ge::SCREEN_HEIGHT);
		return;
	}
	if (m_smoothing)
		m_interpolator.render(std::clamp(s, 0.0, 1.0), out);
	else
		m_interpolator.render_as_drawn(out);
}

void GameHost::render_as_drawn(uint32_t *out) const
{
	if (!m_pushed)
		std::memcpy(out, m_machine.framebuffer(), sizeof(uint32_t) * k2ge::SCREEN_WIDTH * k2ge::SCREEN_HEIGHT);
	else
		m_interpolator.render_as_drawn(out);
}

} // namespace port
