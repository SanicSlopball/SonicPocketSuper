# Native port progress — checkpoint 2026-10-17 (continued)

## Progress estimate

**41% overall engineering progress (rough estimate, not a test score).** The existing interpreter build is a useful reference, but a full native game requires rebuilding almost every runtime system. This estimate weighs data pipeline, native simulation, renderer, audio, platform shell, compatibility testing, and release validation rather than counting files or tests.

## This checkpoint's completed work

1. **Level resource extraction/validation:** `validate_level_headers.py` parses 13 headers in `Levels.asm`; validates 26 block-plane files against dimensions; validates each block ID against its block map and each tile ID against its tile-pattern data; checks block-map records are 32 bytes, tile patterns are 16 bytes, and palettes are word-aligned. Latest report: 0 errors.
2. **Native simulation groundwork:** fixed-point, camera, and world-space object-window primitives remain separate from the interpreter. No Sonic-accurate physics or collision solver is claimed yet.
3. **Native renderer groundwork:** `LevelTileLookup` expands a world tile coordinate through the block plane and 4x4 tile entries; decodes tile ID, palette-bank bits, and flip flags based on the reference K2GE renderer. The indexed debug PGM renderer visualizes real level topology. It is not yet the final color renderer or connected to gameplay.
4. **Native audio:** not implemented; sound-driver data has been inventoried, but sequence playback must be reconstructed.
5. **Platform shell:** existing SDL3 Windows shell remains the interpreter reference. SDL3 was not found in this Linux environment; Windows GUI build/runtime remains unverified.
6. **Compatibility oracle:** all 7 CTest tests pass, including a real 1-1 plane/tile lookup test and ROM-driven Super sprite test. A 7,600-frame reference run completed with Super session active at the end; it did not demonstrate a level exit or transition parity.
7. **Widescreen and release:** world-coordinate viewport/object visibility primitives and a native data lookup exist, but not integrated into the live game. Native gameplay, transition invalidation, Windows GUI, controller/audio, and packaged `.exe` release gates remain open.

## Test evidence

- CMake build of available targets: passed.
- CTest: 7/7 passed.
- New level-data test under AddressSanitizer + UndefinedBehaviorSanitizer: passed.
- Resource validator: 13 headers, 26 plane files, 36 structured resource files, 0 errors; all observed plane block IDs and map tile IDs fit their corresponding tables.
- Reference ROM smoke: 7,600 frames, `WIDE=1`, Super activation requested at frame 1,800; process completed and session was active at final sample. This tests the old interpreter reference, not the native engine.

## Critical limitations

- The delivered executable still executes TLCS-900/H instructions and emulates NGPC video/audio. It does not yet satisfy the no-emulation goal.
- Indexed preview grayscale is a diagnostic view, not original colors. Exact palette-bank lookup and palette cycling remain to be decoded.
- Collision encoding, object parameter layouts, spawn semantics, animation/event scripts, audio, and transitions are not reconstructed.
- The new native parser has not yet been integrated with an SDL/GPU framebuffer or native simulation.

## Continued pass — native viewport rasterizer

**Updated overall estimate: 40%.** The percentage is a rough cross-system engineering estimate, not a test score.

- Added `src/apps/native_level_renderer.h`, an emulator-independent CPU rasterizer that takes a validated block plane, block tile map, 2bpp tile patterns, camera world coordinates, and arbitrary viewport dimensions. It samples pixels in world space, handles horizontal/vertical flips, clips at level boundaries, and returns indexed palette slots (`palette_bank * 4 + pen`). It deliberately does not claim RGB/color correctness because the `PalsPlane*.bin` resources are palette assignment lists rather than the live RGB444 color RAM snapshot.
- Added `tests/test_native_level_renderer.cpp` covering synthetic tile pens, palette-bank indexing, viewport clipping, bounds errors, and a real 480x240 viewport sample from level 1-1.
- Added `tools/render_native_view.cpp` as a command-line smoke utility for the first validated stage; it writes `native-level-view.pgm`. The generated view is indexed/diagnostic, not final colored output.
- Reconfigured and rebuilt in Debug mode so C++ `assert` checks are active (the earlier Release build used `-DNDEBUG`, which disables `assert`; that distinction is now explicitly accounted for).
- Debug CTest: 9/9 passed, including ROM-driven Super sprite regression, real level lookup, and real-data native viewport rendering. Native viewport test also passed when compiled with AddressSanitizer + UndefinedBehaviorSanitizer.

