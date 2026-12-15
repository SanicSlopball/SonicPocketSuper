# Sonic Pocket Adventure — overall build progress

**Checkpoint:** 2026-10-18, focused A-input movement trace (r58 working checkpoint)  
**Build 100 status:** **HOLD** — do not present as complete until widened tile correctness, real scene transitions, object range, and release validation are demonstrated together.

Percentages below are engineering estimates of task completion/readiness, not a mathematically measured fraction of code. They distinguish implementation from verified in-game behavior.

## Section-by-section status

| Workstream | Estimate | Current evidence | Remaining acceptance criteria |
|---|---:|---|---|
| Freeze/stall isolation | **100% diagnostic closure** | Reproduction ties X corrections at `0x39B72C` to `sub_39BF02` return values: -4 (476→472) and -1 (473→472); process exits normally and the issue is not widescreen-only | Diagnostic classification is closed; whether collision is correct remains a separate open task |
| Collision data mapping | **78%** | Tile word `0x9249` and records `0x3983AA` / `0x3983B4` are correlated; sampled mask bytes are `0x7F`; the winning observed clamp comes from hitbox fallback `sub_39BF02`, not those mask samples | Continue directional mask/profile mapping for complete coverage; verify tile-to-profile ordinal and whether the boundary should be solid |
| Native collision/physics integration | **42%** | Data lookup, raw 8×8 masks, sentinel semantics, directional scan helpers, and two-probe selection are covered by unit tests | No native player movement/response integration is claimed; reproduce exact scan/fallback/correction semantics before wiring it in |
| Widescreen renderer geometry | **70%** | Geometry test passes; native widened view path is present; player stall reproduces with WIDE both enabled and disabled | Confirm correct world origin and tile placement throughout movement, vertical travel, camera changes, and stage boundaries |
| Side-tile/streaming oracle | **55%** | Prior checkpoint includes call-site/write tracing and tile-oracle investigation; current run still identifies unresolved mapping/transition edge cases | Per-tile comparison against live gameplay over left/right edges, both travel directions, and camera movement; eliminate late/misordered chunks |
| Scene-transition continuity | **30%** | Transition preservation is identified as a required test, but no completed two-transition acceptance run is recorded in this checkpoint | Repeatable state before/after transition; correct tile pattern and origin; second real transition with no stale or missing tiles |
| Objects and spawn distance | **25%** | User requirements are documented: rings, enemies, monitors and farther spawn distance | Verify object visibility/updates beyond original viewport; test spawn/despawn ranges and avoid duplicate/missing objects |
| Player route/gameplay acceptance | **36%** | Deterministic obstacle route and focused A-input/action-state trace; process exits normally | Verified jump route over obstacle and route to known level exit; check vertical motion, death, respawn, and transition paths |
| Super Sonic compatibility | **60%** | Existing feature requirements and prior regression suite are retained in the source; current test suite passes | Real-gameplay verification of the relevant Super state/music/palette/monitor rules after the renderer changes; no new visual/gameplay claim from this diagnostic-only patch |
| Build and automated regression | **90%** | Release build succeeds; CTest passes **10/10** including native collision and trace-analyzer tests | Run target-platform Windows/MSVC build and in-game smoke tests on the user's environment; automated tests alone are not release acceptance |
| Packaging and release readiness | **58% overall** | Source checkpoint updated with fallback return-boundary evidence; build and CTest pass 10/10 | Complete renderer/transition/object acceptance, perform clean Windows build, package final executable/source, and verify archive/in-game behavior |

## New collision mapping evidence

A fresh bounded run used `LEVEL_FORCE=1`, `WIDE=1`, and `tests/gameplay-route-right-only.txt`, with collision trace frames 2247–2255. The run exited normally (`hang frames: 0`) and emitted 187 bounded collision lookup records.

