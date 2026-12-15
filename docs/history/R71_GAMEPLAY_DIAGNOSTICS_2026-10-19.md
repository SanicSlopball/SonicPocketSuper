# r71 gameplay diagnostics — 2026-10-19

## What was run

ROM: `cartridge.ngc` (SONIC POCKET, 2 MiB). Route: `tests/gameplay-route-transition.txt`. Build: Release/Ninja `build-r69`. Wide captures: `WIDE=1`, frames 2100–3000 every 150 frames; transition trace to frame 4700. Additional targeted runs enabled `PLAYERROUTETRACE`, `WIDEMISMATCH`, `WIDESTATS`, and `WIDECALDBG`.

## Gameplay and blank-scene result

- Frame 2700: rendered gameplay scene, 270x152.
- Frame 2850: rendered gameplay scene, 270x152.
- Frame 3000: entirely black, 270x152.
- The corresponding prior A/B diagnostic shows the black interval in normal and wide runs, so it is not demonstrated to be caused only by the widened renderer.
- In the targeted player trace, position stops changing at frame 2947: X=2833, Y=238, horizontal velocity 2148, vertical velocity 0. Camera position and camera limits reset at frame 2951 (`cam=0`, limits `0:0`) while the player coordinates/velocity and layout pointer remain unchanged. This is the first actionable freeze edge for further disassembly.
- The layout pointer changes later at frame 4633, after a long static/black interval. Do not count this as a verified playable level transition.
- PC samples were added to `PLAYERROUTE` and `FREEZETRACE` output. Samples around the edge include `0x23ED39` and `0x20011C`/`0x200121`; because frame-end samples vary with interrupt timing, they are leads, not proof of a reset or root cause.

## Side-tile oracle check

At frame 2700, both plane oracles calibrated: plane 0 offset `(6,41)` had 377/399 native-window matches (944 permille), plane 1 offset `(0,41)` had 399/399 (1000 permille). Plane 0 showed 33/399 mismatches, concentrated in rows 9–13; plane 1 showed 0/399. The differing plane-0 words include tile pattern indices 0 and 1–4 and block IDs `0x03FF` / `0x0000`. This is a concrete mismatch set to investigate, but it is not yet clear whether each word reflects a dynamic level edit, intentionally blank/conditional tile, or an oracle interpretation issue.

At frame 2976, plane 0 oracle verification dropped to 0/399 and invalidated its calibration. Opt-in `WIDECALDBG` now logs calibration success and invalidation reason, including map offsets, scroll bytes, accumulated world tile origin, layout, and frame. This should make future calibration regressions reproducible rather than silently falling back to history.

## Object distance

The existing widescreen hooks widen object range and sprite culling while the eligible-level gate is active. The current headless sprite counter reports zero despite visible gameplay sprites, so that counter is not a trustworthy validation signal and must not be used to claim object-range success. A follow-up should count decoded sprite descriptors after the game's sprite list is populated, or compare actual object/sprite IDs at matched normal/wide frames.

## Code changes in r71

- Added PC address to per-frame `PLAYERROUTE` and `FREEZETRACE` diagnostics.
- Added opt-in `WIDECALDBG` logs for calibration selection and invalidation.
- No collision, camera, tile, or object gameplay logic was changed: current evidence does not yet justify a safe behavioral patch.

## Verification

- Incremental Release build succeeded.
- CTest: 15/15 passed.
- Runtime route exits normally with zero reported headless hang frames; this does not mean the game avoided the black/static gameplay failure.

## Next work

1. Disassemble the caller path around the camera-limit reset at frame 2951 and compare normal vs wide traces.
2. Decode the plane-0 mismatch set at `(map x 266..283, map y 78..81)` against the ROM block table and live writes; determine whether `0x03FF` is a blank/conditional block.
3. Fix the object-range diagnostic to inspect real populated sprite descriptors, then validate rings/enemies/monitors at the widened left/right edges.
4. Build a route that produces a genuine level exit and confirm post-transition player movement and nonblank gameplay frames before declaring transition coverage.