### Remaining limitations

The native rasterizer is not yet wired to the SDL window or live player state. Correct RGB palettes and palette cycling, collision maps, object record decoding, player physics, native audio, scene transitions, and Windows GUI/runtime testing remain unimplemented. Existing gameplay still runs on the TLCS-900/H + K2GE/T6W28 interpreter and therefore does not yet meet the no-emulation goal.


## Continued pass — scanline lookup optimization and flip coverage

- Optimized the indexed rasterizer to resolve each tile-map entry once per tile per scanline instead of once per pixel. This removes repeated block-plane/map lookups across the same eight-pixel tile while preserving the same world-coordinate sampling and clipping behavior.
- Added explicit horizontal/vertical flip sampling assertions to the renderer test, in addition to palette-bank, clipping, and real-resource coverage.
- Rebuilt Debug targets and reran the full available CTest suite: **9/9 passed**. Real disassembly-backed stage 1-1 renderer test remains enabled in this workspace.
- This is a renderer efficiency/correctness improvement only; it does not change the stated limitation that the renderer is not yet integrated into the live game loop.

## Continued pass — tile-to-collision profile indirection

- Added a validated loader for `*_Coll.bin`. Disassembly confirms `GetCollValue` strips tile-map flags, uses the tile ID to index this table, then uses the returned profile ID to select a shape in the shared ROM `CollisionData` table. The resource's final `0xffff` word is a terminator, not a collision profile.
- The loader validates word alignment and the terminator position, and rejects lookups for tile IDs without a profile. It intentionally stops at profile IDs: the profile geometry/angle lookup data and full collision solver are not yet ported.
- Real Stage 1-1 checks establish 447 collision-profile entries; every tile ID referenced by its block map resolves to an entry. This is stronger than merely checking that the collision file exists and avoids guessing at the collision-profile format.
- Debug build and full CTest suite: **9/9 passed** after this addition.

## r6 continuation: palette assignment loader
- Added `src/apps/native_palette.h` to parse the 16 palette IDs in a plane's `PalsPlane*.bin`, validate the terminator and palette collection bounds, and decode RGB444 words to RGB888 using the same channel order as K2GE.
- Added synthetic channel/assignment tests plus a real Stage 1-1 palette resource test. Debug CTest now passes 12/12 with the disassembly directory present.
- Important caveat: this is a data-loading foundation, not proof the SonLVL palette collection's four-word grouping exactly matches the live plane palette RAM at every level. The mapping must still be compared with the disassembly's `PalCollection` and captured K2GE palette RAM before wiring this into final rendering. The native renderer is still not connected to gameplay.


## Continued checkpoint — RGB output bridge

The native level renderer now has an explicit indexed-to-RGB conversion stage and writes portable PPM output. The palette is passed explicitly from the plane palette resource; this avoids conflating the extracted level palette mapping with live global palette RAM. Stage 1-1 generated both indexed PGM and RGB PPM previews. This validates the resource-to-color pipeline structurally, but final palette fidelity still needs comparison with gameplay/K2GE RAM. Debug regression suite: 12/12 passed with real disassembly resources.

## r8 continuation — collision profile table made consumable by C++

- Extended `tools/extract_collision_profiles.py` to emit both the normalized JSON audit and a deterministic C++ `constexpr` header from the disassembly's 56 shared `CollisionData` profiles. The header preserves profile offsets, both ten-sample surface arrays, and the `0x7f` no-surface sentinel.
- Added `src/apps/native_collision.h` for bounds-checked profile lookup and surface sample access. The helper explicitly treats `0x7f` as “no surface”; it does not yet apply tile flips, calculate surface angles, choose the active surface, or resolve player motion.
- Added a regression test for the flat sentinel profile, table size, valid surface sampling, and invalid profile/sample bounds.
- Debug CTest: **13/13 passed**, including all three real Stage 1-1 resource tests, collision-table extraction, and ROM-driven Super sprite regression.
- Overall estimate updated to **45%**. This is still a rough cross-system estimate, not a test score; the native gameplay loop and ROM-free standalone build remain major uncompleted milestones.

## r9 continuation — exhaustive collision-profile regression

