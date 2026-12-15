[README.md](https://github.com/user-attachments/files/36361036/README.md)
# Sonic Pocket Adventure — PC Port

**Sonic the Hedgehog Pocket Adventure** (Neo Geo Pocket Color, 1999) on PC, with **16:9 / 16:10 widescreen in every level**, **smooth motion at 60, 90 or 120 Hz**, **playable Super Sonic**, the **drop dash**, cheats and modern controls.

The original game runs unchanged on an accurate TLCS-900/H interpreter, with the NGPC's K2GE video, T6W28 sound and Z80 sound CPU. Instruction hooks at known points in the game's code add the new features. An SDL3 front end handles the window, controls and audio.

**No game data is included:** no ROM, BIOS, graphics or sound. You need your own copy of the cartridge.

## Origins

This port was **built independently first**: its interpreter, Super Sonic, cheats and in-window menus were developed on their own over more than a hundred builds. It was later **merged with [Sonic Pocket Redux](https://github.com/pastamania/sonicpocketredux)** by pastamania, itself an upgraded version of GlitchKiss's Sonic Pocket recompilation. The merge took features from both versions.

| From this port | From Sonic Pocket Redux |
|---|---|
| Super Sonic: transformation, sprites and palettes, ring drain, shield, act-end rules | Widescreen built from the level data (arenas, level ends, object culling) |
| Cheats and the F1 / F2 menus, including gamepad menu buttons | In-between pictures at 60 / 90 / 120 Hz (quarter-pixel, vertical camera easing) |
| A shared per-frame host for the window and the headless runner | Drop dash and the extra Game Option screen rows |
| Fix for the final boss vanishing in widescreen (inherited from Redux 0.1.0) | Cartridge finder with CRC check, settings file, frame pacing, scale modes, HiDPI |

Both projects already ran the same emulator core, so Redux's modules dropped in. Redux's static recompiler isn't used; this port stays interpreter-only. The details are in [`docs/R112_REDUX_MERGE_2026-12-01.md`](docs/R112_REDUX_MERGE_2026-12-01.md), and Redux's reverse-engineering notes are in [`docs/redux/notes/`](docs/redux/notes/).

---

## Features

### Widescreen in every level
- **16:9 or 16:10**, or the original 4:3-style picture (`--aspect original`).
- **Built from the level's own tile maps.** The extra area beyond the original screen is read from the cartridge's level data. Tiles the game has changed, such as collected rings, are remembered, and on-screen tiles always come from the game's own video memory. The wide view is only used while at least 90% of the visible tiles agree with what the game drew.
- **The camera limits are untouched**, so gameplay is the original's. Near a level's end, the extra width goes to the other side.
- **Objects stay alive in the extra space.** Sprite and object culling, the player's clamp in boss arenas, the first boss's turn and a few cutscene checks are widened to match the view.
- **Every level is wide**, including Aero Base's flight, the final level and Chaotic Space. Menus, title cards, the act clear, endings and credits are shown centred.
- **The final boss stays whole.** In the original Redux code, Robotnik's machine vanished at once as it drifted right in the last fight. It now leaves the picture whole.

### Smooth motion
- The game updates every second frame. The port draws extra pictures in between at your monitor's rate, **60, 90 or 120 Hz**, with quarter-pixel precision and vertical camera easing.
- `--no-smoothing` shows only the game's own frames.

### Super Sonic
- **Unlock it in the F2 menu.** With 50 rings or more, press jump again in the air to transform.
- **Super sprites and palette cycling, ring drain, a shield, and the hang before transforming.** The act-end sequence ends the transformation, and it can't start again there, except in Chaotic Space.
- **Works in widescreen and together with the drop dash.**

### Drop dash
- **Off by default.** Turn it on with F7, F1 > Drop dash, or the Game Option screen.
- **Press jump again in the air and hold it**, then land to launch.

### Cheats (F2, this session only)
- **Rings, lives, emeralds, Super Sonic unlock and Super state.**

### PC features
- **Plug and play.** The cartridge is found beside the program, or where it was last found, or chosen in a file dialog. It's checked by size and CRC-32, and `.ngc` or `.zip` both work.
- **Borderless fullscreen by default.** F11 or Alt+Enter switches to a window.
- **Scale modes:** sharp, integer or nearest. Vsync and the display options are remembered between sessions.
- **Keyboard and gamepad**, with an SDL gamepad database and menus on the shoulder buttons.
- **Game Option screen rows** (title > Go To Room > Game Option): Drop Dash, Frame Rate and Aspect.
- **Saves and settings** are kept in `%APPDATA%\SonicPocket\SonicPocket\` on Windows.

---

## Getting started (Windows)

1. Download the latest release and extract it.
2. Put your **Sonic the Hedgehog Pocket Adventure (World)** cartridge image (`.ngc` or `.zip`) next to `sonic-pocket.exe`. If you don't, the program asks for it the first time.
3. Run `sonic-pocket.exe`.

Only the World release is accepted (CRC-32 `8bd22145`, 2 MiB; see [`config/rom.json`](config/rom.json)).

## Controls

| Action | Keyboard | Gamepad |
|---|---|---|
| D-pad | Arrow keys | D-pad / left stick |
| A / B | Z / X | South / East (West / North mirror them) |
| Option (Start) | Enter | Start |
| Options menu | F1 | LB |
| Cheats menu | F2 | RB |
| Aspect / refresh / drop dash / scale mode | Tab or F10 / F6 / F7 / F8 | — |
| Fullscreen | F11 or Alt+Enter | — |
| Close a menu, or quit | Esc | B / Back |

The F1 Options menu has Aspect, Refresh, Scale mode, Drop dash, Fullscreen and VSync, all remembered between sessions.

## Command line

```
sonic-pocket [cartridge.ngc|.zip] [--aspect original|16:10|16:9] [--refresh auto|60|90|120]
             [--scale-mode sharp|integer|nearest] [--drop-dash] [--windowed] [--no-smoothing] [--stats]
```
`--help` lists every option. When started from a terminal on Windows, the output appears in that terminal.

---

## Building from source

**Windows (Visual Studio 2022 Build Tools + CMake):**
```powershell
powershell -ExecutionPolicy Bypass -File .\build-windows.ps1    # downloads SDL 3.4.8
```

**Any platform (CMake + Ninja):**
```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release [-DSPA_FETCH_SDL=ON] [-DSPA_ROM=cartridge.ngc]
ninja -C build
ctest --test-dir build      # SPA_ROM adds the tests that need the cartridge
```
The front end needs SDL3 3.4 or later, either installed or fetched with `-DSPA_FETCH_SDL=ON`. Without it, only the headless runner and the tests are built. The release build was cross-compiled with MinGW-w64 (GCC 13, POSIX threads, static runtime) against SDL 3.4.8.

### Headless runner
`spa-headless` runs the same per-frame host as the window, without one: for screenshots, scripted routes, forcing a level and Super Sonic tests.
```
spa-headless cartridge.ngc tests/gameplay-route-42.txt FRAMES OUTDIR FIRST:LAST:STEP
    env: WIDE=1 | ASPECT=16:10  INTERP=4  DROPDASH=1  OPTIONSCREEN=1  SUPER_AT=frame  LEVEL_FORCE=n ...
```

### Source layout
| Path | What it is |
|---|---|
| `src/cpu/tlcs900/`, `src/ngpc/` | TLCS-900/H CPU, K2GE video, T6W28 sound, machine (adapted from MAME) |
| `src/ngpc/level_map`, `wide_levels`, `wide_sprites`, `sprite_trace` | Widescreen |
| `src/ngpc/k2ge_interp` | In-between pictures |
| `src/ngpc/drop_dash`, `option_screen`, `hook_call` | Drop dash and Game Option rows |
| `src/port/` | Super Sonic hooks, sprites and state; `game_host` (one frame as the player sees it) |
| `src/apps/sonic_pocket.cpp` | SDL3 front end |
| `src/apps/headless.cpp` | Headless runner |
| `src/apps/native_*.h` | Experimental native-port groundwork (not used by the game) |
| `third_party/z80/` | Z80 sound CPU |
| `docs/` | Merge and fix notes, Redux's reverse-engineering notes, development history |

---

## Known limits

- **There's no ninth row free on the Game Option screen**, so Super Sonic and the cheats stay in the F2 menu.
- **Objects wake slightly earlier** at the edges of the wide picture. This can shift the game's timing by a frame here and there.
- **Super Sonic with the drop dash** has been checked in automated runs, but not in hand play.
- **The experimental native-port code** (`src/apps/native_*`) isn't connected to the game. Its collision-table test needs a table extracted from your own disassembly, which isn't in the repository.

## Licence

This repository doesn't include a licence for its own code yet. The third-party parts are listed in [`NOTICE.txt`](NOTICE.txt):
- **TLCS-900/H, K2GE and T6W28 emulation:** adapted from MAME, BSD-3-Clause.
- **Z80 core:** superzazu/z80, MIT.
- **SDL3:** zlib licence.

## Legal

Sonic the Hedgehog and Sonic the Hedgehog Pocket Adventure are trademarks of SEGA. The Neo Geo Pocket Color is a trademark of SNK. This project is not affiliated with or endorsed by SEGA or SNK, and it contains no part of the game.