- At the collision lookup entry (`0x3985DA`), the live tile word includes `0x9249`, i.e. tile ID `0x049` with horizontal flip set.
- At `0x39C026`, the live lookup selects records at `0x3983AA` / `0x3983B4` in the collision-data region.
- The records point into the `0x396EAA` mask region. Samples observed at `0x396ED2` and `0x396EE2` return repeated `0x7F` bytes, the documented empty/no-collision sentinel.
- This is important negative evidence: the tile-`0x049` path observed in this trace is not, by itself, evidence of a solid mask at the sampled byte. The clamp may involve another sampled tile/profile, a later scan, or the hitbox fallback. **The root cause is still not proven**, so no gameplay/collision response was changed.
- The decoded per-stage `*_Coll.bin` / plane/block resource bundle and original disassembly source are not present in this checkpoint. Therefore the exact numeric profile ID and a complete tile-coordinate-to-mask table cannot yet be independently reconstructed from source files alone.

## Validation in this checkpoint

- `cmake --build build -j2`: passed.
- `ctest --test-dir build --output-on-failure`: **10/10 passed**.
- Right-only headless reproduction with collision tracing: exit code 0; no emulator hang reported.
- The new trace is opt-in (`COLLISIONLOOKUPTRACE=1`) and bounded by `COLLISIONTRACE_START` / `COLLISIONTRACE_END`; it observes registers and memory only. It does not change game state.

## Next high-value actions

1. Trace one complete `GetCollValue` / `TileID2CollVal` call at instruction granularity and correlate each probe coordinate with the tile word, selected record, and exact mask byte.
2. Identify whether the `0x7F` samples are ordinary terrain scans or hitbox-fallback setup; record all directional scan candidates around X=472.
3. Add an acceptance route that jumps across the obstacle and reaches a known level exit; use it as the freeze-isolation regression instead of only the right-only collision route.
4. Resume per-tile widened-renderer comparisons, then validate a real transition, a second transition, and object visibility/spawn distance.
5. Only after those pass, run the clean Windows/MSVC build and package Build 100.

## Follow-up pass — collision caller and hitbox fallback (2026-10-18, r54)

The bounded collision trace was expanded to include the directional hitbox fallback helpers documented in `NATIVE_COLLISION_CALLER_TRACE_2026-10-17.md`: `sub_39BEBF` (`0x39BEBF`), `sub_39BF02`, `sub_39BF45`, and `sub_39BF88`. The record cap was raised from 300 to 500, with the same frame-window guard. This is instrumentation only.

A fresh run for frames 2249–2251 emitted 108 records and exited with code 0. The new trace shows that all four hitbox fallback helper entry points are reached in the collision episode. Around the clamp, the player is sampled at X=476, then X=472 with collision flag `0x11`; subsequent movement attempts sample X=473 and are corrected back to X=472. This is stronger evidence that the fallback path participates in the episode, but entry into a helper alone does not prove which helper returns the nonzero correction or whether it is the sole cause. The sampled tile-mask bytes `0x7F` remain empty/no-collision sentinel values, so they should not be reclassified as solid.

The next precise instrumentation point is the caller boundary after each fallback helper returns: capture `HL` (correction), `E` (surface/angle), the active hitbox pointer/selection, and the PC immediately before the caller applies the correction. That should distinguish a true hitbox correction from a separate scan result without changing the original movement behavior.

Validation: `cmake --build build -j2` passed; `ctest --test-dir build --output-on-failure` passed 10/10. No gameplay/collision response logic was changed.


## Follow-up pass — hitbox fallback return-boundary trace (2026-10-18, r55)

The collision trace now logs the stack return address at each fallback helper entry, then records the CPU state at the corresponding caller boundary. This derives the return PCs from the live stack rather than guessing call-site addresses. Added caller-boundary PCs: `0x39C0E2` after `sub_39BEBF`, `0x39C072` after `sub_39BF02`, `0x39C146` after `sub_39BF45`, and `0x39C175` after `sub_39BF88`.

