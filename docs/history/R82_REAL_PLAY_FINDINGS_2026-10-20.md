# R82 findings (headless diagnostics; no interactive build was run)

- `tests/gameplay-route-42.txt` and `gameplay-route-transition.txt` press A at frame 1300, which the title ignores; the game idles into its attract DEMO (~frame 1850) and the "freeze/reset" at ~2951 is the demo ending and looping to SEGA logo -> title. Proof: Sonic's trajectory is identical with all input removed after frame 2000. Lives/rings of 9/99 come from the harness (`ram[0x27A8]=99` for frame>=2000) and the demo.
- The title accepts A at frame ~800, then a second A at ~900 selects START. `tests/gameplay-route-realplay.txt` does this (real game, Neo South Island Act 1).
- Route parser now accepts `Option`/`Start`.
- Real act clear observed in WIDE=1 with `RUNRIGHT=1`: layout 002a3590 -> 002b472e at frame 4383; gate closes at 3892 (results screen runs pillarboxed 4:3) and reopens at 4517 in act 2. Screenshots show "SONIC GOT THROUGH ACT 1" -> zone card -> act 2 wide gameplay.
- Normal and wide diverge from frame 1046 (spawn X 112 vs 131), so identical-input endpoints are not comparable.
- Not verified: plane-0 side-tile mismatch causes; interactive play; Windows build.

## r83 change
- Removed 0x3DB153 from `kNativeSceneEntries` (src/port/hooks.cpp). It fired 98x at the act-end sequence and pillarboxed the final seconds of the act plus the "SONIC GOT THROUGH" tally. With the gate left open the whole sequence renders wide (checked frames 3880-4360, WIDE=1, RUNRIGHT=1), the zone card still closes the gate, and act 2 reopens it. 15/15 CTests pass. Only Act 1 -> Act 2 verified; other zones' act-end and special-stage paths untested.

## r84: TILEDUMP probe (inconclusive on plane-0)
- `TILEDUMP=x0:x1:y0:y1` (headless, map tile coords, plane 0, ring row=(y-9) mod 32, col=x mod 32) prints live ring words while the camera X covers the span; `TD_NOY=1` skips the Y gate. Cap 40 lines.
- Game's own blank plane-0 word is `1e00`; the WIDEMISMATCH "actual=0000" entries are never-written ring slots, and in a later wide frame (2238) the same ring slots hold the expected `1e01 1e02`. So the 2400 mismatches look like transient not-yet-streamed slots, not a persistent wrong tile. Normal-mode and wide runs never covered the same map area, so no A/B of identical tiles exists yet. Not proven either way.

## r85: F1 menu widescreen toggle
- F1 options now has `W: Widescreen [ON/OFF]` (uses the existing `set_widescreen_mode`). Widescreen now defaults ON; `--no-widescreen` starts in 4:3. `--widescreen` was previously unparsed (fell through to the ROM-path argument); it is now accepted.
- Verified: SDL3 3.2.10 built locally, `sonic-pocket` compiles/links and starts under SDL dummy video/audio with no flag, `--widescreen`, `--no-widescreen`; 15/15 CTests. NOT verified: the on-screen menu rendering and the mid-game toggle (no display / keyboard here).
