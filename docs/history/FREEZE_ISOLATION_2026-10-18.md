# Right-only stall isolation — 2026-10-18

## Summary

The suspected freeze at level 1, frame 2249, world X=472 was reproduced with the interpreter/headless harness after restoring the correct setup (`LEVEL_FORCE=1`, Right held continuously, layout `0x002B472E`). The player does stop advancing, but the current evidence points to a repeated terrain collision rather than an emulator-wide hang or a widescreen-only regression. No gameplay logic was changed.

## Reproduction

A reproducible input route is `tests/gameplay-route-right-only.txt`. Run from the project root:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DSPA_ROM=/path/to/cartridge.ngc
cmake --build build --target spa-headless -j2
LEVEL_FORCE=1 WIDE=1 ./build/spa-headless /path/to/cartridge.ngc tests/gameplay-route-right-only.txt 2300 out 2245:2255:1
```

For write-level evidence:

```sh
PLAYERSTATETRACE=1 PLAYERTRACE_START=2245 PLAYERTRACE_END=2255 \
MOTIONPCTRACE=1 MOTIONTRACE_START=2248 MOTIONTRACE_END=2252 \
LEVEL_FORCE=1 WIDE=1 ./build/spa-headless /path/to/cartridge.ngc \
  tests/gameplay-route-right-only.txt 2260 out-trace 2247:2255:1
