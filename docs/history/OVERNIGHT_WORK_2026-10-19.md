# Overnight development work — 2026-10-19

## Scope and safety

This is a recovered diagnostic checkpoint, not Build 100 or a release. No ROM is included. Existing game physics and renderer behavior were not modified because the current evidence does not prove a safe correction. The source archive was missing three build/test support files; these were restored from the older r51 source archive, and the missing trace analyzer was reimplemented against its checked-in unit-test contract.

## Changes made

- Restored `third_party/z80/z80.c` and `third_party/z80/z80.h`, which the r59 archive's CMake target requires.
- Restored `tools/render_native_view.cpp`, which the r59 archive's CMake target requires.
- Added `tools/analyze_player_trace.py`, a read-only parser for `[player-state-write]` traces. It summarizes frames, position-write PCs, and consecutive stationary position runs. It makes no claim that a stationary run is a bug.
- Built a clean Release/Ninja tree in `build-night` with the user-provided ROM at `/mnt/data/sonic_resume/cartridge.ngc` (local-only path; ROM excluded from package).

## Verification actually performed

- CMake configure: passed after restoring the missing source files.
- Release/Ninja build: passed, 35 compilation/link steps after the initial configure.
- CTest: 10/10 passed after adding the missing trace analyzer.
- Re-ran the right-only collision trace route through frame 2260: process exit code 0; it reproduces the known clamp/collision-helper activity near X=472 and reports `hang frames: 0`.
- Re-ran the transition route through frame 4700: process exit code 0; reports `hang frames: 0`. The log reports a layout pointer change at frame 4633 (`0x002A3590` -> `0x0031D04C`). This is evidence of a layout transition, not yet proof of a successful stage exit or tile-by-tile visual continuity.

## Still blocked / not claimed

- No collision physics fix has been made. The X=472 clamp may be valid collision response or bad collision mapping; current evidence cannot decide.
- No independent per-tile side-render oracle or before/after tile continuity comparison has been completed.
- The 4700-frame route reaches the layout change at frame 4633, but the game state remains at Sonic X=2833 and does not establish that a known stage exit was reached.
- Object spawn-distance extension, full widescreen visual acceptance, Super Sonic in-game regression, and Windows/MSVC + SDL3 frontend build remain unverified.
- Build 100 remains on hold.

## Progress estimate

Engineering estimate only: **65% overall readiness**, unchanged from the prior checkpoint. Build/test reproducibility improved; the main gameplay acceptance blockers did not move enough to justify a higher overall percentage.

## Next highest-value steps

1. Decode the control-flow/caller context around ROM PC `0x39E1B2` and RAM level-ID write `0x67D2` to distinguish initialization from a real transition/exit.
2. Capture independent world-coordinate tile expectations around the frame-4633 layout change; compare per tile and retain evidence on both sides of the transition.
3. Instrument the exact collision profile/mask byte used by the X=472 correction before changing gameplay physics.
4. Add a valid jump/landing route and object visibility/spawn-distance assertions.
5. Validate the Windows/MSVC SDL3 target and test Super Sonic behavior in the actual game before release.

## Continued work: level-transition correlation (r61)

### Implementation

- Added opt-in `LEVELSTATETRACE=1` instrumentation to `Machine::write_byte`. It captures writes to the level/act byte (`0x67D2`) and layout descriptor pointer (`0x508E`–`0x5091`), recording executing ROM PC, frame, old/new byte, current layout, camera and player coordinates. A 256-record cap keeps traces bounded; normal runs are unchanged unless enabled.
- Added `tools/analyze_scene_transition.py`, which correlates level-byte changes with layout pointer writes attributed to `InitLevel` at `0x291837` within a five-frame window.
- Added unit tests for correlated transitions, uncorrelated level-byte changes, and malformed trace records.

### Fresh evidence

Rebuilt the diagnostic executable and ran the 4,700-frame transition route with `LEVELSTATETRACE=1 TRANSITIONTRACE=1 LEVEL_FORCE=1 WIDE=1`.

- The harness forces the level byte during startup at frame 0; this is not a transition.
- At frame 1687, PC `0x39E1B2` changes the level byte `0x01 -> 0x00`; at frame 1689, `InitLevel` at `0x291837` writes layout pointer `0x002B472E`.
- At frame 4630, PC `0x39E1B2` changes the level byte `0x01 -> 0x04`; at frame 4632, `InitLevel` at `0x291837` writes layout pointer `0x0031D04C`.
- The correlated `0x01 -> 0x04` write plus subsequent `InitLevel` layout reinitialization is substantially stronger evidence of a game-level lifecycle change than a layout-pointer change alone. It still does not establish that the player reached a known level exit, or prove visual/tile continuity.
- The run exited with code 0 and `hang frames: 0`; the player remained at X=1384/Y=501 and the camera was reset. The route therefore remains unsuitable as proof of successful exit/gameplay traversal.
- Trace classification saved to `docs/SCENE_TRANSITION_TRACE_2026-10-19.txt`.

### Verification

- Release/Ninja build: passed.
- CTest: **11/11 passed**, including the new `scene_transition_analyzer` test.
- No renderer or collision physics behavior changed. Build 100 remains on hold.

### Next steps

1. Correlate the level-byte write at `0x39E1B2` with surrounding control flow and level/object state to confirm why it changes to `0x04`.
2. Find a route that reaches a known exit and validates player state and expected destination, rather than treating the frame-4630 initialization as sufficient.
3. Capture and compare independent world-coordinate tile expectations immediately before/after the transition; validate both planes and objects, not only the layout pointer.

## Continued verification pass (r62 preparation)

### Fresh clean build and tests

A separate clean Ninja build tree (`build-verify`) was configured against the available local ROM and rebuilt all 36 compile/link steps. CTest passed **11/11** in 2.84 seconds, including the ROM-backed Super sprite test and both trace-analyzer suites.

### Visual evidence changes the transition interpretation

Inspected the captured PNGs from the earlier 4,700-frame transition-route run (`/mnt/data/transition-pc-run/f04629.png`, `f04630.png`, and `f04637.png`). Frames 4629–4630 visibly show the Sonic Pocket Adventure title screen, and frame 4637 is blank. Therefore the frame-4630 level-byte change (`0x01 -> 0x04`) and frame-4632 `InitLevel` layout write are a reset/title-screen lifecycle event in this route, **not evidence of reaching a known level exit**. The previous correlation is still valid as a low-level lifecycle correlation, but the route is explicitly rejected for transition acceptance.

### Freeze trace attempt

Repeated a bounded run with player-state-write tracing enabled around frames 2770–2820. The command exceeded the 120-second execution window before returning a complete result; it is not counted as a pass. A separate run with screenshot sampling through frame 2990 also exceeded the window, but its partial trace again showed Sonic fixed at X=1384/Y=501 with ground speed 256 and X velocity 288 through frame 2940, then camera/camera limits reset to zero at frame 2950 while level/layout/player state stayed unchanged. This supports the existing freeze/reset symptom, not its root cause.

### Acceptance gate

- Build: passed.
- Unit/regression suite: 11/11 passed.
- Known-exit route: **failed acceptance** (title screen followed by blank output; no valid exit established).
- Widescreen tile continuity: unverified.
- Freeze root cause: unverified; no gameplay physics change made.
- Windows/MSVC + SDL3: unverified.
- Build 100: remains on hold.
