# r105: all-stage widescreen sweep and fixes (includes the r104 ring fix)

Package: source only. Verified headless (the same emulator, hooks and renderer as the SDL frontend), not yet played on Windows.

## What was swept
Every widescreen-eligible stage, forced with `LEVEL_FORCE`: 0/1 Neo South Island, 2/3 Secret Plant, 4/5 Cosmic Casino,
6/7 Aquatic Relief, 9 Aquatic Base, 10/11 Gigantic Angel. Sonic runs right, jumps, and is hopped forward when stuck
(`STUCKHOP=96`). Each run lasted 9000 frames, with a snapshot every 10 frames (about 7,500 frames across all stages), including deaths, respawns, title cards and act ends.
The Neo South Island boss fight and end capsule were checked with `TELEPORTXY`.

Two automatic checks (in `tools/`):
- `band_check.py` (with `BANDLOG=`): every side-band tile drawn by the extended renderer is compared with the game's
  own native-window tile at the same world position once it scrolls into view.
- `seam_check.py`: flags frames where the picture breaks exactly at the band/native seams (x=55, x=215).

## Fixes
1. **Pale strip at every act start and respawn (native centre).** The level's opening full-screen draw
   (caller of `SetCameraPos` at `0x2918E2`) restores its own unclamped camera X (64) after our clamp, and draws 24
   columns from X/32. With the widescreen camera start (119), the last 23 px of the native view were never drawn: a pale
   backdrop strip on the right through the title card and the first widescreen frames. New hook `kInitialDrawX`
   (`0x2918E8`) makes the draw start at the camera position actually used. Diagnostic switch: `WIDENOINITDRAWFIX=1`.
2. **55 px camera jump when the title card ends.** The level camera (plane 1) no longer drops back to its 4:3 start
   for the card. The card is still presented in 4:3 with the ROM patches off, exactly as before; only the camera start is kept.
   Respawns no longer show a stale right edge for about 8 frames. Diagnostic switch: `WIDECARDLEGACY=1`.
3. **Side bands stretching edge columns after a camera discontinuity** (respawn, warps, fast snaps) in low-detail
   areas (Aquatic Base interiors, open sky). The ROM-map oracle could not re-identify its position from a uniform
   window, so the bands smeared the edge column (dense dot columns on the orange walls). The oracle now records an
   anchor between the game camera (RAM `0x5056`/`0x506C`) and the map (map_x = cam_x/8 + a, map_y = b - cam_y/8,
   constant per layout) and uses it to recover, confirmed against the native window. Diagnostic switch: `WIDENOORACLEANCHOR=1`.
4. (r104) Collected rings stayed visible in the centre. See `R104_COLLECTED_RING_FIX_2026-10-23.md`.

Headless now mirrors the frontend (extended renderer always on in widescreen mode; `HEADLESS_SCENEGATED=1` = old).

## Results
- Band tile agreement with the game's own tiles: about 97-99.9% per stage. Most remaining mismatches fall on death fades
  and title-card transitions, where no widescreen picture is presented, or on dynamic tiles (collected rings, animated runtime art).
- Checked visually: NSI boss and capsule, Aquatic Base girders and bridge, Cosmic Casino bowls and buildings, Secret Plant water,
  Aquatic Relief jungle and bricks. No distorted tiles or misplaced objects found in the bands.
- Regression checks: ctest 16/16. 4:3 (`WIDE=0`) is byte-identical to r104 over 300 sampled frames. The ring fix still holds.
  A mid-stage widescreen OFF/ON toggle is clean. Levels 8/12/13/14 stay 4:3 (unit test).

## Known, not changed
- Sonic starts in the left band at stage start. Through the 4:3 title card he is just left of the native window (as in r104).
- Objects whose centre is beyond about 224 px right of the native left edge are not loaded by the game's own window,
  so a wide object can show its last 8-16 px late at the far right edge.
- Only the NSI boss was reached in headless. Teleports into the other act-2 boss arenas landed Sonic in walls.

## New headless switches
`STUCKHOP=px`, `TELEPORTXY=frame:x:y`, `BANDLOG=path`, `HEADLESS_SCENEGATED=1`, plus the r104 ones
(`RINGFORCE`, `RAMWATCH`, `ITRACE`, `RINGPC`, `SCROLLLOG`, `POKE16`).
