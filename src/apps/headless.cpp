// spa-headless: runs the game without a window through the same port::GameHost as the SDL
// frontend (Super Sonic, cheats, widescreen, interpolation, drop dash) and writes PNG pictures
// and a per-frame log.
//
//   spa-headless ROM ROUTE FRAMES OUT_DIR [FIRST:LAST:STEP]
//
// ROUTE: lines "FRAME<TAB>Right,A" (or bare button lists, one per frame); '-' for none.
// Pictures: OUT_DIR/fNNNNN.png for the frames FIRST..LAST every STEP, as drawn (no in-between
// shift), in the chosen aspect.
//
// Environment:
//   WIDE=1 | ASPECT=16:9|16:10|original   picture shape (default original)
//   INTERP=N        also write N-1 in-between pictures per snapshot (fNNNNN_k.png, k = 1..N-1)
//   NOSUBPIXEL=1    in-between pictures at whole pixels
//   DROPDASH=1      Redux's drop dash on
//   OPTIONSCREEN=1  the Game Option screen's host rows on
//   SUPER_AT=F      from frame F, presses A in the air until Super Sonic starts (NOSUPER=1: locked)
//   LEVEL_FORCE=N   writes level N into the level byte until frame 2100 (title menu start)
//   RINGFORCE=N     keeps the ring count at N from frame 2000 (default 99, -1 off)
//   CHEATS=rle      session cheats: r rings, l lives, e emeralds
//   RUNRIGHT=1 [RUNRIGHT_END=F]  from 2100 hold Right, jump every 50 frames, floor the speed
//   RUNLR=1         from 2300 Right then (2420+) Left
//   RUNOSC=R:L      from 2100 Right for R frames then Left for L, repeating, jumping
//   HOLDLEFT=A:B    Left from frame A to B
//   STUCKHOP=DX     from 2200, when X has not advanced for 120 frames, move Sonic DX right / 48 up
//   TELEPORT=F:DX   at frame F move Sonic DX px right
//   TELEPORTXY=F:X:Y, TELEPORTS=F:X:Y,...   put Sonic (and both cameras) at world X,Y for 4 frames
//   BOSSLOG=A:B     the bosses' screen x and the plane-1 window, frames A..B
//   ITRACE=F        print every instruction (PC, registers) of frame F to stderr
//   WIDESTATS=1     report the wide view's level agreement every 300 frames and at the end
#include "common/png.h"
#include "ngpc/machine.h"
#include "port/game_host.h"
#include "port/runtime.h"

#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static std::vector<uint8_t> read_file(const fs::path &p)
{
	std::ifstream f(p, std::ios::binary);
	return { std::istreambuf_iterator<char>(f), {} };
}

static std::map<int, uint8_t> read_inputs(const fs::path &p)
{
	std::map<int, uint8_t> out;
	std::ifstream f(p);
	std::string line;
	int implicit = 0;
	while (std::getline(f, line))
	{
		if (line.empty() || line[0] == '#') continue;
		while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
		auto tab = line.find_first_of(" \t");
		int frame = implicit;
		std::string names;
		if (tab == std::string::npos) { if (!line.empty() && std::isdigit((unsigned char)line[0])) frame = std::stoi(line); else names = line; }
		else { frame = std::stoi(line.substr(0, tab)); names = line.substr(tab + 1); }
		uint8_t b = 0;
		std::stringstream ss(names);
		std::string n;
		while (std::getline(ss, n, ','))
		{
			while (!n.empty() && n.front() == ' ') n.erase(n.begin());
			if (n.find("Up") != std::string::npos) b |= ngpc::BUTTON_UP;
			else if (n.find("Down") != std::string::npos) b |= ngpc::BUTTON_DOWN;
			else if (n.find("Left") != std::string::npos) b |= ngpc::BUTTON_LEFT;
			else if (n.find("Right") != std::string::npos) b |= ngpc::BUTTON_RIGHT;
			else if (n.find("Option") != std::string::npos || n.find("Start") != std::string::npos) b |= ngpc::BUTTON_OPTION;
			else if (!n.empty() && n.back() == 'A') b |= ngpc::BUTTON_A;
			else if (!n.empty() && n.back() == 'B') b |= ngpc::BUTTON_B;
		}
		out[frame] = b;
		implicit = frame + 1;
	}
	return out;
}

static uint16_t rd16(const uint8_t *ram, uint32_t addr) { return uint16_t(ram[addr - 0x4000]) | (uint16_t(ram[addr - 0x3FFF]) << 8); }
static void wr16(uint8_t *ram, uint32_t addr, int v) { ram[addr - 0x4000] = uint8_t(v); ram[addr - 0x3FFF] = uint8_t(v >> 8); }
static const char *env(const char *name) { const char *v = std::getenv(name); return v && *v ? v : nullptr; }

static void put_sonic(uint8_t *ram, int x, int y)
{
	wr16(ram, 0x671A, x);
	wr16(ram, 0x671E, y);
	for (uint32_t c : { 0x5056u, 0x506Cu })
	{
		wr16(ram, c, x - 80);
		wr16(ram, c + 2, y - 76);
	}
}