- Expanded the native collision test from a basic reachability check to exhaustively inspect both 10-sample arrays for all 56 generated profiles. The test now confirms positive and negative geometry samples, preserved `0x7f` sentinels, and selected signed values/offsets directly from the disassembly-derived table.
- This strengthens confidence in the generated data representation without guessing at the collision solver's coordinate transforms or surface-selection rules. The helper remains data access, not full player collision behavior.
- Full Debug CTest with the supplied disassembly resources: **13/13 passed**. This includes the native renderer, RGB palette loader, all Super Sonic regressions, real Stage 1-1 resource checks, and the collision extraction test.
- Overall progress remains approximately **45%**: this pass improves verification quality, but does not materially change the major missing gameplay systems or ROM-free runtime milestone.

## r10 continuation — tile collision query and horizontal mirror

- Added `native_collision::sample_tile`, which resolves a tile ID through the level's `Coll.bin` lookup into the shared profile table and returns profile offsets plus a selected surface sample.
- Horizontal tile flips now reverse the ten-column sample index. Vertical flip is explicitly returned as metadata and is not guessed into a height/sign transform until the original runtime convention is verified.
- Added regression cases for ordinary and horizontally mirrored lookup, vertical-flip metadata, and out-of-range tile IDs. This is a usable native query primitive, not yet a player collision solver or world-coordinate resolver.
- Full Debug CTest with supplied disassembly resources: **13/13 passed**.
- Progress estimate remains approximately **45%**: this pass adds a useful collision query but does not complete native physics or connect the renderer to the playable frontend.

## r11 — collision coordinate convention

The original `GetCollValue` / `GetLevelTileXY` disassembly was traced directly. Collision queries use bottom-up object Y coordinates; `GetPosY_Invert` converts these to top-down level coordinates with `level_height_pixels - 1 - y` before selecting the block and tile. Added `LevelTileLookup::tile_at_world_pixel` to implement that verified coordinate transform with strict bounds checks, plus synthetic tests across 32-pixel block boundaries. This returns tile attributes only; it does not yet claim to reproduce collision response or slope resolution.

## r12 — correct horizontal collision flip semantics from disassembly

A closer reading of `TileID2CollVal` at `0x3985DA` corrected the prior assumption in `sample_tile`: the horizontal flip flag does **not** reverse the 10-sample index. Instead, the original routine selects the alternate 10-byte surface line (`ADD XIY, 10`) and increments the collision index (which the immediate caller ignores). Updated `native_collision::sample_tile` to keep the column unchanged and toggle the selected surface line when horizontally flipped. Regression tests now assert that behavior against profile 4. Full Debug CTest: **13/13 passed**, including the real Stage 1-1 resources, disassembly-backed extraction, and ROM-driven Super Sonic sprite test. This is still a query/data layer, not a complete collision solver.

## r13 — world-pixel collision lookup integration

Added `native_collision::lookup_world_pixel`, connecting the existing bottom-up world coordinate conversion to level tile lookup and collision-profile indirection. The result includes tile attributes, profile ID, tile coordinates, and within-tile pixel coordinates. It validates profile IDs immediately and intentionally does not convert profile samples into world-space heights until the original caller's coordinate/offset behavior is traced. Debug CTest: 13/13 passed, including disassembly-backed level/palette tests and collision extraction. This remains native-engine groundwork, not a playable native port.

### Collision mask indexing trace (continued checkpoint)

The disassembly around `GetCollDataPtr` (`0x39C026`) computes the 8x8
collision-mask byte index separately from tile/profile selection:
`row = 7 - (PosY & 7)`, `column = 7 - (PosX & 7)`, `index = row * 8 + column`.
The native collision helper now exposes this exact calculation as
`collision_mask_index`. Tests cover all corners, an interior coordinate, and
repeat behavior across an 8-pixel boundary. This is only the address/index
calculation; it does not claim that the current extracted 10-sample profile
representation is the full 64-byte mask or implement collision response.

## r15 — correct collision-mask representation (important data-model fix)

The previous extraction treated the first ten bytes of each collision-data pointer as a complete 10-sample surface profile. This was not justified by the assembly: `CollisonDef` stores two pointers (`DD field2`, `DD field6`), and `GetCollDataPtr` computes an index into an 8x8 region. The pointed-to labels (for example `byte_396EAA`, `byte_396EEA`, `byte_39702A`) are contiguous 64-byte masks. The 10-byte assumption truncated the source and misinterpreted bytes as a separate profile format.