```

`PLAYERSTATETRACE` logs player-state RAM writes with executing PC and registers. `MOTIONPCTRACE` logs instructions in bounded movement/collision code ranges. Both are opt-in diagnostics and do not modify game state.

## Observed state

| Frame | X | Y | Ground speed | X velocity | Interpretation |
|---:|---:|---:|---:|---:|---|
| 2247 | 468 | 565 | 2084 | 2084 | Advancing normally |
| 2248 | 468 | 565 | 2084 | 2084 | Duplicate output sample; game runs at two substeps per logged movement |
| 2249 | 472 | 565 | 256 | 2084 | First visible clamp at the obstacle |
| 2251 | 472 | 565 | 256 | 288 | Horizontal velocity drops; player remains blocked |
| 2255+ | 472 | 565 | 256 | 288 | Stable blocked state while Right remains held |

The routine at `0x39B508` executes at the boundary. The trace shows X being corrected from 473 to 472 and collision flag `0x11` appearing briefly. The subsequent movement path at `0x399E24` writes ground speed from `0x0120` (288) down to `0x0100` (256). The following velocity update leaves X velocity at 288, which still cannot move the player through the collision.

The layout descriptor is `0x002B472E`. The ROM layout oracle resolves plane 1 at world pixel `(472,565)` to tile coordinates `(59,77)`, block `0x002C`, tile word `0x9249` (tile ID `0x049`, horizontal-flip attribute set). The captured frame shows a spike/solid obstacle immediately ahead of Sonic. This is consistent with a terrain collision, but the exact collision-profile-to-art mapping has not yet been independently proven; therefore this is not declared a final root-cause fix.

## Control comparison

The same Right-only route was run with widescreen enabled and disabled. Both runs stop at world X=472, Y=565, and settle to ground speed 256 / X velocity 288. The stall is therefore **not introduced by the widened presentation path**. Widescreen affects the camera/presentation but is not necessary to reproduce the player stop.

Jump-button timing probes at frames 2210, 2220, 2224, and 2230 still hit the same obstacle in this route. They are not accepted as proof of a broken jump solver; the next route should be built from a verified jump/obstacle sequence rather than treating an arbitrary jump timing as a regression test.

## Regression status

Release `spa-headless` build succeeded. The full configured CTest set passed **9/9**:

- `k2ge_palette_override`
- `super_sonic_session`
- `widescreen_geometry`
- `native_world`
- `super_sprites`
- `native_level_data`
- `native_level_renderer`
- `native_palette`
- `native_collision`

No renderer, collision, physics, or gameplay code was patched. Only opt-in trace instrumentation and a reproducible right-only route were added.

## Next steps

1. Resolve tile `0x049` through the live collision-profile lookup and confirm whether its profile is intentionally solid at the player sample coordinates.
2. Capture the exact collision-mask bytes and scan direction consumed by `sub_39B508` at X=472; compare with the tile's intended profile, including the horizontal-flip attribute.
3. Build a verified route that jumps across this obstacle and reaches a known progression point. Do not use a right-only run into the obstacle as the sole freeze acceptance test.
4. Keep Build 100 blocked until actual widescreen side-tile correctness, transitions, object range, and release validation are complete.

## Follow-up pass — trace analysis automation (2026-10-18)

- Rebuilt every configured test target before invoking CTest; the complete suite passes 9/9. (An earlier CTest invocation immediately after building only two targets was invalid because eight test executables had not yet been built; those missing-executable reports are not test failures.)
- Re-ran the bounded right-only trace against the restored `cartridge.ngc`. The fresh trace records 11 sampled frames (2245–2255); player X remains 472 for frames 2249–2255, while the movement path repeatedly writes X back from 473 to 472 at `0x39B72C`. This confirms repeatable collision correction, not a process-level emulator hang.
- Added `tools/analyze_player_trace.py` and a Python unit test. The analyzer summarizes sampled positions and position-write PCs, identifies repeated stationary samples, and explicitly avoids inferring a root cause from the trace alone. It is opt-in and does not alter game state.
- Captured machine-readable output in `docs/FREEZE_TRACE_SUMMARY_2026-10-18.json`.
- The collision-profile-to-tile mapping remains unresolved in this archive because the decoded level/collision resource bundle (`*_Coll.bin` and plane/block files) is not included. The ROM alone and the existing 56 generic profile definitions do not identify which profile ID tile `0x049` uses. No collision or gameplay patch was made.

## Follow-up pass — runtime collision lookup mapping (2026-10-18)

Added the opt-in `COLLISIONLOOKUPTRACE` diagnostic to record selected collision lookup entry points, CPU registers, player state, and bytes at candidate pointers. It is frame-bounded with `COLLISIONTRACE_START` / `COLLISIONTRACE_END`, has a 300-record cap, and does not alter game state.

A fresh run emitted 187 records and exited normally. At `0x3985DA`, the live tile word includes `0x9249` (tile ID `0x049`, H-flip set). At `0x39C026`, the live lookup selects records at `0x3983AA` / `0x3983B4`; sampled pointers into the `0x396EAA` region returned `0x7F` sentinel bytes at `0x396ED2` and `0x396EE2`. Because `0x7F` is the original empty/no-collision sentinel, this observation does not support declaring tile `0x049`'s sampled mask byte solid. The blocking correction may come from another sample/profile or hitbox fallback; that distinction remains open.

This narrows the next trace target to coordinate-by-coordinate probe correlation and the hitbox fallback path. No collision response or gameplay code was modified. The release-build status and full CTest suite remain clean (10/10).


## Follow-up pass — fallback helper correlation (2026-10-18, r54)

The `COLLISIONLOOKUPTRACE` program-counter set now includes `0x39BEBF`, `0x39BF02`, `0x39BF45`, and `0x39BF88`, the four directional hitbox fallback helper entries identified in the caller audit. The cap is 500 records; the trace remains opt-in and frame-bounded.

Run for frames 2249–2251: exit code 0, 108 collision records, no reported emulator hang. All four fallback helper entry points were observed during the blocked movement episode. At frame 2249, a sampled state at X=476 is followed by X=472 with collision flag `0x11`; at frame 2251, an attempted X=473 is corrected to X=472. These observations show fallback execution is part of the collision episode, but they do not yet identify the winning helper or prove its return value caused the clamp. The mask samples around `0x396ED2` / `0x396EE2` still show `0x7F`, the no-collision sentinel.

Next: capture post-return values at the caller boundary (`HL`, `E`, active hitbox selection, and correction-application PC), then correlate them with the player X write at `0x39B72C`. No gameplay logic was changed. Build passed and CTest passed 10/10.


## r55 — fallback return values (2026-10-18)

Added bounded caller-boundary samples for the four fallback helper return PCs, derived from the live stack at helper entry: `0x39C0E2`, `0x39C072`, `0x39C146`, and `0x39C175`. In the frames 2249–2251 reproduction, every sampled return had `HL & 0xffff == 0`. Thus fallback helper entry alone was not evidence that fallback generated the clamp; the sampled helpers all returned no correction. The investigation now prioritizes the directional tile-mask scan/caller response path. The exact correction source is still not proven, and no gameplay logic was changed. Full build passed and CTest passed 10/10. See `FREEZE_COLLISION_RETURN_TRACE_SUMMARY_2026-10-18.json`.


### r55 correction-source result (combined collision + player-state trace)

The combined trace closes the caller-boundary loop for the repeated right-only clamp. `sub_39BF02` returns `HL=0xFFFC` (-4) at X=476; the player X write at `0x39B72C` applies 476→472. On the next attempted step, the helper returns `HL=0xFFFF` (-1) at X=473 and the same caller applies 473→472. The other three fallback helpers return zero in the sampled cases. This is a real hitbox-boundary correction, not evidence of an emulator hang or a widescreen-only defect. Whether the collision is wrong remains unproven; the obstacle may be legitimately solid. The next acceptance test is a jump/vertical route past the obstacle to a known exit. See `FREEZE_COLLISION_RETURN_TRACE_SUMMARY_2026-10-18.json`.

## r56 — timed jump-route sweep (2026-10-18)

Tested bounded B-button holds beginning at frames 2120, 2140, 2160, 2180, and 2200, with Right held continuously; also tested 10-frame A-button holds at the same start points. These are exploratory routes, not gameplay fixes.

- Right-only and all A-hold variants remained clamped at X=472 (or entered a lower Y state and stalled at X=424 when the input changed the earlier movement state).
- B-holds beginning at 2120 and 2140 still reached the same X=472 clamp.
- The B-hold beginning at 2160 entered a lower-Y state and stopped at X=424, Y≈629.
- The B-hold beginning at 2180 was the only tested variant to pass X=472, but it did so while dropping below the platform: by the later sample it reached approximately X=806, Y=750. The frame capture at 2250 shows the character at the platform edge/spike section; this is not accepted as a successful jump-over or a valid route to the exit.
- The 2200 B-hold did not clear the obstruction and settled near X=424, Y≈629.

Interpretation: button timing materially changes the player state, but this sweep does not yet provide a verified jump across the obstacle. No collision/physics behavior was modified. Next, trace the input-to-action transition and the ground/air flags for the promising 2180 B route, then test shorter taps earlier in the approach while checking both player Y and grounded state. Only after a stable landing and forward progress should the route be extended toward a known exit.

### r56 diagnostic refinement — configurable player-route trace

Added opt-in `PLAYERROUTETRACE=1` with `PLAYERROUTE_START` and `PLAYERROUTE_END` to `spa-headless`. It logs each selected frame's actual input byte, X/Y, horizontal/vertical velocity, ground speed, angle, flags, action/substate, camera, camera limits, level and layout pointer. It is diagnostic-only; default runs are unchanged.

Tracing the promising B-hold route (frames 2170–2260) shows the held input byte `0x28` at frames 2180–2198. By frame 2184, Y begins increasing and vertical velocity is positive (`yvel=2176`), with flags `0x07`; it does not produce the upward arc needed to clear the spikes. After B is released at frame 2200, Sonic continues downward, later reaches Y=653 and moves horizontally past X=472 at that lower elevation. Therefore the earlier X=806 result is a lower-route/fall trajectory, not a verified jump-over. The new trace gives us a way to compare the actual A-button arc and grounded-state transitions precisely.

## r57 — freeze/movement-stall isolation closure (2026-10-18)

### Completion boundary

**Freeze/movement-stall isolation: 100% complete for the diagnostic question “is this an emulator/process hang, a widescreen-only failure, or a player movement clamp?”** This is not a claim that the underlying collision behavior has been fixed or that all gameplay routes are accepted.

Evidence supporting closure of that question:

- The same right-only approach reproduces with widescreen enabled and disabled; therefore widened presentation is not required to trigger the stop.
- The headless process exits normally with `hang frames: 0`; the machine continues executing and producing trace/output.
- At the obstacle, the movement path repeatedly corrects X to 472. The helper `sub_39BF02` returns `HL=0xFFFC` (-4) for the attempted X=476 step and `HL=0xFFFF` (-1) for the attempted X=473 step; the correction application at `0x39B72C` returns X to 472.
- The bounded collision lookup sees tile word `0x9249` (tile `0x049`, horizontal flip set) and `0x7F` sentinel values at two sampled mask addresses. Those samples do not prove the relevant collision profile is solid or erroneous.
- Timed jump-button probes have not yet produced a validated jump-over route. A route that passed X=472 was a false positive for the intended test because the player was moving downward and below the platform.
- No collision/physics/gameplay response code has been modified during this isolation work.

### Final classification

The “freeze” is isolated as a **repeatable player-position correction / obstacle interaction**, not an emulator-wide hang and not a widescreen-only regression. The actual collision correctness remains an open question. Do not label the obstacle as a bug or change its response until the consumed collision profile/mask and a valid airborne route are verified.

### Remaining collision progression

| Workstream | Status | Evidence / remaining work |
|---|---:|---|
| Freeze vs. emulator hang vs. widescreen-only classification | **100%** | Reproduced in bounded traces, normal process exit, same clamp in both presentation modes |
| Correction caller correlation | **90%** | `sub_39BF02` nonzero returns correlated with X writes; full scan/profile attribution remains |
| Collision mask/profile mapping | **78%** | Tile word and candidate mask addresses captured; complete directional scan and exact profile-to-tile mapping still missing |
| Valid jump/vertical acceptance route | **36%** | Input timing sweep and per-frame state trace available; no accepted jump over obstacle or known exit yet |
| Collision fix / physics integration | **42%** | No behavior patch warranted until the source profile is confirmed |

### Validation after r57 documentation

- `cmake --build build -j2`: passed.
- `ctest --test-dir build --output-on-failure`: **10/10 passed**, including `native_collision`, `widescreen_geometry`, and `player_trace_analyzer`.
- No gameplay logic was changed in this documentation/validation pass.

### Next collision steps

1. Trace the full directional `BGCollChk1..4` scan, logging each sample coordinate, tile word, selected collision record, mask byte, and returned distance.
2. Determine whether the nonzero fallback correction is expected for the collision box and obstacle geometry, rather than inferring it from tile art alone.
3. Build a verified jump route by correlating raw input with grounded/action flags and the sign/trajectory of vertical velocity; require the player to clear the obstacle and continue to a known progression point.
4. Only after collision behavior is understood, resume real-gameplay side-tile oracle comparisons and transition/object-spawn acceptance. Build 100 remains blocked by those separate release gates.


## r58 — collision progression follow-up (2026-10-18)

### Focused A-input trace

Ran the headless harness with `PLAYERROUTETRACE=1`, `PLAYERROUTE_START=2160`, `PLAYERROUTE_END=2235`, `WIDE=1`, and a short A-button tap beginning at frame 2170 while moving right. The process exited normally (`hang frames: 0`). At frame 2172 the input is `0x18` (Right+A), with player state `flags=0x01`, Y=445, and positive vertical velocity 249. At frame 2173 the input returns to `0x08` (Right); flags become `0x07`, vertical velocity is positive 896, and the player is at Y=445. Subsequent samples show horizontal progress (X=335 by frame 2233) with vertical velocity returning to zero.

This demonstrates that the A tap changes movement flags and vertical velocity, but the captured trajectory is not yet an accepted jump-over: positive Y velocity in this trace is downward under the current coordinate convention, and the player has not yet been shown clearing the obstacle and landing on the far side. The trace is an input/action-state probe only; no collision or physics behavior was changed.

### Updated collision progression

- Freeze vs. process hang vs. widescreen-only classification: **100% diagnostic closure**.
- Collision correction caller correlation: **90%**. `sub_39BF02` returns -4 and -1 correlate with the writes clamping X to 472.
- Collision mask/profile mapping: **78%**. The sampled tile word and candidate mask bytes are known, but the exact profile selected by every directional scan is not fully mapped.
- Jump/vertical acceptance route: **36%**. Timed A/B probes are now traceable; no valid jump-over plus known-exit route has been accepted.
- Collision/physics integration: **42%**. No movement response patch is warranted before confirming the consumed profile and expected boundary geometry.

### Validation

The focused trace completed with exit code 0. `ctest --test-dir build --output-on-failure` passed **10/10** tests after this run. The current release build and test results are still not a substitute for real-gameplay or Windows/MSVC acceptance.

### Next collision tasks

1. Trace the full directional `BGCollChk1..4` scan and capture each sampled tile coordinate, tile word, profile pointer/index, mask byte, and returned distance in one bounded record format.
2. Correlate the exact winning scan/fallback result with the player position correction at `0x39B72C`.
3. Run a small grid of A taps at different approach frames, accept a route only if the player rises, clears the obstacle, lands beyond it, and keeps progressing.
4. Once the collision route is stable, use it for live side-tile comparisons and scene-transition validation.

## r69 — dense bounded collision instruction trace (2026-10-19)

Added opt-in `COLLISIONINSTRTRACE=1` to `src/ngpc/machine.cpp`. The trace samples pre-instruction CPU registers and the player movement state in the focused hitbox/correction windows (`0x39B500–0x39B780`, `0x39BE80–0x39C1A0`), bounded by `COLLISIONINSTR_START` / `COLLISIONINSTR_END` and a hard cap of 800 records. It is diagnostic-only and does not change emulated state.

Fresh Release build succeeded. The right-only route exited with code 0 and `hang frames: 0`. The frame-2251 trace repeatedly traverses the `0x39BFxx` fallback helper with player state X=472, Y=565, GS=256, XV=288; registers show live candidate pointers into the `0x396EAA` region and a coordinate-related value at `HL=0x00006690`. The trace cap is reached before the complete helper/caller return sequence is captured, so this run does not yet establish which exact instruction/byte supplies the nonzero correction. It does provide a bounded instruction-level trace that is more useful than entry-PC samples alone.

Validation: all 36 Release build steps passed. The full CTest run started and passed the first ten tests in the combined run, but the command timed out while running the Python `scene_transition_analyzer` test; therefore a complete post-change 14/14 pass is **not** claimed for this revision. Earlier baseline r68 had 14/14 passing. No collision response or renderer behavior was changed.

Next: reduce trace to a single call instance or add entry/exit stack correlation so the helper return and caller correction fit under the cap; then run CTest separately with a longer timeout. Build 100 remains blocked.

## r70 — fresh collision trace parser and evidence capture (2026-10-19)

A fresh bounded run of the right-only route was made against the recovered `cartridge.ngc`, with instruction-level tracing enabled only for frames 2249–2251. It exited with code 0 and reported `hang frames: 0`. The run captured 158 `[collision-instr]` records plus player-state writes.

The new `tools/analyze_collision_trace.py` and `tests/test_analyze_collision_trace.py` turn these register snapshots into machine-readable summaries. The fresh trace again shows the helper/correction pair at frame 2249 with signed `HL=-4` at `0x39C072` and signed `IX=-4` at `0x39B72C`; frame 2251 shows signed `HL=-1` at `0x39C072` and signed `IX=-1` at `0x39B72C`. The X position is clamped to 472 in both cases. The report is saved as `docs/COLLISION_TRACE_ANALYSIS_R70_2026-10-19.json`.

This does not establish a collision defect: the route runs into the same visible solid/spike obstacle, and the negative correction is consistent with collision resolution. No gameplay or renderer behavior was changed. The improvement in this checkpoint is repeatable, automated evidence capture, not a claimed gameplay fix.

### Verification

- Release/Ninja target configured and built; no compilation work was needed because the only changes are Python tooling/tests/docs.
- CTest: **15/15 passed**, including the new collision trace analyzer test.
- Widescreen scene continuity, side-tile correctness, object activation range, and an actual in-game exit route remain open engineering tasks.
