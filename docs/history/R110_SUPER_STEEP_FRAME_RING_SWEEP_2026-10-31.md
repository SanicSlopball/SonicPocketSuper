# r110: upside-down Super Sonic frame on loops/slopes, ghost-ring re-sweep

Package: source only. Verified headless, not yet built or played on Windows. Includes r104-r109.

## 1. Upside-down Super Sonic running frame (fixed)
- Which frame: Sonic's steep-slope / loop run frames, sprite IDs **0x33-0x36**. In Super mode these are replaced with
  Chaotic Space Super sprite **0x0446 + 0x044E** (`SuperPose::Steep`, ROM 0x6F9A / 0x706E).
  The other replaced families (flat 0x0E-0x11, 22-degree 0x2F-0x32, 45-degree 0x37-0x3A) were already correct.
- Cause: Sonic's own 0x33-0x36 art faces the opposite way to the Super art (the game draws it H-mirrored while running
  right). With the game's flags passed through unchanged, the 135-degree Super frame came out with the shoes pointing
  up: Super Sonic on his head.
- Fix (`src/port/super_sprites.cpp`, `super_pose_mirror_toggle`): the Steep replacement is drawn with the vertical mirror
  bit toggled. Same frame, same left/right facing, right side up. The centring offset uses the same flags.
  `SUPERSTEEPOLD=1` = r109 behaviour.
- Evidence:
  - Shoe direction (shoe pixels vs body centre, after mirror flags), Sonic's own frame vs the Super replacement, for
    every replaced frame the game drew in 13 headless Super runs (levels 0-7, 9, 10):
    r109 steep frames 60-80 degrees off (shoes up); r110 11-30 degrees. All other families unchanged (15-43 degrees;
    the floating Super poses lean by design).
  - Level 3, frames 2462-2502 (45-degree slope): Sonic's art, r109 and r110 rendered side by side; r110 matches
    Sonic's orientation.
  - New unit check in `tests/test_super_sprites.cpp`: shoe direction for IDs 0x33-0x36 (and 0x2F, 0x37) under all four
    mirror combinations, within 50 degrees. It fails 16 times with `SUPERSTEEPOLD=1`, passes with the fix.

## 2. Ghost rings (re-sweep, nothing new found)
- 12 headless runs, 6,500 frames each, side-band logging on (`BANDLOG`, `TRUEGHOST`). Levels 0, 1, 2, 3, 4, 5, 6, 7, 9, 10,
  left/right oscillation (Right 300 / Left 200 and other mixes), 7 runs with Super Sonic.
- Game's own collected-ring bitmap: **0 band rings drawn over a collected ring** in all runs. The only uncalibrated
  ring draws are the known 8 per respawn/level start.
- The band-vs-native ring comparison (`tools/ring_check.py`) flagged entries only in the first ~200 frames after the
  test harness forces a level (level 1: 128, level 9: 124 + 144 hidden). Frame inspection: the rings are drawn in
  the right place, scroll in from the band and are collected normally. The flags come from a one-time 32-column
  (one VRAM ring width) shift in the band's world-column labels at level start, not from visible tiles.
  Logged as a bookkeeping limitation, not fixed.
- Not reproduced from the user's videos (they show the Super frame bug, not a ghost ring). If one is seen,
  `Run-Widescreen-RingTrace.bat` logs `BANDRING` lines (r108).

## New diagnostic switches (headless)
- `SUPERPOSELOG=path|-` logs every replaced player sprite: ID, layer, flags, Sonic's collection, pose, xvel/yvel/angle.
  With `-` the headless harness interleaves `F <frame>` lines on stderr.
- `SUPERKEEPSONICART=1` keeps Sonic's own art for run frames while Super, for orientation comparisons.
- `SUPERSTEEPOLD=1` restores the r109 steep frame.

ctest 16/16 (with `-DSPA_ROM=...`). The SDL frontend was not compiled here (no SDL3); the change is in the shared port
library, which the frontend links unchanged.