In the frames 2249–2251 reproduction, all four helpers were observed to return with the low 16 bits of `HL` equal to zero in the sampled records. Therefore, while the fallback helpers execute, they do not provide a nonzero correction in these observations. This is meaningful negative evidence against the hypothesis that one of these helpers is the direct source of the X=472 correction. The leading target is now the directional tile-mask scan result and the caller instruction that applies a nonzero correction to player X, or another separate correction path.

The tile word `0x9249` and the `0x7F` samples at `0x396ED2` / `0x396EE2` remain as before. No collision/gameplay behavior was modified. Build passed, and CTest passed 10/10. Machine-readable caller-boundary evidence is in `docs/FREEZE_COLLISION_RETURN_TRACE_SUMMARY_2026-10-18.json`.

Next: verify a jump route that clears the hitbox boundary and reaches a known exit. Continue mapping `BGCollChk1..4` returns for complete collision-profile coverage, then resume side-tile renderer comparisons.

## r56 progress update — jump route exploration

A five-point B-hold sweep and five A-hold controls were run from the reproducible approach. One B-hold timing (frame 2180, held 20 frames) moved past the X=472 clamp but fell below the platform and reached about X=806/Y=750; this is not a valid jump-over acceptance. The other timings either reproduced the clamp or entered a lower-Y stalled state. This is useful input-state evidence, but it does not establish a collision bug or a successful exit route. No gameplay code was changed. The next diagnostic should correlate button state with grounded/airborne/action flags and vertical velocity around the promising route.

Updated engineering estimates (judgment-based): freeze/movement-stall isolation 94%; collision data mapping 78%; native collision/physics integration 42%; widescreen renderer geometry 70%; side-tile streaming/oracle 55%; scene-transition continuity 30%; object range 25%; player-route acceptance 36%; Super Sonic compatibility 60%; automated regression 90%; packaging 58%; overall Build 100 readiness 58% (unchanged; release remains blocked).

Diagnostic instrumentation follow-up: `spa-headless` now supports `PLAYERROUTETRACE=1 PLAYERROUTE_START=<frame> PLAYERROUTE_END=<frame>`, printing per-frame raw input and player/camera movement state. The B-hold route shows downward motion rather than a jump arc, explaining why passing X=472 was a false positive for the intended acceptance. Release behavior is unchanged unless the opt-in environment variable is set. Build and all 10 CTest tests pass.

## r57 — freeze-isolation completion boundary (2026-10-18)

The freeze/movement-stall **diagnostic isolation** workstream is now marked **100% complete**: the reproduced event is classified as a player-position correction at a terrain/hitbox boundary, not an emulator/process hang and not a widescreen-only failure. This is deliberately scoped to classification; the underlying collision profile may still be correct or incorrect and has not been patched. See `FREEZE_ISOLATION_2026-10-18.md` for the evidence and remaining collision plan.

Collision progression remains separate: caller correlation 90%, collision mask/profile mapping 78%, jump/vertical acceptance route 36%, and collision/physics integration 42%. A valid jump-over route, exact directional mask/profile attribution, and route to a known exit are still pending. Build and CTest pass 10/10. Overall Build 100 readiness remains 58%; renderer gameplay placement, scene transitions, object range, target-platform build, and gameplay acceptance remain release blockers.


## r58 collision progression addendum

A focused A-tap trace at frames 2160–2235 completed with exit code 0 and no emulator hang. At frame 2173 the player flags change from `0x01` to `0x07`, with `yvel=896`; subsequent samples show horizontal movement continuing, but this is not yet accepted as a jump-over because the route has not demonstrated rising motion, obstacle clearance, and landing beyond the boundary. CTest remains 10/10. Freeze/stall classification is recorded as 100% diagnostic closure; collision profile mapping remains 78%, jump-route acceptance 36%, collision/physics integration 42%, and overall Build 100 readiness remains 58%.
