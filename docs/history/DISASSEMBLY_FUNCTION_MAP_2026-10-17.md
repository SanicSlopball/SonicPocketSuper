# Sonic Pocket Adventure — Disassembly Function Map (2026-10-17)

This map is derived from the supplied `SonicPocketAdventure_disasm+tools/disassembly/spa.asm`. It is a navigation aid for native reimplementation, not a claim that the routines have already been ported.

## High-value entry points and data

| Area | Symbol / address | Evidence and migration significance |
|---|---|---|
| Main task scheduler | `MainLoop` (label around `spa.asm:1515`) | Loads task callback through `XIZ`, calls it, advances task pointer, loops. Native engine should replace task scheduling with explicit scene/system updates rather than emulate this task list. |
| Level metadata | `LevelStruct` macro (`spa.asm:47`), `LevelHeader` (`:57`), `LevelObject` (`:79`), `Object` (`:92`) | Gives original data-record layouts. Keep parsing separate from runtime simulation and validate all offsets/lengths. |
| Camera/world state | `Plane1_PosX=0x5056`, `Plane1_PosY=0x5058`, `Plane2_PosX=0x506C`, `Plane2_PosY=0x506E`; limits and enable mask near `0x5088` | Two independent scroll planes and per-axis camera limits. Native renderer must use world coordinates; do not preserve VRAM-ring guesses as the source of truth. |
| Player state | `PlayerObject=0x6708`, X fixed/integer fields near `0x6719/0x671A`, Y near `0x671D/0x671E` | Useful for extracting reference snapshots from the interpreter oracle. Native state should use named fields rather than raw RAM offsets. |
| Level initialization | `InitLevel` around `0x291833` (`spa.asm:10236`) | Saves level-header pointer, computes pixel height, initializes camera/palette/RAM, loads tile graphics. First candidate for mapping level lifecycle. |
| Camera initialization | `InitCamera` (`spa.asm:10263`) | Uses level block dimensions; legacy limits subtract 224 px horizontally and 216 px vertically (screen dimensions plus 64 px margin). These are legacy viewport assumptions, not the native 16:9 world bounds. |
| Tile graphics load | `LoadLevelTiles` (`spa.asm:10282`) | Counts collision entries through `0xFFFF`, then copies tile data to pattern memory. Native extractor should validate collision terminator and corresponding tile-data length. |
| Camera limits | `ResetCameras`, `SetCameraPos`, `GetCameraPos`, `SetCameraLimits`, `RefreshCameras`, `RefreshPlaneCam` (`spa.asm:9452–9670`) | Camera movement uses 8.8 fixed-point speed accumulators; clamps both axes to configured bounds. Port fixed-point behavior before optimizing. |
| Scroll-register update | `RefreshScroll`, `RefreshScrReg` (`spa.asm:9670–9683`) | Writes plane X and negated Y offsets to VDP registers. This is renderer-specific and should not exist in the final native render path. |
| Sprite transfer/culling | `CopySprites`, `CopySprToVDP`, `CopySpr_Single`, `CopySpr_Multi` (`spa.asm:3994–4130`) | Original sprite visibility and clipping logic is tied to the old viewport. Native rendering should cull against the actual expanded viewport without shifting sprite/world positions. |
| Player action dispatcher | `DoPlrMainAction` (`spa.asm:19442`) | Central player action checks include death pit, background death, water and other player-state logic. Trace this before reimplementing state transitions. |
| Player locomotion | `Plr_Walking` (`spa.asm:14062`), `Plr_Rolling` (`:14103`), `Plr_Jumping` (`:15330`), `Plr_Floating` (`:15387`), `Plr_CalcXYSpeed` (`:13988`) | Entry points for ground/air movement and speed calculations. Preserve integer widths, signedness, subpixel fractions and update order. |
| Rings / timer | `AddRings` (`spa.asm:18633`), `InitRemLvlRings` (`:20014`), `CheckTimeOver` (`:24049`) | Native player state must reproduce ring counts, remaining-level-ring logic, timer/death behavior and event order. |
| Death handling | `CheckDeathPit` (`spa.asm:18975`), `CheckBGDeath` (`:18991`), `CheckWater` (`:19147`), `DoDeath` (`:18922`) | Required for Super Sonic deactivation and native death/respawn parity. |
| Object streaming | `LoadLvlObjects` (`spa.asm:24868`), `LoadObjects` (`:24908`), `InitializeObj` (`:25075`) | Object list is screen-bucketed. Loader visits current screen and neighboring X/Y screen buckets, then checks object distance against fixed 4:3 bounds (X: 288, Y: 280 with 64 px margin). This explains why widening just sprite culling does not provide robust widescreen object coverage. |
| Object offscreen policy | `Obj_OffScrnKill` (`spa.asm:25301`) | Must distinguish simulation lifetime from rendering visibility in the native engine; blindly enlarging the old cull threshold is not a complete solution. |
| Boss camera | `DoBossCam_X` (`spa.asm:27446`), `DoBossCam_Y` (`:27465`), `LoadBossCamera` (`:27603`) | Boss-specific camera behavior needs explicit native support rather than assuming normal level camera rules. |
| Special stage | `LoadSpcStage` (`spa.asm:36009`), `DoSpcStgScript` (`:37108`) | Separate gameplay path; don't treat it as ordinary side-scrolling level geometry. |
| HUD / ring animation | `DoHUD_Main` (`spa.asm:22488`), `DoRingAnimation` (`:23687`) | HUD should be anchored to viewport coordinates while world content follows the camera. |