The extractor and generated header now preserve both complete 64-byte masks for each of 56 entries. Mask bytes are emitted as unsigned 0..255 values (assembly `DB -1` means byte `0xff`), while the X/Y offsets remain signed. `native_collision::mask_byte` and `sample_tile` now query an exact mask byte through the traced reversed-index formula; horizontal flip switches the selected mask pointer without reversing the byte index, and vertical flip remains metadata pending the caller-level transform trace.

Added exhaustive checks that the index mapping visits all 64 bytes exactly once, every profile has 64 bytes per mask, sentinel masks preserve all 64 `0x7f` bytes, and representative raw bytes preserve their 8-bit representation. This is a correction to the data model, not a claim that native collision response is complete.

## r16 — world-pixel to raw collision-byte query

Added `lookup_world_mask_pixel`, which composes the verified bottom-up world-Y conversion, level tile lookup, tile-to-collision-table indirection, H-flip pointer selection, and the exact 8x8 mask index. It explicitly converts tile-local top-down Y back to bottom-up local Y for `GetCollDataPtr`; it does not invent a vertical-flip transform or a response/penetration rule. A new integration assertion exercises the full chain. Full disassembly-backed Debug CTest remains **13/13 passed**.

## r17 — exhaustive world-collision lookup regression

Expanded the synthetic collision integration test across every pixel in a 64×64 world (2×2 blocks), crossing 8-pixel tile and 32-pixel block boundaries. The test checks that world coordinates resolve to valid profiles and mask indices, and that the selected byte exactly matches the mask pointer chosen by the tile's horizontal-flip flag. Added an explicit out-of-range world-X assertion alongside the existing Y-boundary test. This is a data-query validation improvement; it does not implement player response, slopes, or vertical-flip semantics. Full disassembly-backed Debug CTest: **13/13 passed**.

## r18 — raw collision byte semantics from BGCollChk1

Traced the first collision caller at `BGCollChk1` (`0x39C026` onward). The byte value `0x7f` is tested as an empty/no-collision sentinel; other values with bit 7 set are treated as negative surface candidates by the `AND L,L` / `JR MI` path. The native data type was changed from `int16_t` to `uint8_t` for mask storage, preserving the original raw byte exactly, and small helpers now expose sentinel detection, high-bit surface classification, and signed-byte conversion. Tests cover `0x7f`, `0x00`, `0x80`, and `0xff`. These helpers deliberately do not claim to replicate the direction-specific scans and collision response in `BGCollChk1`–`BGCollChk4`. Full disassembly-backed Debug CTest: **13/13 passed**.


## r19 — directional collision scan predicates

Traced the conditional branches in `BGCollChk1`–`BGCollChk4`. The left/up-style routines (`BGCollChk1` and `BGCollChk3`) enter their candidate-hit branch when the sampled byte has its sign bit set, while `BGCollChk2` and `BGCollChk4` compare the byte as signed and branch on a positive value. Added separate `is_negative_scan_hit` and `is_positive_scan_hit` helpers, explicitly excluding the `0x7f` sentinel from both. Regression tests cover zero, sentinel, positive values, `0x80`, and `0xff`. These predicates are not a substitute for the scan loops, which still need exact stepping, sentinel skip, offsets, and response semantics.

## r20 — collision scan-step descriptors and graphics evidence

- Added `scan_step()` descriptors for the four disassembly-backed collision scan loops. They capture the ordinary byte-pointer and world-coordinate increments plus the correct negative/positive candidate predicate for `BGCollChk1` through `BGCollChk4`.
- Added regression checks for all four step directions. The `0x7f` sentinel's special row/column skip path is intentionally not flattened into this descriptor; exact skip-length accounting and caller response remain outstanding.
- Debug CTest: **13/13 passed**.
- Graphics evidence: `docs/NSI1_plane2_indexed_debug.png` shows a wide extracted Stage 1-1 scenery plane. It is an indexed diagnostic visualization, not integrated gameplay or proof of final RGB palette fidelity. A direct headless ROM capture only reached the SEGA boot logo in the tested 120-frame run, so no gameplay screenshot is claimed.
- Progress estimate remains approximately **54%**. This is a rough engineering estimate; no increase is claimed because the renderer is still not integrated into the native gameplay loop.

## r21 — collision caller and fallback trace

