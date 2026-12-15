# Sonic Pocket Adventure — Native Windows Port Migration

## Goal

Replace the current TLCS-900/H interpreter + NGPC hardware emulation runtime with a Windows-native gameplay engine while retaining the original game's art, level data, timings, game rules, and the existing port features (cheats and Super Sonic). The deliverable remains a playable Windows `.exe`; it must not execute original TLCS-900/H instructions or emulate the NGPC video/audio hardware in its final gameplay path.

This is a staged migration, not a claim that the native engine already exists. The current build is retained as the reference implementation until each native subsystem has parity evidence.

## Baseline audit (2026-10-17)

- The uploaded `sonic-pocket-port-build204.tgz` contains an interpreter-based port. `README.md` explicitly identifies the TLCS-900/H interpreter, K2GE video, T6W28 sound, Z80 core, and HLE BIOS.
- `CMakeLists.txt` builds `tlcs900`, `ngpc`, `port`, the SDL frontend, and a headless runner. No static recompiler or native gameplay engine is present.
- `src/port/hooks.cpp` contains the compatibility patch layer for Super Sonic and widescreen. Preserve it as reference material; do not make it the permanent architecture of the native engine.
- Existing baseline verification in this environment: configure and compile succeeded for all non-SDL targets; `k2ge_palette_override`, `super_sonic_session`, and `widescreen_geometry` passed. The ROM-dependent Super sprite test was not run because a cartridge image was not included with build 204.
- No cartridge image (`cartridge.ngc`) was present in the supplied build archive. The disassembly/tools archive is available, but source reconstruction and gameplay parity cannot be certified without a legally obtained matching ROM image and runtime captures.

## Target architecture

1. **Asset extraction / data manifest** — extract and validate level layouts, tile graphics, palettes, sprite frames, animation tables, object placements, collision maps, sound cues, and scene transitions from the disassembly/reconstructed data. Preserve provenance and offsets for each extracted resource.
2. **Native simulation** — implement fixed-width integer gameplay state, player physics, collision, rings/lives/timers, object updates, enemies, monitors, bosses, camera rules, death/respawn, and scene flow in ordinary C++ (no emulated CPU or hardware registers).
3. **Native renderer** — render tile layers, sprites, palettes, and effects directly to a host framebuffer/GPU. World coordinates are authoritative; the 16:9 viewport queries the world and object set rather than widening hardware sprite culling or synthesizing scenery from a draw-history cache.
4. **Native audio** — reproduce game music and sound behavior from extracted sound data or a documented compatible sound-data playback layer. Do not rely on the emulated T6W28 register model in the final path.
5. **Platform shell** — retain SDL for Windows input, windowing, controller support, audio output, and presentation. SDL is a platform library, not game emulation.
6. **Compatibility oracle** — keep the existing interpreter/headless runner available during development only. Compare player/world state, object events, rendered tile patterns, palette values, and sound-event traces at repeatable input checkpoints.

## Widescreen rules

- 16:9 is a camera/view change, not a stretch operation.
- The native world coordinate system is independent of output width. Tile rendering must query the correct world tiles for the whole visible interval every frame.
- Objects are activated based on world-space distance from the camera/player, with deterministic spawn/despawn rules; rendering and simulation visibility must not be conflated.
- Scene changes invalidate camera-dependent render caches atomically. A scene transition cannot carry stale tile rows or object lists from the prior scene.
- Use the original 4:3 image as a parity crop/reference. At the same world state, the central 4:3 region should match the reference; the extra side regions must show the correct adjacent world content.

## Feature preservation contract

The following are release gates, not optional polish:

- Existing F1 options and F2 cheat menu remain available; the S cheat remains in F2 and must not be added to F1.
- Super Sonic activation/deactivation, gold palette cycling, transformation presentation/SFX, speed behavior, invincibility stars and enemy-contact attack, ring countdown and zero-ring behavior, and death/drowning/boss deactivation remain correct.
- Invincibility music must remain suppressed while Super's invincibility trait is active; this must not disable the trait itself.
- Super Speed Shoes and Super Invincibility monitor rewards remain disabled while Super is active; shield reward behavior remains as specified by the existing implementation.
- Widescreen changes must not alter collision geometry, game timing, or the state of cheat options.

## Migration sequence and acceptance gates

### Phase A — Freeze and characterize (started)

- Keep an untouched copy of build 204 as the baseline.
- Run current unit tests and document which require a ROM.
- Capture repeatable reference states using fixed input routes and frame numbers for menus, early level movement, jumps, collisions, monitor rewards, Super activation, ring depletion, death/drowning, boss transition, and at least two scene transitions.
- Record checksums or structured values for player state, rings/timer, object events, palette, and frame output where possible.

**Gate:** deterministic baseline evidence exists; no current feature is silently treated as verified if the required ROM/gameplay run was not performed.

### Phase B — Extract data independently

- Build scripts/tools that parse the available disassembly and cartridge data into documented, testable asset tables.
- Add validators for level dimensions, tile references, sprite-frame bounds, palette indices, and object placement ranges.
- Compare extracted tile patterns against the current renderer and independent per-tile references.

**Gate:** data extraction is reproducible and every unsupported/unknown field is explicit.

### Phase C — Native vertical slice

- Implement one representative level slice in native C++: tilemap, camera, player movement, collision, rings, enemies, and transitions.
- Match the central 4:3 reference before enabling 16:9 side content.
- Implement a renderer whose visible area is derived from world coordinates, not K2GE plane/VRAM semantics.

**Gate:** repeatable gameplay segment runs without the TLCS-900/H interpreter or NGPC hardware emulation in the native path.

### Phase D — Port remaining game systems

- Expand the native engine across level types, special stages, bosses, menus, credits, save data, audio, and other characters.
- Port cheat behavior and Super Sonic as explicit native gameplay systems with automated tests, not instruction-address hooks.

**Gate:** all known routes/scenes have coverage, with no regressions against the reference traces.

### Phase E — Widescreen and release hardening

- Enable 16:9 by default only after side-tile, object-distance, vertical movement, transition, and exit tests pass.
- Verify the original 4:3 mode as a debug/reference mode.
- Test Windows builds, save handling, controller input, frame pacing, and distribution packaging.

**Gate:** clean build, test suite pass, documented real-gameplay test route, and explicit feature checklist sign-off.

## Immediate next work

1. Inventory the disassembly archive for usable level/sprite/palette data and document what can be reconstructed versus what still requires a ROM.
2. Establish a machine-readable resource manifest and validation tooling before implementing gameplay systems.
3. Define the native simulation/render interfaces so the current interpreter is isolated behind the reference adapter and cannot leak into the final native runtime.
4. Do not remove or rewrite the current Super Sonic hooks until their behavior has been captured as testable requirements and the corresponding native implementation passes the same scenarios.

## Important limitation

A source archive and disassembly are not proof of a complete native port. A playable native engine requires implementing the original game's behavior and data consumption, not just creating C++ classes with matching names. Progress should be reported by verified subsystem and gameplay acceptance gate, not a speculative percentage.
