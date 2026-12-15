# Sonic Pocket Adventure (NGPC): interpreter port with Super Sonic, merged with Sonic Pocket Redux (r113)

The original ROM runs on the TLCS-900/H interpreter (`src/cpu`, `src/ngpc`), patched by instruction
hooks. r112 merges this port (Super Sonic, cheats, in-window menus) with
[Sonic Pocket Redux v0.1.0](https://github.com/pastamania/sonicpocketredux/releases/tag/v0.1.0)
(widescreen from the level data, pictures between the game's frames at 60/90/120 Hz, drop dash, Game
Option rows, frame pacing, cartridge finder, settings file). Redux's code is MIT/BSD like the rest
(`NOTICE.txt`); its reverse-engineering notes are in `docs/redux/notes/`. See
`docs/R112_REDUX_MERGE_2026-12-01.md` for what came from where and what changed, and
`docs/R113_FINAL_BOSS_VANISH_2026-12-01.md` for the last fight's widescreen fix.

## Build
Windows: `powershell -ExecutionPolicy Bypass -File .\build-windows.ps1` (downloads SDL 3.4.8).

    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release [-DSPA_FETCH_SDL=ON] [-DSPA_ROM=cartridge.ngc]
    ninja -C build
    ctest --test-dir build          # SPA_ROM adds the cartridge-driven tests (super_sprites, game_host)

SDL3 3.4 or later is needed for the frontend (an installed package, or `-DSPA_FETCH_SDL=ON`). Without
it only the headless runner and the tests are built.

## Play
    sonic-pocket [cartridge.ngc|.zip] [--aspect original|16:10|16:9] [--refresh auto|60|90|120]
                 [--scale-mode sharp|integer|nearest] [--drop-dash] [--windowed] [--stats] ...

Without a path the World release is looked for beside the program, then where it was last found, then
asked for with a file dialog (checked by size and CRC-32, `config/rom.json`). It opens in borderless
fullscreen (F11 / Alt+Enter for a window). `--help` lists everything; `--no-widescreen` is
`--aspect original`.

| Key | Pad | |
|---|---|---|
| Arrows, Z, X, Enter | D-pad/stick, South, East (West/North mirror), Start | NGPC pad |
| F1 | LB | Options: Aspect, Refresh, Scale, Drop dash, Fullscreen, VSync (remembered) |
| F2 | RB | Cheats, this session only: rings, lives, emeralds, Super Sonic unlock |
| Tab / F10, F6, F7, F8 | | Aspect, refresh, drop dash, scale mode (Redux's hotkeys) |
| Esc | B / Back | close a menu, or quit |

Super Sonic (unlocked in F2): with 50 rings or more, press jump again in the air. Drop dash (F1 or the
Game Option screen): press jump again in the air and keep it held, land to launch. The Game Option
screen (title > Go To Room > Game Option) also has the Drop Dash, Frame Rate and Aspect rows.
Settings and the save live in the SDL preferences folder (`%APPDATA%\SonicPocket\SonicPocket\`).

## Headless runner
    spa-headless cartridge.ngc tests/gameplay-route-42.txt FRAMES OUTDIR FIRST:LAST:STEP
        env: WIDE=1 | ASPECT=16:10  INTERP=4  DROPDASH=1  OPTIONSCREEN=1  SUPER_AT=frame  NOSUPER=1
             LEVEL_FORCE=n  RINGFORCE=n  CHEATS=rle  RUNRIGHT=1  RUNLR=1  RUNOSC=R:L  STUCKHOP=dx
             TELEPORT=f:dx  TELEPORTXY=f:x:y  TELEPORTS=...  WIDESTATS=1  BOSSLOG=a:b  ITRACE=f
It runs the same `port::GameHost` as the window. The frontend itself can be driven with SDL's dummy
driver: `SDL_VIDEO_DRIVER=dummy SPA_ROUTE=route.txt SPA_SHOT=first:last:step:dir sonic-pocket ...`.

## Layout
- `src/port/game_host`    one frame as the player gets it (Super Sonic, cheats, wide view, interpolator)
- `src/port/hooks.cpp`    Super Sonic and act-gate hooks (`cpu/tlcs900/instruction_hook.h`)
- `src/port/super_sprites`, `src/apps/super_sonic_*.h`   Super sprite/palette substitution and session
- `src/ngpc/k2ge*.cpp`    video: frame capture, line renderer, interpolator (Redux) + Super pen overrides
- `src/ngpc/level_map`, `wide_levels`, `wide_sprites`, `sprite_trace`   widescreen (Redux)
- `src/ngpc/drop_dash`, `option_screen`, `hook_call`   drop dash and Game Option rows (Redux)
- `src/common/cartridge`  finding and checking the cartridge (Redux)
- `src/apps/sonic_pocket` SDL3 frontend; `src/apps/headless.cpp` the headless runner

## Widescreen (r112: Redux's method)
The level's tile maps are read from the cartridge (header at RAM 0x508E) and used only while at least
90% of the on-screen tiles agree with what the game drew; on-screen tiles always come from video RAM,
tiles beyond from the ROM plus the tiles the game has changed (collected rings), remembered as they
were last seen. The camera limits are not touched: near a level's end the extra width goes to the other
side. Sprite and object culling, the player's clamp in boss arenas, the first boss's turn and a few
cutscene tests are widened by hooks by how far the view reaches. Every level is wide, including Aero
Base's flight (8), the final level (12) and Chaotic Space (13); menus, title cards' 160-pixel layouts,
the act clear, endings and credits are centred. r92-r111's renderer (ROM-map oracle, ring history,
camera-limit shift) is gone; its notes are in `docs/history/`.

## Native-port groundwork (experimental)
`src/apps/native_world.h` contains renderer-independent world-space camera, fixed-point, visibility, and activation-window primitives. It is covered by `test-native_world`; it is not yet connected to live gameplay or K2GE and must not be mistaken for a completed native engine. See `docs/NATIVE_WORLD_FOUNDATION_2026-10-17.md`.

## Native collision-data/query layer (experimental)
`src/apps/native_collision.h` exposes the disassembly-derived 56-entry collision table. Each entry contains two complete 64-byte (8x8) masks and signed X/Y offsets. This representation was corrected in r15: earlier snapshots incorrectly treated the first ten mask bytes as a separate 10-sample surface profile. This is not yet full player collision response. `GetPosY_Invert` bottom-up Y conversion is implemented in `LevelTileLookup::tile_at_world_pixel`.

## Native level-data parser (experimental)
- `src/apps/native_level_data.h` loads decoded 16-bit block planes and expands a world tile coordinate through the 32-byte block definitions.
- `tools/validate_level_headers.py` validates all level header dimensions against block-plane sizes, checks block IDs against block-definition counts, checks tile IDs against tile-pattern counts, and audits raw record sizes.
- `tools/render_level_indexed.py` emits a PGM debug view for checking map topology and flip/tile addressing. It deliberately uses palette-index grayscale, not final game colors.
- `docs/level_header_validation.json` contains the latest validation report.

This makes a data-only tile lookup possible, but it is not yet a complete renderer. Accurate color palette interpretation, collision data, object layouts, parallax, native physics, and scene transitions remain open work.

- `src/apps/native_collision_profiles.generated.h` is a checked-in, generated constexpr snapshot of the 56 shared collision entries and their complete 64-byte masks extracted from `spa.asm`; regenerate it with `python tools/extract_collision_profiles.py /path/to/disassembly/spa.asm --cpp-output src/apps/native_collision_profiles.generated.h`.
- `src/apps/native_collision.h` provides bounds-checked profile access and exact mask-byte lookup. Mask bytes are unsigned bytes (so an assembly `DB -1` is `0xff`); `0x7f` is preserved as a source value, not yet assumed to mean “no surface” for every mask context. This is collision data access, not yet a player collision solver.

The experimental native collision layer now resolves tile collision IDs into the generated 56-entry table and supports the verified horizontal-flip pointer selection. Vertical-flip behavior is intentionally metadata-only until its exact source convention is confirmed; no native player collision solver is claimed yet.

### Native collision-coordinate query

`native_level_data::LevelTileLookup::tile_at_world_pixel(x, y_bottom_up)` resolves a world-pixel coordinate to the original level tile attributes. It follows the disassembled `GetPosY_Invert` convention (`height_px - 1 - y`) and checks bounds. This is a data query, not a complete player collision solver.

The world-space collision query in `native_collision::lookup_world_pixel` combines that tile lookup with the collision-ID table and validates the resolved profile ID immediately. `lookup_world_mask_pixel` extends the chain to the exact raw mask byte, explicitly converting tile-local top-down Y back to the bottom-up coordinate expected by `GetCollDataPtr`. Neither query invents a vertical-flip transform or collision response rule. Synthetic tests cover bottom-up Y inversion, tile boundaries, profile indirection, mask indexing, and out-of-range coordinates.

The native collision foundation also exposes `collision_mask_index(x, y)` for
the original `GetCollDataPtr` 8x8 index calculation. It is tested against the
disassembly formula and intentionally remains separate from profile sampling
and player collision response.

### Latest native-port checkpoint (r17)

The collision data path now retains both complete 64-byte masks per each of the 56 shared collision definitions, resolves world pixels through the level/block/tile map and `Coll.bin` indirection, and selects the correct mask pointer for horizontal flips without guessing a vertical-flip transform. Regression coverage walks every pixel of a synthetic multi-block world and checks selected mask bytes. This is still collision-data lookup groundwork, not a native player collision solver or integrated playable game loop. See `docs/NATIVE_PORT_PROGRESS_2026-10-17.md` for the current milestone log.

Collision mask values are stored as raw `uint8_t` bytes to preserve the original ROM/disassembly representation (`DB -1` becomes `0xff`). `native_collision::is_empty_collision_byte` and `has_negative_surface_value` model the byte checks visible in `BGCollChk1` (`0x7f` sentinel; high bit set for negative surface candidates). They are classification helpers only; directional scanning and player/object collision response still need to be ported from the `BGCollChk` routines.

The collision query layer now also exposes direction-specific candidate predicates traced from `BGCollChk1`–`BGCollChk4`: negative signed-byte candidates for routines 1/3 and positive signed-byte candidates for routines 2/4, with `0x7f` excluded as the sentinel. Full scan loops and movement response are still pending.

## r21 — collision caller/response trace

- Added `docs/NATIVE_COLLISION_CALLER_TRACE_2026-10-17.md`, tracing the horizontal movement caller, two-probe vertical wrappers, and four hitbox fallback helpers against the disassembly.
- Documented how scan corrections, velocity clearing, returned surface/angle values, probe selection, and hitbox fallback interact. This guards future native collision integration against treating a mask-byte hit as a completed response.
- No gameplay collision response was changed; vertical-flip semantics and native player-motion integration remain open. Existing Debug tests passed before this documentation-only addition.

## r22 — paired collision-probe selection

- Added a small `CollisionCorrection` result type that keeps a candidate correction and its associated surface/angle byte together.
- Added explicit smaller/larger two-probe selection policies, including single-hit and no-hit cases, based on the documented vertical probe wrappers.
- Added regression tests to ensure choosing a correction also preserves the matching surface byte. This helper is not yet connected to player movement; the caller-specific comparison polarity still needs an integration test against live collision traces.

### Collision probe tie behavior

The native collision probe selector follows the original assembly's inclusive comparisons: when both probes return the same correction, the second probe wins and its surface byte is retained. Regression tests cover both the larger-correction and smaller-correction wrappers.

### r25 collision scan primitive

The native collision data layer now includes a bounded `scan_line()` model of the directional scan loops and their `0x7f` sentinel skip path. It is covered by regression tests, but is not yet connected to live player movement and must not be considered a complete physics implementation.

### r26 — collision scan validation and renderer evidence

`native_collision::scan_line()` now rejects invalid routine values and requires the caller's coordinate direction to match the selected `BGCollChk` routine. Tests cover both invalid enums and direction mismatches. The disassembly-backed suite now loads the real Stage 1-1 tile assets and runs real level-data, rasterizer, and palette checks; Debug CTest passes 13/13. The 480×240 `native-level-view-r26.png` is a single-plane diagnostic only—not composited or integrated gameplay. Overall estimate remains 55% until renderer integration and real gameplay transitions are verified.

### r27 renderer seam regression
The renderer test suite compares a single wide Stage 1-1 render with adjacent camera windows at multiple real world offsets. The comparison is pixel-exact, including level-edge clipping, and guards against camera-origin/tile-address seams in the standalone rasterizer. It does not verify live gameplay streaming or plane compositing.

### r28 collision flip behavior

Disassembly review confirms `TileID2CollVal` checks the horizontal-flip flag (bit 7) to select the alternate collision record, but does not test vertical-flip bit 6. The native query layer preserves V-flip as metadata and intentionally does not transform collision-mask coordinates for it. Regression coverage compares flipped-only and normal tile lookups. Full disassembly-backed Debug and ASan/UBSan CTest suites pass 13/13. This is collision lookup fidelity work, not live movement or renderer integration.

### r29 live renderer calibration diagnostics

For headless ROM runs, set `WIDESTATS=1` to print each K2GE plane's ROM-map oracle calibration status, native-window agreement in permille, and count of oracle-resolved tiles. Example:

```sh
WIDE=1 WIDESTATS=1 LEVEL_FORCE=1 ./build/spa-headless cartridge.ngc tests/gameplay-route-42.txt 3600 /tmp/spa-wide-run
```

This reports calibration evidence only. Confirm that the capture is actually 270×152 and visually inspect side scenery before claiming widescreen gameplay is working.

### r30: time-series widescreen calibration diagnostics

`WIDESTATS=1` now samples each plane every 300 frames in addition to the final report. This catches delayed calibration or calibration drift that a single end-of-run number can hide. In a 2,800-frame Stage 1-1 harness run (`WIDE=1 LEVEL_FORCE=1`), plane 1 calibrated by frame 2100 and held 1000/1000 native-window agreement; plane 0 was still uncalibrated at frame 2100, calibrated by frame 2400, and then reported 939/1000 agreement at frames 2400 and 2700. These are diagnostic measurements, not proof of correct visible widescreen output. The late plane-0 calibration is now a concrete next investigation target.

### r31: spatial oracle-mismatch tracing

Added an opt-in `WIDEMISMATCH=<frame>` diagnostic to `spa-headless`. At the selected frame it reports the calibrated offset and the exact native ring coordinates / tile words where the live tilemap differs from the ROM-map oracle. This is investigative only and does not change rendering behavior. In the repeatable 2,800-frame Stage 1-1 route at frame 2700, plane 1 had 0 mismatches across the 399 sampled native words. Plane 0 had 24/399 mismatches, all concentrated in rows 9–11 and columns 8–11 plus 14–17; the other 375 sampled words matched. This strongly argues against a global plane-0 coordinate offset error: the discrepancy is a localized patch, likely a runtime-mutated tile region or a ROM-oracle representation difference. The current renderer already captures native words as per-tile overrides when the ROM oracle disagrees, but this behavior still needs explicit validation at the visible output and across transitions. Debug CTest and ASan/UBSan CTest with leak detection both pass 13/13. Overall progress remains 55%; no live widescreen completion claim is made.

Diagnostic command:

```sh
WIDE=1 WIDESTATS=1 WIDEMISMATCH=2700 LEVEL_FORCE=1 ./build/spa-headless cartridge.ngc tests/gameplay-route-42.txt 2800 /tmp/spa-wide-trace 2700:2700:300
```

### r32: bidirectional camera and spatial-mismatch exercise

- `WIDEMISMATCH` accepts a comma-separated list of frame numbers (for example `WIDEMISMATCH=2400,2700`) so one run can compare the live ring against the ROM oracle before and after a camera reversal.
- `WIDESTATS` now logs the live level-layout pointer, whether widescreen mode is active, camera position, and Sonic X alongside per-plane calibration and agreement. This makes a scene transition distinguishable from movement within one level.
- Exercised the Stage 1-1 route with `RUNLR=1` and captured frames 2400 and 2700. Both captures are 270×152. The layout pointer remained `0x002b472e`; therefore this exercise verifies forward/reverse camera motion within the same scene, not a genuine scene transition.
- At frame 2400, plane 0 again showed 24/399 mismatches in rows 9–11, while plane 1 showed 0/399. After reversing the camera, plane 0 improved to 2/399 (994/1000 agreement), plane 1 remained 0/399 (1000/1000). The changed mismatch locations/count with camera direction support a transient/streaming-frontier or runtime tilemap-update explanation more than a fixed global offset error; the exact writer/timing remains unproven.
- Debug CTest and ASan/UBSan CTest with leak detection both pass 13/13. The screenshot dimension check confirms wide output is emitted at 270×152 in this headless route. It does not prove all edge scenery and objects are correct or that a real scene transition is handled.
- Overall progress remains 55%; no transition-complete claim is made.

Diagnostic example:

```sh
WIDE=1 WIDESTATS=1 WIDEMISMATCH=2400,2700 RUNLR=1 LEVEL_FORCE=1 \
  ./build/spa-headless cartridge.ngc tests/gameplay-route-42.txt 3000 /tmp/r32-multi 2400:2700:300
```

### r33: targeted plane-map write history

`WIDEWRITELOG=1` enables a bounded 32,768-byte-write history for K2GE plane map writes (`0x1000..0x1fff`). When used with `WIDEMISMATCH=<frame[,frame...]>`, each mismatched tile reports its VRAM address and the most recent retained writes to either byte of that word. This is diagnostic-only and disabled by default; normal rendering is unchanged.

The first targeted trace at frame 2400 shows that the mismatches are not simply untouched cells: the relevant plane-0 addresses were written during frames 2203–2219, with some cells receiving blank `0x1e00` while neighboring cells receive oracle-looking words such as `0x004a`/`0x004b`. Earlier writes at frames 2040–2047 initialized the same addresses. This narrows the investigation to the game's plane-0 block/streaming writes and coordinate-to-ring mapping; it does not yet prove whether the expected word or the live map is authoritative for those individual cells. Debug tests remain 13/13 passing.

Example:

```sh
WIDE=1 WIDEMISMATCH=2400 WIDEWRITELOG=1 RUNLR=1 LEVEL_FORCE=1 \
  ./build/spa-headless cartridge.ngc tests/gameplay-route-42.txt 2450 /tmp/wide-writes 2400:2400:1
```

### r34: classify plane-0 writes and exercise object/transition paths

The targeted write-history trace confirms that plane-0 mismatch addresses are actively written during the level's streaming phase, not simply left uninitialized. At frame 2400, a representative row-11 mismatch at address `0x12ec` contains `0x1e00` (expected `0x004a`); its low and high bytes were written at frame 2203, after initial writes at frames 2040 and 2047. Adjacent cells show both `0x1e00` and expected-looking `0x004a/0x004b` values. This indicates the next source-level investigation should follow the original block-draw routine's conditional blank writes and the exact world-to-ring coordinate mapping. It is not yet safe to “correct” these words in the presentation renderer because the live game may intentionally blank cells outside the active map.

The longer object/transition exercise did not complete within the execution window. It reached at least frame 3900 but stalled in the same Stage 1-1 scene (`layout=0x002b472e`, camera `953`, Sonic X `1001` from frame 2700 onward), so it is not valid evidence of a level exit or scene transition. This exposes a harness limitation: the current route/automation reaches a stationary state and must be revised before object spawn-distance or transition-reset claims can be verified. Sprite drawing code in `draw_sprite_plane()` supports translated widened-view coordinates and left-side overflow markers, but game-side object activation/spawn remains outside that renderer and is not expanded by this code alone.

Validation: Debug CTest 13/13 passed; ASan/UBSan CTest with leak detection 13/13 passed. No gameplay rendering logic was changed in this diagnostic pass. Overall progress remains 55% because root-cause correction, bidirectional streaming-boundary verification, real transition verification, and object spawn-distance tests are still outstanding.

### r35: correlate mismatch writes with the original draw routine

Inspected the disassembly around `SomeLvlDraw` (`0x291BD1` / nearby `0x291BF0..0x291C85`) and `sub_291AE2` (`0x291AE2..0x291B8D`). `SomeLvlDraw` computes block-list offsets from the level header and writes tile-map rows/columns; `sub_291AE2` has a separate path when the target VRAM destination is below `VDPScroll2Map`, where it reads SRAMWorkData mask bits and ANDs source tile words before writing them. This is important: some tile words are conditionally masked by per-block data, so a ROM-layout oracle comparison alone cannot automatically label every live blank-looking word as a renderer bug. The write-history records confirm the live bytes were written, but the current log does not include the CPU registers/source pointer needed to prove which branch or source word produced each byte. No correction was made without that evidence.

A further long-run exercise using `RUNRIGHT=1` also stalled at the same in-level camera position (`cam=953`, Sonic X `1001`) by frame 3300 and remained there through at least frame 3900; the sound command queue grew to a full 16 entries. This is a harness/gameplay-route limitation, not evidence of a scene transition. It reinforces that object-range and scene-transition verification need a better input route, ideally including jump/action inputs and a detectable transition marker. Plane 1 remained at 1000 permille oracle agreement in this run; plane 0 was 949 permille by frame 3300, demonstrating that a single static score is not enough to characterize the streamed edge.

Next diagnostic requirement: capture the CPU-side call-site/source address and the `SomeLvlDraw` inputs (WA, DE, BC, HL, QB, level-header pointer) for each write to the currently mismatched plane-0 ring addresses. Keep the capture bounded and opt-in. This should distinguish (a) intentional map blanking, (b) wrong world-to-ring calibration, and (c) a draw-frontier gap before any renderer logic is altered.

### r36: correct the world coordinates in mismatch reports

A fresh clean extraction/build of r35 confirmed that `WIDEMISMATCH` was reporting the unadjusted camera-relative tile coordinates while its oracle lookup used the calibrated `oracle_off_x`/`oracle_off_y` offsets. This made the printed `world=(x,y)` misleading by the exact calibration offset, even though the comparison itself used the adjusted coordinates. The diagnostic now prints the same calibrated world coordinates that are passed to the oracle. This is a diagnostics-only correction; it does not change rendering or calibration.

Reproduced at frame 2400 with `WIDE=1 WIDEMISMATCH=2400 WIDEWRITELOG=1 RUNLR=1 LEVEL_FORCE=1`: plane 0 remains 24/399 mismatched (952/1000 agreement in the final stats of this run), and plane 1 remains 1000/1000. Example mismatches now report calibrated world coordinates, e.g. world `(60,76)` at ring `(22,11)`, address `0x12ec`, actual `0x1e00`, expected `0x004a`. The trace confirms the mismatch address was written during streaming (frame 2203), but does not prove whether that blank is intentional in that world-space location. No renderer behavior was changed.

Validation from a clean configure/build with the supplied ROM: Debug CTest 9/9 passed. A separate AddressSanitizer + UndefinedBehaviorSanitizer build with `ASAN_OPTIONS=detect_leaks=1` also passed 9/9. This clean archive does not include external disassembly assets, so the clean run exposes 9 tests rather than the 13 available in the earlier asset-rich workspace. Scene-transition and object-spawn-distance verification remain outstanding; overall progress remains 55%.

### r37: repeatable write-history reproduction

Re-ran the bidirectional Stage 1-1 harness with `WIDE=1 WIDESTATS=1 WIDEMISMATCH=2400 WIDEWRITELOG=1 RUNLR=1 LEVEL_FORCE=1` through frame 2700. The frame-2400 mismatch sample reproduces exactly: plane 0 has 24/399 mismatches, concentrated in rows 9–11 (8 each); plane 1 has 0/399. Plane 0 reaches 994/1000 match by the end of the run; plane 1 remains 1000/1000. The byte history demonstrates both types of writes in the affected region: at addresses `0x1378..0x137e`, the streaming writes at frame 2219 change tile words from `0x1e00` to `0x006a/0x006b`, while neighboring addresses remain `0x1e00` after frame 2211. This is strong evidence of a real conditional/source-data difference between adjacent map cells, but still not enough to tell whether those blanks are intentional at the calibrated world positions. No rendering behavior changed. Clean build CTest passes 9/9; this environment's clean package omits the external disassembly assets needed by the expanded 13-test suite. Scene transition and object-spawn tests remain unverified because the route is still in the same scene.


### r38: capture original level-draw routine entry registers

Added an opt-in `WIDELEVELCALLTRACE=1` probe in `Machine::run_frame()` that records CPU PC, frame, SR, and WA/BC/DE/HL when execution enters `0x291BD1` (`SomeLvlDraw`) or `0x291AE2` (`sub_291AE2`). This is a call-entry snapshot, not a per-write CPU/source-pointer trace; it narrows the next disassembly correlation but does not yet identify the exact source word for each VRAM write.

Rebuilt and ran the same route to frame 2700. The probe recorded 424 routine entries, including repeated calls at frames 2218–2219 during the affected streaming window. For example, `SomeLvlDraw` at frame 2218 entered with `WA=0x0000000F`, `BC=0x00009EF8`, `DE=0x0000000F`, `HL=0x00000601`; its nested `sub_291AE2` calls used destinations around `0x96F8`–`0x9FF8` and changing WA values. This provides concrete call context, but mapping each row/column call to the mismatched plane-0 addresses still requires correlating the routine's internal stores and branch condition.

The repeated mismatch sample remains 24/399 on plane 0 and 0/399 on plane 1; final oracle agreement remains 994/1000 and 1000/1000 respectively. No renderer behavior was changed. Debug CTest passes 9/9. The route still does not establish a genuine scene transition or increased object spawn distance. Overall progress remains 55%.

### r39: correlate CPU stores with live plane-0 tile-map writes

Added the bounded, opt-in `WIDELEVELWRITETRACE=1` probe in `Machine::write_byte()`. It records the current TLCS-900 PC, frame, CPU-visible video address, K2GE map offset, byte value, SR and WA/BC/DE/HL for stores executed inside `0x291AE2..0x291C90`. The capture starts at frame 2100 and is capped at 512 records; it is restricted to the `0x1200..0x13ff` map window currently containing the plane-0 mismatches. The existing `WIDELEVELCALLTRACE=1` remains available for routine-entry snapshots.

The focused trace confirms that stores in the affected plane-0 map window are executed directly from the original draw helper at PCs including `0x291B86`, `0x291BB1`, `0x291BC2`, `0x291BCC`, and `0x291BD0`. At frame 2152, for example, the routine writes blank-looking words (`0x1e00`) as well as nonblank words to adjacent map cells. This makes conditional source/mask logic a concrete lead, but the 512-entry cap truncates the later records, so this run does not yet identify the exact writes to the frame-2400 mismatch addresses or prove whether each blank is intended. No renderer behavior changed.

Validation: Debug build succeeded; CTest passes 9/9. The route reaches frame 2700 without a hang. At frame 2400 plane 0 remains 24/399 mismatched and plane 1 remains 0/399; end-of-run agreement is 994/1000 and 1000/1000. Scene transition and object spawn distance remain unverified. Progress remains 55%.

### r40: target exact mismatch words in the live CPU-store trace

Added `WIDELEVELSTOREADDR=<hex-offsets>` to the opt-in `WIDELEVELWRITETRACE=1` diagnostic. The filter accepts comma-separated plane-map word offsets and captures both bytes of each selected word, avoiding the earlier broad-window trace cap before the interesting frames. The bounded trace cap is now 2,048 records; without the filter, the prior broad-window behavior remains.

Targeted run (frames 0–2700) used offsets `12ec,136e,1378,137a,137c,137e`. It produced 24 store records and passed the clean 9-test CTest suite. At frame 2202, the draw helper wrote `0x1e00` to offsets `0x12ec` and `0x136e` at PC `0x291B79` / `0x291BC2`; at frame 2218, the same helper wrote nonblank words `0x006a/0x006b` to offsets `0x1378..0x137e` at PCs `0x291BB1` / `0x291BC2`; at frame 2502, those offsets were written back to `0x1e00`. This directly confirms that the live draw helper alternates between nonblank and blank source values for the same ring addresses as the camera/streaming route advances. It still does not prove whether those values are correct for the calibrated world-space tiles, because the trace lacks the fully resolved source-world coordinate and mask-branch semantics.

No renderer behavior changed. Plane 0 still reports 24/399 mismatches at frame 2400, plane 1 reports 0/399, and the route still has not demonstrated a genuine scene transition or extended object spawn distance. Overall progress remains 55%.

### r41: correlate target stores with source pointers and world/block coordinates

Extended the opt-in `WIDELEVELWRITETRACE=1` record with `XIX/XIY/XIZ` and the draw helper's RAM scratch words at `0x667A`, `0x667C`, `0x667E`, `0x6680`, `0x6682`, plus the level-header pointer word at `0x508E`. This keeps the trace bounded and does not alter runtime rendering. The targeted trace now records the live source tile-map pointer (`XIY`) and the draw coordinates at the exact store.

In the reproduced route, offset `0x1378` is written as `0x006a` at frame 2218 with source pointer `XIY=0x002B2CBE` and draw coordinates `worldX=0x003C`, `worldY=0x003C`; it is later written as `0x1e00` at frame 2502 from a different source pointer `XIY=0x002AC9FE` and coordinates `worldX=0x001C`, `worldY=0x001C`. This shows that the same VRAM ring address is reused for different source blocks/world coordinates as scrolling advances. Therefore, the observed nonblank-to-blank sequence alone is not evidence of a bad tile write; ring reuse and world-coordinate calibration must be accounted for before labeling the oracle discrepancy a rendering defect.

Validation: Debug build succeeded; clean CTest passes 9/9. The frame-2400 comparison remains 24/399 mismatches on plane 0 and 0/399 on plane 1; final agreement remains 994/1000 and 1000/1000. The current route still does not demonstrate a genuine scene transition, and extended object spawn distance remains unverified. No renderer behavior changed. Overall progress remains 55%.

### r42: characterize the mismatch geometry after source-coordinate tracing

Repeated the exact frame-2400 oracle comparison and the target-address CPU-store trace from the r41 source tree. The plane-0 mismatch patch is structured rather than random: on each of rows 9–11, world columns 60–63 contain live blank words where the oracle expects alternating `0x004a/0x004b`, `0x005a/0x005b`, or `0x006a/0x006b`; columns 66–69 show the inverse pattern, with those nonblank words live where the oracle expects `0x1e00`. Columns 64–65 between the two groups match. Plane 1 has no mismatches in the same sample.

This paired inverse pattern suggests a localized horizontal alignment/source-block discrepancy in the oracle-versus-live comparison, but it does not yet prove a six-tile global calibration error: the remaining ring cells match, and the live draw helper records different block/source pointers at the same ring address over time. Do not globally adjust the plane offset based only on this patch. The next experiment should compare the source block and mask rows for the two four-column groups, and check whether the oracle's decoded map uses the same block/mask interpretation as the live `sub_291AE2` path.

Validation: repeated route exits normally at frame 2700; frame 2400 remains plane 0 24/399 mismatches and plane 1 0/399; final oracle agreement is plane 0 994/1000 and plane 1 1000/1000. Clean CTest passes 9/9. No renderer behavior changed. Genuine scene transition and object spawn distance remain unverified; overall progress remains 55%.

### r43: validate the inverse patch against the active ROM layout

Decoded the active layout descriptor reported by the frame-2400 run (`0x002B472E`) directly from the ROM using the same `0x200000` CPU-to-file mapping as `layout_oracle.h`. The descriptor resolves to a 192×37 block map, tile-block table `0x002AC9EA`, plane-0 block-ID map `0x002A926A`, and plane-1 block-ID map `0x002A5AEA`. At calibrated map row 76–78, columns 60–63 are block `0x0316`, whose tile words are `0x004A/0x004B`, `0x005A/0x005B`, and `0x006A/0x006B`; columns 64–71 resolve to blank block `0x0000` (`0x1E00`).

This independently reproduces the oracle's expected pattern and confirms that the inverse live-map patch is not caused by a mistaken ROM file offset or by the layout descriptor pointing at another map. The source data itself says the pattern belongs at x=60–63, while the live ring at the same calibrated coordinates has it at x=66–69. The remaining candidates are the live writer's effective source/destination mapping (including the special masked path), or the renderer's absolute coordinate calibration specifically at this streaming frontier. No global offset or renderer behavior was changed: the evidence is still a localized sample and cannot safely justify a broad transform.

Next: correlate the captured source pointer `XIY` and scratch world coordinates with the source block table and exact branch at each targeted store; add a block-ID-aware mismatch diagnostic if needed. The existing frame-2400 sample remains 24/399 mismatches on plane 0 and 0/399 on plane 1; final native agreement is 994/1000 and 1000/1000. Clean CTest remains 9/9. Real scene-transition and extended object-spawn-distance validation remain outstanding. Overall progress remains 55% pending a verified player-facing fix.


### r44: block-aware mismatch diagnostics and streaming handoff

Added a diagnostic companion to the ROM map oracle that returns the block ID for each expected tile. `WIDEMISMATCH` now includes `block=NNNN` and a `detail` flag for every reported mismatch, without changing tile selection or rendering. This removes ambiguity about whether the expected word came from a nonblank source block or a blank map block.

The frame-2400 route now reports, for example, world `(60,76)` as live `0x1e00` versus expected `0x004a` from block `0x0316`, and world `(66,76)` as live `0x004a` versus expected `0x1e00` from block `0x0000`. The same inverse pairing repeats on rows 77 and 78. This supports a localized live-writer/destination-coordinate or streaming-frontier issue; it still does not justify a global offset adjustment. Plane 0 remains 24/399 mismatched and plane 1 remains 0/399 at frame 2400. Final agreement remains 994/1000 and 1000/1000. Clean CTest passes 9/9.

Streaming follow-up: use this block-aware signal to validate the expanded side tiles against the native live map as the frontier advances, then test forward/reverse movement and vertical movement. Keep native center authoritative and do not force oracle tiles into the renderer where the live map is demonstrably different until the source/destination mapping is resolved. Genuine scene transition and object spawn-distance validation remain open. Overall progress remains 55%; this checkpoint improves diagnostics but does not claim a player-facing streaming fix.


### r44 follow-up: runtime override telemetry and reverse-scroll sample

Added per-plane counters for native/live-map disagreement overrides captured during native rendering and later consumed when the same world tile is drawn through the ROM-oracle side path. `WIDESTATS=1` now reports `override_captures` and `override_uses`, making this fallback behavior measurable instead of inferred. In the 3,000-frame forward/reverse route, plane 0 recorded 7,918 override captures and 70,284 override uses; plane 1 recorded zero for both. The counters are cumulative and diagnostic-only.

The reverse-scroll sample at frame 2700 reduced plane-0 mismatches from 24/399 at frame 2400 to 2/399; plane 1 remained 0/399. The two remaining plane-0 discrepancies are at world x=34, rows 72–73: the oracle expects `0x1e01`/`0x1e03` from block `0x0314`, while live memory contains `0x1e00`. These words are consistent with a masked/conditionally blanked tile path, so the next diagnostic must correlate the source block with the special `0x291AE2` branch and its mask data before treating them as streaming defects. This is a new targeted lead, not yet a proven explanation.

Validation: rebuilt successfully; clean CTest passes 9/9; 3,000-frame route exits without a hang. The route still does not demonstrate a genuine scene transition or increased object spawn distance. No visual renderer behavior was changed. Overall progress is now estimated at 56%: diagnostic coverage is improved, but player-facing widescreen acceptance remains incomplete.

### r46: source/destination call-site correlation (diagnostic only)

Repeated the targeted store trace for physical map word offsets `0x11F8` and `0x1238` and added a bounded call-site sample during the same deterministic route. The target word at physical offset `0x1238` is written by PC `0x291B86` on frames 2218 and 2502, with value `0x1E00`; the scratch `worldX/worldY` values differ (`0x003C` versus `0x001C`) while `XIY=0x002AC9F6` remains constant. This confirms physical ring reuse for different source/world coordinates, but the captured write alone does not establish whether mask bits are suppressing a nonblank source tile.

At frame 2536/2546 the call trace shows `0x291BD1` entering with `WA=0x92490004` / `0x92490003`, `BC=0x010096E0` / `0x010096D8`, and `HL=0x00000601`; its nested `0x291AE2` calls include source pointer `WA=0x002A926A` (the plane-0 block-ID map) and tile/map writes across offsets `0x90E0`–`0x9FE0`. This ties the active call chain to the expected plane-0 map table but does not yet capture the branch condition or mask source responsible for the two masked-word mismatches. No renderer behavior changed and no source/destination transform was guessed.

Validation: targeted route exits 0; clean CTest passes 9/9. The two frame-2700 plane-0 mismatches remain the current narrow target; plane 1 is clean in that sample. Genuine second scene transition and object spawn-distance acceptance remain open. Overall progress stays 56% because this pass improved trace correlation but did not land a verified visual fix.

### r47: capture the two previously missed boundary addresses

Fixed a range-filter bug in the opt-in `WIDELEVELWRITETRACE` probe: targeted captures were still constrained to CPU addresses `0x9200..0x93ff`, so a request for map offset `0x11f8` (CPU address `0x91f8`) silently produced no record. When `WIDELEVELSTOREADDR` is explicitly supplied, the probe now honors requested addresses across the full video-map range; the default broad trace remains bounded to its original `0x9200..0x93ff` window.

The corrected trace now captures both remaining mismatch words. At frame 2502, CPU address `0x91f8` is written at PC `0x291B68` from source pointer `XIY=0x002AC9EE`, and CPU address `0x9238` is written at PC `0x291B86` from `XIY=0x002AC9F6`; both writes store `0x1E00`. Those source addresses are in the ROM tile-block table's initial blank block (`block 0`), while the independent world-coordinate oracle expects `0x1E01`/`0x1E03` from block `0x0314` at world `(34,72)` and `(34,73)`. The writer's scratch coordinates at that later store are `worldX=0x001C`, `worldY=0x001C`, with `maskRow=0x0048`, `maskBit=0x000E`.

This closes a trace-coverage gap and proves the native game writer selects blank-block source words for the physical ring slots in question. It still does not establish whether the writer's source coordinate epoch or the renderer's world-coordinate calibration is wrong; the routine's scratch coordinates do not directly match the oracle's calibrated world coordinates. No rendering behavior was changed. Debug CTest passes 9/9 and the 3,000-frame route exits normally. The remaining plane-0 sample is still 2/399 mismatches at frame 2700; plane 1 remains clean. Real scene-transition and extended object-spawn-distance tests remain outstanding. Overall progress remains 56%.

### r48: prevent blank ring slots from overriding ROM side tiles

The r47 mismatch investigation found a real renderer-side issue. At frame 2700, the native map ring held `0x1E00` for the two boundary cells while the ROM oracle resolved them to `0x1E01` and `0x1E03` in block `0x0314`. The widened renderer correctly selected the oracle because these tiles straddle the native viewport edge, but the world-keyed live override cache then replaced the oracle word with the blank ring word (`override=1`). The tile patterns confirmed these are not equivalent: tile 0 is all zero bytes, while tiles 1 and 3 contain nonzero pattern bytes.

Changed the override policy in `extended_tile_mapping.h` / `k2ge.cpp`: a live override can replace a nonblank ROM tile only if its tile-pattern index is nonzero. A blank live-ring slot can still represent a valid blank when the ROM tile is blank. Nonblank live overrides remain available for dynamic map changes. Added assertions to `test-widescreen-geometry` for the blank/nonblank cases.

Verification on the ROM-driven 3,000-frame forward/reverse route:

- Clean build completed.
- CTest passes 9/9.
- Route exits 0, with no hang and no active session at end.
- At frame 2700, trace confirms the widened renderer chooses `0x1E01` and `0x1E03` from the ROM oracle instead of the blank `0x1E00` ring word (`override=0`, `side=1`).
- The native-ring comparison still reports 2/399 mismatches on plane 0 and 0/399 on plane 1. This is expected diagnostic evidence that the native ring itself remains blank at those slots; it is not proof of a visible widescreen defect because the side-render path now selects the correct ROM tile.
- Frame-2700 plane-0 oracle match remains 994/1000 and plane 1 1000/1000. This score measures the native ring, not the extended rendered output.

This fixes the identified blank-override failure mode, but full widescreen acceptance remains open: scene-transition continuity, vertical motion, extended object spawning, and a second genuine transition still require verification. The ROM is not included in the archive.

### r49: verify the corrected side-render selection independently of native-ring mismatch counters

Repeated the full 3,000-frame forward/reverse ROM-driven route with `WIDEORACLETRACE=1`. At frame 2999, the side renderer selected ROM word `0x1E03` for calibrated world tile `(28,8)` while the physical ring word remained `0x1E00`; the trace explicitly reports `chosen=1e03 override=0 side=1`. At frame 3000, it selected `0x1E01` for `(28,7)` and `0x1E03` for `(28,8)`, again with `override=0`. This independently confirms the fixed selection path is active during the widened side draw, not merely in the unit helper.

Rebuilt the current source and reran CTest: all 9/9 tests pass. The 3,000-frame route exits 0 and reports no hang. Native-ring telemetry still reports the known 2/399 plane-0 discrepancies at frame 2700; this counter compares the original physical map ring against the ROM oracle and should not be used as a proxy for side-render correctness. Plane 1 remains 0/399 mismatches in that sample.

Remaining release acceptance: collect actual rendered-output comparisons or screenshots across vertical movement and multiple edge/frontier positions; verify continuity through a second genuine scene transition; validate rings/enemies/monitors at expanded viewport edges. The side-tile override defect is fixed and directly traced, but overall widescreen implementation is not yet complete. Overall progress estimate: 60%.

### r50: correlate source words and scratch coordinates at the mismatch write sites

Rebuilt the current source and reran the route with targeted `WIDELEVELWRITETRACE` filters for physical map offsets `0x11F8`, `0x1238`, `0x12EC`, and `0x12F8`. This captures the writer's registers and scratch words at the exact byte stores, rather than only at routine entry. At frame 2218, the writes to `0x11F8` and `0x1238` again store blank word `0x1E00` from source pointers `XIY=0x002AC9EE` and `0x002AC9F6`. At the same frame, `0x12F8` is written as nonblank tile `0x004A` from `XIY=0x002B2CAE`, showing the draw helper is using different source tables/epochs for adjacent physical regions during the same frame. At frame 2202, offset `0x12EC` is written blank from `XIY=0x002AC9F2`.

The scratch values at the stores are `blockX=0x0030`, `worldX=0x003C`, `worldY=0x003C` for the frame-2218 blank writes, while `maskRow` differs between the adjacent stores (`0x0048` versus `0x004C`). These are not the same coordinate representation as the calibrated oracle world tiles, so the raw scratch values cannot safely be used as a direct world-coordinate correction. The source pointer at `0x002AC9EE` resolves to the blank-block table region, whereas the oracle's expected words for the affected calibrated positions resolve through nonblank block IDs. This strengthens the diagnosis that the mismatch lies in the draw routine's source/block-selection context or the mapping between its coordinate epoch and the oracle, but does not yet prove which branch or transform is incorrect.

No renderer coordinate change was made because the trace does not yet justify one. Build completed and CTest passes 9/9. The targeted 2,425-frame route exits 0 without a hang. Widescreen release acceptance remains incomplete: the native plane-0 discrepancy needs root-cause proof, and actual side-pixel comparisons, vertical motion, a second genuine scene transition, and extended object visibility/spawn distance remain outstanding. Overall progress remains 60%; diagnostic precision improved, but no new gameplay fix is claimed.

### Transition work follow-up: explicit transition/stall telemetry

Added opt-in `TRANSITIONTRACE=1` instrumentation to `spa-headless`. It records changes to the game-owned level-layout pointer (`0x508E`) and widescreen scene gate, and periodically reports camera X, Sonic X, and consecutive stationary frames. The final summary includes layout changes, gate changes, and maximum stationary duration. This avoids counting a long frame run as transition coverage when the route has actually stopped moving in one stage.

Validation on the supplied ROM:
- Debug build succeeds; CTest passes 9/9.
- A 2,850-frame forward route exits normally with no emulator hang.
- Telemetry observes the initial transition from no layout (`0x00000000`) to Stage 1-1 (`0x002B472E`) at frame 1907. The gate toggles during startup/initialization, but the layout pointer does not change again, so this is **not** evidence of a second genuine scene transition.
- By frame 2700, camera X and Sonic X have stopped advancing for hundreds of frames while the same layout pointer remains active. The route is therefore unsuitable for claiming transition continuity and needs a better stage-exit input sequence.

No gameplay rendering logic was changed. This is a harness/diagnostic improvement that makes false transition claims less likely and gives the next route investigation an objective stall signal. Transition acceptance and expanded object visibility remain unverified.

### Transition route experiment (2026-10-18)

Added `tests/gameplay-route-transition.txt`, an alternate controlled route that holds Right and taps B periodically. Compared with the prior Right+A/jump route, this route advances farther into Stage 1-1 (camera X reached 1052; Sonic X reached 1102 by frame 2700). At frame 3000 the camera reset to X=0 while Sonic's world X read 1384; the widescreen scene gate later fell at frame 3250, but the level-layout pointer remained `0x002b472e` throughout. Captured output after the reset is blank, so this run is **not** accepted as a genuine scene-transition pass. It more likely exposed a death/respawn or scene-state failure that must be distinguished from level completion. The experiment confirms the route is more useful for stress-testing state changes, but still cannot validate transition continuity.

Verification rerun after adding the route: CTest 9/9 passed. No gameplay rendering behavior was changed.

## Transition trace reliability correction (2026-10-18)

The camera-reset trace now reads the lives byte at the same direct memory index used by the headless harness's existing ring/lives memory access. The previous diagnostic expression subtracted the work-RAM base from this low-address field, producing an out-of-bounds read and an unreliable lives value. This was a diagnostics-only bug; no game memory, camera, scene gate, or renderer behavior was changed.

Rebuilt `spa-headless` and reran CTest: all 9/9 tests pass. Repeated the bounded transition route through frame 3400. The corrected trace reports lives=7 at the camera reset (frame 2950), with camera 1336→0, Sonic X=1384, Y=501, rings=99, level=1, player state `0x20`, and unchanged layout pointer `0x002B472E`. The scene gate turns off at frame 3250, and the frame-3300 capture is largely blank. This is consistent with the route entering a player/death/fall state, but is not sufficient to assert the exact game-state cause or a successful scene transition. Do not treat it as a renderer fix or transition acceptance pass.

Development-path optimization: use a bounded route ending around frames 3000–3400 for this specific reset regression instead of repeatedly running 6000+ frames. It reproduces the reset and gate-off event with substantially less runtime. Keep the independent 2400/2700 tile-oracle checkpoints for streaming regressions, and require a changed layout pointer plus valid rendered frames before marking scene-transition continuity as verified.

### Freeze-before-camera-reset probe (2026-10-18)

Added opt-in `TRACEWINDOW=1` telemetry to `spa-headless`, limited to frames 2800–3000 at 10-frame intervals. It logs the actual input byte, player coordinates, horizontal/vertical velocity, ground speed, angle, flags, action byte, camera position and limits, layout pointer, level, rings, and lives. This is diagnostic-only and does not alter game state.

On the supplied ROM with `WIDE=1 LEVEL_FORCE=1` and `tests/gameplay-route-transition.txt`:
- Frame 2800: Sonic is still moving (X=1361, Y=508; camera X=1306).
- Frame 2810: Sonic reaches X=1384, Y=501; then coordinates and movement values remain identical through frame 2940 despite continued route input.
- Frame 2950: camera X and both camera limits change from 1336 / 119:5865 to 0 / 0:0, while player state remains `0x20`, position remains X=1384/Y=501, and layout remains `0x002B472E`.
- A reverse-input probe switches to Left at frame 2820. The player still remains frozen at X=1384, and the same camera reset occurs at frame 2950. This rules out simply holding Right against a wall as a sufficient explanation; it does not by itself identify the game routine or CPU state responsible.

Build and current archive CTest suite pass 8/8. This archive's configured suite contains eight tests (the prior workspace reported nine), so counts should not be compared without checking the configured test inventory. No gameplay/rendering logic was changed. Next investigation should instrument the player action/update routine and identify writes to camera-limit RAM `0x507A`/`0x507C`; transition acceptance remains blocked until root cause and valid scene change are demonstrated.

### Dense freeze-edge trace (2026-10-18)

Added opt-in `FREEZETRACE=1` sampling every frame from 2770 through 2840. This makes the transition into the frozen player state visible without dumping all RAM or slowing the run with full-memory instrumentation. The trace includes input byte, player X/Y, horizontal and vertical velocity, ground speed, angle, flags, action/substate bytes, camera position and limits, level, and layout pointer. It is diagnostic-only.

Build succeeded. Bounded run to frame 2850 completed successfully and CTest passed 8/8 in this workspace. Trace confirms motion continues at frame 2809 and by frame 2810 the player is at X=1384/Y=501 with xvel=288, yvel=0, ground speed=256; those values remain frozen while input remains present. Camera and limits remain valid through frame 2940, then reset at 2950. Reverse input was already tested and does not recover the player. This narrows the initial failure to player/gameplay update before camera reset, but the trace still does not establish which routine causes it. Do not patch game behavior based only on these values.

## r64 diagnostic hardening (2026-10-19)

- `tools/check_gameplay_frames.py` now reports contiguous numbered blank-frame runs, rather than only independent per-file flags. This makes the five-frame black run at captures 4633-4637 explicit.
- Uses Pillow's non-deprecated flattened pixel accessor.
- Added a regression test for consecutive-frame grouping.
- Verification on the recovered checkpoint: Release build clean/no-op after source-only tool changes; CTest 11/11 passed. This is diagnostic hardening only; the black frames remain unfixed and no real level exit is verified.

### Blank-scene diagnosis (r65)

`tools/analyze_blank_scene.py FIRST LAST super_log.csv transition.log` correlates a known blank-frame window with nearby player-state rows and `TRANSITION` events. It intentionally reports correlation only; it does not infer causality from a camera reset or layout-pointer change. The route capture on 2026-10-19 showed a camera reset at frame 2951, a long stagnant interval, then a layout/gate change around frame 4633 while the captured output was blank. This sequence is a strong diagnostic lead, not proof that any one event causes the blank output.

### Latest widescreen A/B diagnostic (r66)
See `docs/R66_WIDESCREEN_AB_DIAGNOSTIC_2026-10-19.md` for a reproducible comparison of the same route with widescreen off/on. The current capture has a shared black-frame interval in both modes, so the failure is not yet attributable solely to the extended renderer. Build 100 remains gated on a verified genuine level transition and independent tile/object checks.