- Audited `sub_39B508`, `sub_39B62B`, `sub_39B664`, and hitbox fallback routines `sub_39BEBF`, `sub_39BF02`, `sub_39BF45`, `sub_39BF88` against the disassembly.
- Added a caller trace document identifying when collision scan corrections alter player position/velocity, how the two-probe wrappers choose corrections, and which hitbox flags correspond to each directional fallback.
- This is verified analysis/documentation, not a native physics implementation. No new progress percentage is claimed because the playable gameplay loop remains unintegrated.

## r22 — paired collision-probe selection

- Implemented and tested a native helper for selecting the smaller or larger of two collision corrections while preserving the selected candidate's surface/angle byte.
- Covered both-hit, first-miss, second-miss, and both-miss cases in `test_native_collision`.
- Clean Debug build succeeded; 9/9 tests passed. This helper is deliberately not wired into live player movement until exact caller polarity and response effects can be verified.

## r23 continuation — inclusive two-probe tie handling

- Corrected the native paired-probe selector to choose the second probe when corrections are equal. This follows the original `CP HL, IX; RET GE` / `RET LE` control flow in `sub_39B62B` and `sub_39B664` and preserves the second probe's surface byte.
- Added explicit equal-positive and equal-negative correction tests with different surface bytes, so tie behavior cannot regress silently.
- This fixes a confirmed assembly mismatch in the native collision helper. It does not imply that native collision scanning or player movement is integrated.

## r25 — bounded collision scan and sentinel skip

- Implemented `scan_line()` as a bounded native model of the common `BGCollChk1..4` scan loop. It uses a caller-provided world-axis sampler, distinguishes signed candidate bytes by routine, tracks accumulated correction, and models the `0x7f` sentinel branch that skips to the next 8-pixel boundary before re-resolving the mask.
- Added tests for two consecutive sentinel skips, correction accumulation, direct hit detection, exhausted-length fallback, and invalid scan direction.
- Clean Debug rebuild succeeded; **10/10 CTest tests passed**.
- Scope remains intentionally bounded: it is not wired to player movement, does not resolve the surface-angle byte (`E`), and does not implement the directional hitbox fallback/velocity response. The exact per-routine address/index orientation still needs differential tests against the original routines before treating this as a complete collision port.
- Overall progress estimate moves from approximately **54% to 55%** based on a newly implemented and tested scan-control-flow primitive, not because of test count alone. Widescreen gameplay integration remains the major outstanding milestone.

## r26 — collision scan contract hardening and real-asset renderer pass

- Hardened `scan_line()` so invalid enum values are rejected explicitly and the requested coordinate direction must match the selected assembly routine. This prevents callers from accidentally running a scan with a plausible but reversed coordinate path; regression tests cover invalid routine values and mismatched direction.
- Restored the disassembly archive's Stage 1-1 tile, block-plane, block-map, and palette assets into the local validation tree and enabled the three real-asset CTest cases.
- Full disassembly-backed Debug CTest: **13/13 passed**, including real level-data loading, real tile-plane rasterization, palette loading, and collision-profile extraction. ASan/UBSan suite without the three asset-backed cases: **10/10 passed**; rerun against the expanded real-asset suite is pending.
- Rendered a 480×240 Stage 1-1 diagnostic view at world camera `(4160, 400)`. It shows the extracted checkerboard terrain boundary, ring-like objects, and tile graphics, but is still a single-plane diagnostic rather than composited live gameplay. It exposes remaining limitations: no player sprite or object simulation, and plane compositing/transparency are not integrated.
- Overall estimate remains **55%**. The scan contract is safer and the real-data test path is enabled, but this does not close the core widescreen renderer/gameplay integration gap.

## r27 — real-asset viewport seam oracle

- Extended `test_native_level_renderer` with a viewport-splitting invariant: rendering a world strip as one 384-pixel viewport must match two adjacent 192-pixel camera windows pixel-for-pixel, including out-of-level clipping.
- Ran the same split-window comparison against actual Stage 1-1 extracted assets at seven camera X origins spanning tile, block, and larger scene offsets. This verifies that the current rasterizer's camera-origin and tile addressing remain consistent across viewport seams; it does not prove the live emulator renderer's scene streaming is fixed.
- Full disassembly-backed Debug CTest: **13/13 passed**. ASan+UBSan with leak detection: **13/13 passed**.
- The next required milestone remains integration into the live rendering/gameplay path and comparison against genuine gameplay captures; this test only validates the standalone native rasterizer.

