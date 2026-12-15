// r112 merge check on the real cartridge: the shared port::GameHost runs Super Sonic (this port)
// together with Redux's widescreen, in-between pictures and drop dash.
//   test-game_host CARTRIDGE
#include "ngpc/drop_dash.h"
#include "ngpc/machine.h"
#include "port/game_host.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <vector>

namespace {

int g_failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__); std::fprintf(stderr, __VA_ARGS__); std::fprintf(stderr, "\n"); ++g_failures; } } while (0)

uint16_t rd16(const uint8_t *ram, uint32_t a) { return uint16_t(ram[a - 0x4000] | (ram[a - 0x3FFF] << 8)); }
void wr16(uint8_t *ram, uint32_t a, int v) { ram[a - 0x4000] = uint8_t(v); ram[a - 0x3FFF] = uint8_t(v >> 8); }

struct Run
{
	ngpc::Machine machine;
	std::unique_ptr<port::GameHost> host;

	explicit Run(const std::vector<uint8_t> &rom, k2ge_render::Aspect aspect)
	{
		if (!machine.load_cartridge(rom).empty())
			return;
		machine.boot();
		host = std::make_unique<port::GameHost>(machine);
		host->set_aspect(aspect);
	}

	// From power-on to Neo South Island act 1 (the title's two A presses), 99 rings.
	void to_level(int level = 0)
	{
		uint8_t *ram = machine.work_ram();
		for (int f = 0; f < 2100; ++f)
		{
			ram[0x67D2 - 0x4000] = uint8_t(level);
			if (f >= 2000) wr16(ram, 0x67A8, 99);
			host->run_frame((f >= 1300 && f < 1310) || (f >= 1900 && f < 1910) ? ngpc::BUTTON_A : 0);
		}
	}
};

} // namespace

int main(int argc, char **argv)
{
	if (argc < 2)
	{
		std::fprintf(stderr, "usage: test-game_host CARTRIDGE\n");
		return 2;
	}
	std::ifstream file(argv[1], std::ios::binary);
	const std::vector<uint8_t> rom{ std::istreambuf_iterator<char>(file), {} };

	// 1. Widescreen: the level is shown beyond the screen and agrees with what the game drew.
	{
		Run run(rom, k2ge_render::Aspect::Wide16x9);
		CHECK(run.host != nullptr, "cartridge did not load");
		if (!run.host) return 1;
		run.host->super_session().unlocked = false;
		run.to_level();
		int wide = 0;
		double worst = 1.0;
		for (int f = 0; f < 400; ++f)
		{
			run.host->run_frame(ngpc::BUTTON_RIGHT | ((f % 50) < 10 ? ngpc::BUTTON_A : 0));
			if (run.host->in_level())
			{
				++wide;
				worst = std::min(worst, run.host->level_map().last_agreement());
			}
		}
		CHECK(wide > 350, "wide level view on only %d of 400 frames", wide);
		CHECK(worst >= 0.9, "level agreement fell to %.3f", worst);
		CHECK(run.host->width() == 270, "16:9 width %d", run.host->width());

		// 2. In-between pictures differ from the frame as drawn while the level scrolls.
		std::vector<uint32_t> drawn(270 * 152), between(270 * 152);
		run.host->render_as_drawn(drawn.data());
		run.host->render(0.5, between.data());
		CHECK(std::memcmp(drawn.data(), between.data(), drawn.size() * 4) != 0, "the in-between picture equals the drawn frame");

		// 3. Back to the original aspect: no smoothing gives exactly the machine's own frame.
		run.host->set_aspect(k2ge_render::Aspect::Original);
		run.host->set_smoothing(false);
		run.host->run_frame(0);
		std::vector<uint32_t> native(160 * 152);
		run.host->render(0.5, native.data());
		CHECK(std::memcmp(native.data(), run.machine.framebuffer(), native.size() * 4) == 0, "original aspect differs from the machine's frame");
	}

	// 4. Super Sonic in a wide view: a second jump press in the air with 50+ rings transforms.
	{
		Run run(rom, k2ge_render::Aspect::Wide16x9);
		run.host->super_session().unlocked = true;
		run.to_level();
		uint8_t *ram = run.machine.work_ram();
		int hang = 0, active = 0;
		for (int f = 0; f < 300; ++f)
		{
			const bool airborne = (ram[0x6713 - 0x4000] & 0x02) != 0;
			uint8_t b = ngpc::BUTTON_RIGHT;
			if (f % 60 < 4) b |= ngpc::BUTTON_A;                 // jump
			else if (airborne && (f & 1)) b |= ngpc::BUTTON_A;   // press again in the air
			run.host->run_frame(b);
			hang += run.host->super_session().transforming();
			active += run.host->super_session().active;
		}
		CHECK(active > 100, "Super Sonic active on only %d frames", active);
		CHECK(hang >= 25 && hang <= 30, "transformation hang lasted %d frames", hang);
		CHECK(run.host->super_host().body_line() >= 0, "no Super palette line claimed");
		CHECK(run.host->in_level(), "the wide view dropped out while Super");
	}

	// 5. Drop dash: landing with the button held launches a roll; off, nothing changes.
	for (int on = 0; on < 2; ++on)
	{
		Run run(rom, k2ge_render::Aspect::Original);
		run.host->super_session().unlocked = false;
		run.host->set_drop_dash(on != 0);
		run.to_level();
		uint8_t *ram = run.machine.work_ram();
		int speed = 0;
		for (int f = 2100; f < 2345; ++f)
		{
			uint8_t b = 0;
			if (f >= 2200 && f < 2260) b = ngpc::BUTTON_RIGHT;
			if ((f >= 2280 && f < 2284) || (f >= 2290 && f < 2340)) b = ngpc::BUTTON_A;
			run.host->run_frame(b);
			if (f == 2330) speed = int16_t(rd16(ram, 0x6720));
		}
		if (on)
			CHECK(speed > 1500, "drop dash launch speed %d", speed);
		else
			CHECK(speed == 0, "without the drop dash the ground speed was %d", speed);
	}
	ngpc::set_drop_dash(false);

	// 6. The last fight (level 12), 16:9: Robotnik's machine drifts out to the right around frame
	// 3840 with Sonic standing still. The game's object range test (0x39F4AC) used to stop drawing the
	// hull with its middle at screen x 224, its left half still in the picture (Redux v0.1.0's
	// "Eggman vanishes" bug); widened by wide_sprites, the hull stays a block of plane 1 until it is
	// past the picture's edge.
	{
		Run run(rom, k2ge_render::Aspect::Wide16x9);
		run.host->super_session().unlocked = false;
		uint8_t *ram = run.machine.work_ram();
		int frame = 0, drawn = 0, checked = 0;
		for (; frame < 3862; ++frame)
		{
			if (frame <= 2100) ram[0x67D2 - 0x4000] = 12;
			if (frame >= 2000) wr16(ram, 0x67A8, 50);
			run.host->run_frame((frame >= 1300 && frame < 1306) || (frame >= 1900 && frame < 1906) ? ngpc::BUTTON_A : 0);
			if (frame >= 3846 && frame < 3862)
			{
				++checked;
				drawn += run.host->in_level() && run.host->scene().p1_window;
			}
		}
		CHECK(drawn == checked, "the last boss's hull was drawn on only %d of %d frames as it left to the right", drawn, checked);
	}

	if (g_failures)
	{
		std::fprintf(stderr, "%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("game_host: all checks passed\n");
	return 0;
}