## Key conclusions for widescreen

1. `InitCamera` derives horizontal camera maximum from `level width * 32 - 224`, a value specific to the original 160-pixel viewport plus a 64-pixel margin on each side. A native viewport must calculate camera constraints using world dimensions and the chosen viewport width; blindly applying the legacy constant can stop the camera too early or expose invalid edges.
2. `LoadObjects` traverses screen buckets around the current camera, but the final activation window is hard-coded to original-screen values. Widescreen needs a world-space activation radius/window that is independent of rendering visibility. Object records should not be lost merely because the original 4:3 screen did not cover them.
3. The original game has two scroll planes. The native renderer must preserve per-plane parallax semantics while obtaining tile content from world/layout data, not from the current contents or history of a circular hardware tile map.
4. Scene changes should invalidate/rebuild derived render chunks and object-query caches as a single transition. Keep the original scene state and data tables as authoritative input.
5. For parity, compare the central 160x152 crop at matched player/camera states first; only after it matches should side regions be accepted as correct.

## Feature migration notes from Build204

Build204's `src/port/hooks.cpp` confirms that Super Sonic is currently injected at instruction addresses including death/drowning, player sprite selection, attack-state checks, movement acceleration, invincibility, invincibility-music suppression, monitor rewards, and hit-damage guard. Those are useful requirements and oracle points, but they must become native gameplay events/state transitions instead of address hooks.

The same file confirms that the current widescreen path modifies original camera limits, spawn X, object-range comparisons, and sprite clipping by patching ROM bytes or intercepting CPU execution. This is explicitly a compatibility prototype, not the desired final native renderer.

## Suggested native subsystem order

1. Deterministic fixed-point math + named `PlayerState`, `CameraState`, `LevelDefinition`, `ObjectDefinition`, `ObjectInstance` types.
2. Read-only parsers/validators for level header, tile data, collision data, palettes, object bucket lists, sprite/animation records.
3. One representative level loader and tile renderer with world-coordinate camera; test central 4:3 crop.
4. Ground movement, jump, collision, ring pickup, monitor/enemy interaction, death and respawn.
5. Object streaming based on world coordinates and expanded viewport; transitions invalidate derived caches.
6. Port cheat and Super Sonic state machine against Build204 behavior tests.
7. Additional level families, bosses, special stage, HUD/menus/audio, then enable 16:9 by default only after transition and route tests pass.

## Verification status

- ROM-enabled CTest suite in `build-rom-audit`: 4/4 pass (`k2ge_palette_override`, `super_sonic_session`, `widescreen_geometry`, `super_sprites`).
- These are tests of the current interpreter-backed port/hook helpers, not a native gameplay engine.
- The 7,600-frame headless smoke run is not a completed level-route test; it contains 30 hang frames and needs further investigation.
- No independent native game loop, native collision implementation, or verified 16:9 renderer exists yet. This map establishes where to start and what must be validated.

## Level-resource inventory follow-up

`tools/audit_level_resources.py` produces `docs/level_resource_audit.json` from the supplied disassembly's `level/` directory. It reports file presence, byte sizes, missing resource types, and zero-byte object-parameter files without assuming that every family must own every shared resource. Six zero-byte `ObjParams.bin` files were found (1-1, 4-1, 4-2, 5-1, 5-2, and 7); these may be intentional empty parameter tables and require format/reference verification before being treated as defects. The base zone files (2, 3, 4, 6) carry tilemap/collision/palette/tile data while numbered acts often carry their own block planes and object lists, so a family-level missing-file warning is not automatically a missing-game-data finding.