## r28 — collision vertical-flip behavior traced

- Traced `GetCollDataPtr` → `GetCollValue` → `TileID2CollVal` directly in `spa.asm` (around `0x3985xx` and `0x39C026`). The tile flag word is saved in B, but collision selection tests only bit 7: H-flip chooses the second 10-byte collision record. Bit 6 (V-flip) is not tested by this routine.
- Updated the native collision-query comments to state this verified original behavior explicitly. V-flip remains available as tile metadata but does not transform the collision mask/index in this lookup path.
- Added a regression asserting that a V-flipped-only tile resolves to the same mask byte/index/profile as its non-flipped counterpart, while the existing H-flip tests continue to verify alternate mask selection.
- Full disassembly-backed Debug CTest: **13/13 passed**. ASan+UBSan with leak detection: **13/13 passed**.
- Progress remains **55%**. This resolves a specific data-lookup ambiguity but does not integrate collision response or close the live widescreen-renderer gap.

## r29 — live K2GE oracle calibration instrumentation

- Added an opt-in `WIDESTATS=1` report to the headless gameplay harness. At process end it prints per-plane ROM-map oracle calibration status, native-window agreement (permille), and side-tile oracle hit count. This makes it possible to distinguish a renderer that merely runs from one whose inferred world-tile origin agrees with the live ring.
- Ran a 3,600-frame headless reference-ROM session with `WIDE=1 LEVEL_FORCE=1`. At the final sample, plane 0 was calibrated with 939/1000 native-window agreement and 3,557,408 oracle tile resolutions; plane 1 was calibrated with 1000/1000 agreement and 3,251,736 oracle resolutions.
- Important limitation: captured snapshots from this run were still native 160×152, so this is evidence that calibration/oracle code executes, not proof that a widened 270×152 view remained enabled or that side scenery was visually correct. The 939/1000 plane-0 match also leaves meaningful disagreement to investigate.
- Progress remains **55%**. This adds repeatable observability to the live K2GE path but does not itself fix the remaining side-tile, transition, or object-visibility defects.

## r30 — 2026-10-17: time-series oracle diagnostics

- Added opt-in per-plane WIDESTATS samples every 300 frames during the headless run, retaining the final summary.
- Ran a 2,800-frame `WIDE=1 LEVEL_FORCE=1` Stage 1-1 route. Both planes remained uncalibrated until gameplay began; plane 1 calibrated by frame 2100 and matched its live native window at 1000 permille. Plane 0 was still uncalibrated at frame 2100, calibrated by frame 2400, and stayed at 939 permille through frame 2700. Oracle hit counters grew substantially after calibration.
- This gives us a reproducible, time-localized issue: plane 0 calibration lags plane 1 by at least 300 frames and its native-window match is imperfect. Next investigate whether this comes from plane-specific scrolling, oracle offsets, or tiles that are intentionally updated differently. Do not blindly lower the verification threshold or call this fixed.
- Debug CTest: 13/13 passed. ASan/UBSan CTest with leak detection: 13/13 passed.
- This is diagnostic infrastructure and evidence only; it does not count as full live widescreen integration.

## r31 — 2026-10-17: locate plane-0 oracle disagreement

- Added opt-in `WIDEMISMATCH=<frame>` output to the headless runner and K2GE diagnostic method. The normal render path is unchanged.
- Repeated the 2,800-frame Stage 1-1 route and inspected frame 2700. Plane 1: 0 mismatches across 399 oracle-comparable native tile words. Plane 0: 24 mismatches of 399 (93.9% agreement), all in rows 9–11 and columns 8–11 / 14–17. All remaining 375 entries agree exactly.
- The spatially clustered discrepancy makes a global X/Y offset error unlikely. Likely causes are a runtime-modified tilemap patch or a mismatch between runtime map mutations and the ROM-derived oracle. The renderer has existing native-word override logic for these disagreements; next verify that those overrides stay consistent while scrolling and after a scene transition.
- Validation: Debug CTest 13/13; ASan+UBSan CTest with leak detection 13/13. Harness completed 2,800 frames with no hang, but did not prove a scene transition or full-width capture.
- Overall progress remains **55%**. Diagnostic resolution is not a widescreen fix.
