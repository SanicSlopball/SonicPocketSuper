# r104: collected rings no longer stay visible in widescreen

## Root cause
`k2ge::draw_scroll_plane()` had an r90 "center repair" (`use_center_repair`) that ran in the **native**
render path (viewport_offset == 0), which produces the centre of the widescreen picture. It was active
whenever widescreen was on (`extended_rendering_enabled`). When exactly one of the live VRAM cell and the ROM map said "blank", it drew
the ROM map word.

A collected ring is exactly that case:
- Pickup (`39C8EF` -> `39C934` -> erase routine `3986xx`) writes `0x0000` to the ring's 2x2 plane-0 cells
  (`3986D4`/`3986E6`) and sets a bit in the game's collected-ring bitmap (`291CBF`, around `0x5700`).
  `AddRings` (`39C249`) then increments the BCD counter at `0x67A8`.
- The ROM map still holds the ring, so the native renderer drew it again: the counter went up and VRAM
  was correct, but the ring stayed on screen. 4:3 never turns on this path, which is why only widescreen
  showed the bug.
- None of the r102 ring-debug switches controlled this code (`WIDENOCENTERREPAIR` was not among them),
  and the earlier diagnostics checked VRAM writes (which were correct), not the rendered centre pixels.

## Fix
The centre repair is now off by default; set `WIDECENTERREPAIR=1` to turn it back on as a diagnostic.
The centre is again the game's own render, as designed. `Run-Widescreen-Standard.bat` clears the variable, and the launcher test checks for that.

## Evidence (headless, WIDE=1, natural ring count)
- realplay route frames 1340-2598: before the fix, collected rings stay drawn behind Sonic (counter 3, 6, ...).
  After the fix they vanish. 630 frames compared: every centre pixel difference is a ring colour
  (yellow / white / ring brown).
- RUNRIGHT run frames 2100-8990 (Act 1, special stage, Act 2), 690 frames: 496 differ in the centre, and
  all of the difference pixels are those same three ring colours. No other content depended on the repair.
- The game state is identical with and without the fix (the repair only changed rendering, never VRAM).
- ctest: 16/16 pass.

## New headless diagnostics (env, headless only)
`RINGFORCE=n|-1` (ring count forced from frame 2000, default 99; -1 = natural), `RAMWATCH=lo:hi` (CPU writes
with PC + stack), `ITRACE=frame:lo:hi` (per-instruction registers), `RINGPC=path` (plane-0 VRAM writes with PC),
`SCROLLLOG=1`, `POKE16=frame:addr:delta`. `Machine::write_watch` is a null-by-default write callback.

Package: source only. Not yet played on Windows.