int main(int argc, char **argv)
{
	if (argc < 5)
	{
		std::fprintf(stderr, "usage: spa-headless ROM ROUTE FRAMES OUT_DIR [FIRST:LAST:STEP]\n");
		return 2;
	}
	const auto rom = read_file(argv[1]);
	const auto route = read_inputs(argv[2]);
	const int frames = std::stoi(argv[3]);
	const fs::path out = argv[4];
	fs::create_directories(out);
	std::set<int> snaps;
	if (argc > 5)
	{
		int a = 0, b = 0, s = 1;
		std::sscanf(argv[5], "%d:%d:%d", &a, &b, &s);
		for (int f = a; f <= b; f += std::max(1, s)) snaps.insert(f);
	}

	k2ge_render::Aspect aspect = k2ge_render::Aspect::Original;
	if (const char *w = env("WIDE"); w && std::string(w) != "0") aspect = k2ge_render::Aspect::Wide16x9;
	if (const char *a = env("ASPECT"); a && !k2ge_render::parse_aspect(a, aspect))
	{
		std::fprintf(stderr, "unknown ASPECT %s\n", a);
		return 2;
	}
	const int interp = env("INTERP") ? std::max(1, std::atoi(env("INTERP"))) : 1;
	const int super_at = env("SUPER_AT") ? std::atoi(env("SUPER_AT")) : -1;
	const int ring_force = env("RINGFORCE") ? std::atoi(env("RINGFORCE")) : 99;
	const bool wide_stats = env("WIDESTATS") != nullptr;

	ngpc::Machine m;
	if (const std::string error = m.load_cartridge(rom); !error.empty())
	{
		std::fprintf(stderr, "cannot load cartridge: %s\n", error.c_str());
		return 2;
	}
	m.boot();
	port::GameHost host(m);
	host.set_aspect(aspect);
	host.set_subpixel(env("NOSUBPIXEL") == nullptr);
	host.set_drop_dash(env("DROPDASH") != nullptr);
	host.set_option_screen(env("OPTIONSCREEN") != nullptr);
	host.super_session().unlocked = env("NOSUPER") == nullptr;
	if (const char *c = env("CHEATS"))
	{
		const std::string s = c;
		host.cheats.rings = s.find('r') != std::string::npos;
		host.cheats.lives = s.find('l') != std::string::npos;
		host.cheats.emeralds = s.find('e') != std::string::npos;
	}

	std::vector<std::array<int, 3>> teleports;
	if (const char *tl = env("TELEPORTS"))
	{
		std::stringstream ss(tl);
		std::string item;
		while (std::getline(ss, item, ','))
		{
			int a = 0, b = 0, c = 0;
			if (std::sscanf(item.c_str(), "%d:%d:%d", &a, &b, &c) == 3) teleports.push_back({ a, b, c });
		}
	}
	if (const char *tp = env("TELEPORTXY"))
	{
		int a = 0, b = 0, c = 0;
		if (std::sscanf(tp, "%d:%d:%d", &a, &b, &c) == 3) teleports.push_back({ a, b, c });
	}

	std::ofstream log(out / "super_log.csv");
	log << "frame,x,y,angle,ground_speed,xvel,yvel,active,hang,body_line,second_line,level,camera_x,in_level,agreement\n";
	std::vector<uint32_t> picture(size_t(host.width()) * k2ge::SCREEN_HEIGHT);
	uint8_t *ram = m.work_ram();
	uint8_t buttons = 0;
	int hang_frames = 0, wide_frames = 0;
	double worst_agreement = 1.0;
	int best_x = 0, best_at = 0;

	for (int frame = 0; frame < frames; ++frame)
	{
		if (auto it = route.find(frame); it != route.end()) buttons = it->second;
		if (const char *lf = env("LEVEL_FORCE"); lf && frame <= 2100) ram[0x67D2 - 0x4000] = uint8_t(std::atoi(lf));
		if (ring_force >= 0 && frame >= 2000) wr16(ram, 0x67A8, ring_force);
		uint8_t raw = buttons;
		if (env("RUNRIGHT") && frame >= 2100 && frame < (env("RUNRIGHT_END") ? std::atoi(env("RUNRIGHT_END")) : 1 << 30))
		{
			raw = ngpc::BUTTON_RIGHT | ((frame % 50) < 10 ? ngpc::BUTTON_A : 0);
			const int16_t gs = int16_t(rd16(ram, 0x6720));
			if (gs > 0 && gs < 0x700) wr16(ram, 0x6720, 0x700);
		}
		for (const auto &t : teleports)
			if (frame >= t[0] && frame < t[0] + 4) put_sonic(ram, t[1], t[2]);
		if (const char *sh = env("STUCKHOP"); sh && frame >= 2200)
		{
			const int x = rd16(ram, 0x671A);
			if (x > best_x + 8) { best_x = x; best_at = frame; }
			else if (frame - best_at > 120)
			{
				const int nx = x + std::atoi(sh), ny = int(rd16(ram, 0x671E)) - 48;
				wr16(ram, 0x671A, nx);
				if (ny > 16) wr16(ram, 0x671E, ny);
				best_at = frame;
				best_x = 0;
			}
		}
		if (const char *hl = env("HOLDLEFT")) { int f0 = 0, f1 = 0; std::sscanf(hl, "%d:%d", &f0, &f1); if (frame >= f0 && frame < f1) raw = ngpc::BUTTON_LEFT; }
		if (const char *osc = env("RUNOSC"); osc && frame >= 2100)
		{
			int rf = 160, lf = 90;
			std::sscanf(osc, "%d:%d", &rf, &lf);
			const int ph = (frame - 2100) % (rf + lf);
			raw = (ph < rf ? ngpc::BUTTON_RIGHT : ngpc::BUTTON_LEFT) | ((frame % 50) < 10 ? ngpc::BUTTON_A : 0);
		}
		if (env("RUNLR") && frame >= 2300) raw = frame < 2420 ? ngpc::BUTTON_RIGHT : ngpc::BUTTON_LEFT;
		if (const char *tp = env("TELEPORT"))
		{
			int tf = 0, dx = 0;
			std::sscanf(tp, "%d:%d", &tf, &dx);
			if (frame == tf) wr16(ram, 0x671A, rd16(ram, 0x671A) + dx);
		}
		const bool airborne = (ram[0x6713 - 0x4000] & 0x02) != 0;
		port::GameHost &h = host;
		if (super_at >= 0 && frame >= super_at && !h.super_session().active)
			raw = airborne && (frame & 1) ? uint8_t(raw | ngpc::BUTTON_A) : uint8_t(raw & ~ngpc::BUTTON_A);

		if (const char *it = env("ITRACE"); it && frame == std::atoi(it))   // ITRACE=frame: every instruction of that frame
			m.trace_instructions(400000);
		host.run_frame(raw);
		const bool hang = host.super_session().transforming();
		if (hang) ++hang_frames;
		if (host.in_level())
		{
			++wide_frames;
			worst_agreement = std::min(worst_agreement, host.level_map().last_agreement());
		}

		log << frame << ',' << rd16(ram, 0x671A) << ',' << rd16(ram, 0x671E) << ',' << unsigned(ram[0x6718 - 0x4000]) << ','
			<< int16_t(rd16(ram, 0x6720)) << ',' << int16_t(rd16(ram, 0x6722)) << ',' << int16_t(rd16(ram, 0x6724)) << ','
			<< host.super_session().active << ',' << hang << ',' << host.super_host().body_line() << ','
			<< host.super_host().second_line() << ',' << unsigned(ram[0x67D2 - 0x4000]) << ',' << rd16(ram, 0x506C) << ','
			<< host.in_level() << ',' << host.level_map().last_agreement() << '\n';

		if (const char *bl = env("BOSSLOG"))   // BOSSLOG=first:last: the bosses' screen x (LevelRam::boss_x), the scene's plane 1 lap
		{
			int f0 = 0, f1 = 1 << 30;
			std::sscanf(bl, "%d:%d", &f0, &f1);
			if (frame >= f0 && frame <= f1)
			{
				const ngpc::LevelRam &lr = host.level_ram();
				std::fprintf(stderr, "BOSS f=%d cam=%d n=%d x=", frame, lr.camera_x, lr.boss_count);
				for (int i = 0; i < lr.boss_count; ++i) std::fprintf(stderr, "%d ", lr.boss_x[i]);
				std::fprintf(stderr, "p1_window=%d p1_lo=%d arena=%d s1x=%d\n", host.in_level() && host.scene().p1_window,
						host.in_level() ? host.scene().p1_lo : 0, host.in_level() && host.scene().arena, m.video().frame().line[0].s1x);
			}
		}
		if (wide_stats && frame % 300 == 0)
			std::fprintf(stderr, "WIDESTATS f=%d level=%u in_level=%d agreement=%.3f edits=%zu camera=%u world_x=%d\n", frame,
					unsigned(ram[0x67D2 - 0x4000]), host.in_level(), host.level_map().last_agreement(), host.level_map().edit_count(),
					rd16(ram, 0x506C), host.in_level() ? host.scene().world_x : -1);

		if (snaps.count(frame))
		{
			char name[64];
			std::snprintf(name, sizeof(name), "f%05d.png", frame);
			host.render_as_drawn(picture.data());
			write_png(out / name, picture.data(), host.width(), k2ge::SCREEN_HEIGHT);
			for (int k = 1; k < interp; ++k)
			{
				std::snprintf(name, sizeof(name), "f%05d_%d.png", frame, k);
				host.render(double(k) / interp, picture.data());
				write_png(out / name, picture.data(), host.width(), k2ge::SCREEN_HEIGHT);
			}
		}
	}
	std::fprintf(stderr, "hang frames: %d, session active at end: %d\n", hang_frames, host.super_session().active);
	if (wide_stats)
		std::fprintf(stderr, "WIDESTATS summary: %d frames with a wide level view, worst agreement %.3f\n", wide_frames, worst_agreement);
	return 0;
}
