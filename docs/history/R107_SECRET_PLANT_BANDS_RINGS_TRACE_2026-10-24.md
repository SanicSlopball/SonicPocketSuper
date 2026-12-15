# r107: Secret Plant band chunks, frozen/ghost band rings, RingTrace launcher

Package: source only. Verified headless, not yet played on Windows. Includes r104-r106.

## How this was found
The user's clip (Secret Plant act 1, timer 1:42-1:53, piston building with hover platforms) was located on a full render
of the act's ROM map. The map was drawn with the game's own tile patterns and palettes from VRAM (`tools/render_map.py`).
`tools/truth_check2.py` compares every band pixel of a headless frame with that ground truth. The same artifacts were
reproduced at the same spot. The clip itself scored band errors in 16 of 22 located frames.

## Causes and fixes
1. **History drawn over blank ROM cells (the grey chunks).** Runtime scenery (NSI waterfalls) is kept in the bands
   from the world history. Tiles the game streamed off-screen during fast vertical movement were filed on the wrong rows,
   then shown as grey panel chunks. Now only tiles the game drew while that cell was on screen ("seen") may override a
   blank ROM cell. The history is also refreshed from the fully visible 4:3 window every frame, where the position is
   exact. Switches: `WIDEBLANKHISTORYANY=1` (old rule), `WIDENOHISTORYREFRESH=1`.
2. **The r100 erase rule cut olive notches into scenery.** It kept a band cell blank whenever the history said the game had
   blanked it, for any tile. It is now limited to "seen" erases (collected rings are also covered by the ring bitmap).
3. **Oracle offset one or two rows off after a jump.** In a half-streamed window a neighbour row could score higher, and the
   periodic check (every 32 frames, 90%) kept it. Now:
   - right after a discontinuity, a calibration needs 95% agreement (retried every 4 frames, 80% after 40 frames);
   - the check runs every 8 frames and moves to the camera estimate when that is at least 1% better;
   - ties never flip, because the estimate itself jitters by one tile with camera/register timing.
   An intermediate version that switched on ties produced 1,025 ghost observations; that is why the margin exists.
4. **Band rings stopped spinning.** When a band ring came from history, its saved pattern snapshot was used, so it froze.
   Live patterns are now used whenever the ROM map confirms the word or the tile is a ring (1-4).
   Switch: `WIDEHISTORYPATTERNS=1` (old).
5. **Capture timing.** History writes now bring the world camera up to date before filing (`WIDENOCAPTURESYNC=1` = old).
   Defensive; no measured effect.
6. **RingTrace launcher closed immediately with an empty file.** `setvbuf(f, nullptr, _IOLBF, 0)` is an invalid parameter
   for MSVC's C runtime and terminates the program. Fixed (unbuffered).

## Verification (headless)
- User's route (Secret Plant act 1, 12 drop points in the piston/hover-platform area, every frame, teleport transitions excluded, 2,027 frames):
  frames with band error > 5% above the native level: r106 52 -> r107 0; > 2%: 145 -> 33. The remaining 33 are moving
  platforms (sprites) and ring animation phases.
- Rings, NSI back-and-forth with natural collection: 0 ghost / 0 hidden. Band rows that animate: 745 -> 1,055.
  Rows that never changed: 212 -> 139.
- See the end of this file for the wider regression results.

## Wider regression (headless)
Band tile mismatches from all-stage-style sweeps (r106, or r105 where no r106 sweep exists, -> r107):
- Neo South Island: 1,713 -> 1,489
- Secret Plant: 1,078 -> 694
- Aquatic Base: 3,779 -> 3,814 (unchanged; mostly title-card/fade frames)
- Aquatic Relief: 1,258 -> 1,241
- Gigantic Angel: 1,415 -> 224

Other checks:
- Secret Plant teleport exploration, truth check: the same few flagged frames as r106. On inspection these are
  locator artifacts (uniform red sky, a pixel-shifted match).
- NSI boss fight: no seam breaks.
- ctest 16/16. 4:3 is byte-identical to r104 over 300 frames.

## New tools / switches
- `tools/render_map.py ROM VRAMDUMP LAYOUT OUT.png`: full ROM map render (ground truth).
- `tools/truth_check.py` / `truth_check2.py`: band pixels vs that render.
- Headless `VRAMDUMP=frame:path` writes VRAM (16 KB) followed by work RAM.
- `WIDEHISTDBG=word` also logs history refreshes.
