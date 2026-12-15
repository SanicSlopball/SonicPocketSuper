# r106: side-band distortions (Secret Plant), collected rings in the bands, NSI boss fragments

Package: source only. Verified headless, not yet played on Windows. Includes everything from r104/r105.

## 1. Distorted tiles in the bands (Secret Plant act 1 and anywhere after a camera jump)
Cause: the band renderer finds a plane's ROM-map position ("oracle") by matching the native window against the map.
Secret Plant repeats structures closely enough that this locked onto a position 64 tiles (512 px) off at 98.9% agreement.
The bands then drew another part of the factory: grey panels where the scene had the red city, and a seam at the
native edge. The r105 camera anchor learned from such a calibration and repeated the error. When agreement dropped,
the stale offset was kept for about 90 frames.
Fix: the position now comes from the game camera first. RAM structs 0x5056/0x506C give map_x = cam_x/8 and top map row =
map_h - 19 - cam_y/8 (camera Y is bottom-up, 19 = screen rows). The native window only confirms it (+-1 column,
+-2 rows). The old window searches remain as a fallback with their 45-frame back-off; the camera check retries every 4
frames. After any discontinuity the oracle recovers on the next frame. Switch: `WIDENOCAMERAORACLE=1`.

## 2. Collected rings reappearing in the side bands
Cause: the bands draw rings from the ROM map and relied on having seen the game erase them (world history). That history
is lost on reverse scrolling, slot reuse or discontinuities.
Fix: the game's own collected-ring bitmap is used directly. Found by tracing the pickup: 0x3986xx -> 0x291C85/0x291CA3
and SET at 0x291CBF. Byte 0x509A + (map_ty/2)*stride + (map_tx/2)/8, bit (map_tx/2)&7, stride = word at 0x667A.
Verified against the ROM map: every set bit sits exactly on a 2x2 ring. Ring tiles (index 1-4) at collected cells are
blank in the bands, and the old never-written-cell ring repair can no longer put a collected ring back into VRAM.
Switch: `WIDENORINGBITMAP=1`.

## 3. NSI boss: fragments at the far right of the right band while Eggman is at the left edge
Cause: the boss's plane tiles are drawn into ring columns left of the screen. With 12 off-screen ring columns but 7
needed for each band, those slots are ambiguous. The world history assumed "ahead", so the boss tail showed up 200 px
away at the right edge. The column that is 2 px visible on the right had been treated as fully visible.
Fix: history entries written outside the 20 fully visible columns are trusted only when the position is certain:
- the word matches the ROM map there (or the other candidate matches, which then picks that side), or
- the plane really scrolled in that direction (net >= 6 px over 8 frames, so screen shake does not count).
Untrusted entries are never drawn. Switch: `WIDENOHISTORYTRUST=1`.
Also: sprite X for the widened canvas now follows chained-piece offsets as signed deltas, so multi-piece objects cannot
split across x=0 (`WIDENOSPRITEXFIX=1` = old decode). It did not change the tested boss frames; it is defensive.

Correction found during verification: the first camera formula rounded camera_y/8 down, which is one row off whenever
cam_y % 8 != 0. It now floors (map_h*8 - 152 - cam_y)/8. Every accepted camera calibration in the NSI, Secret Plant and
Aquatic Base checks matched the estimate exactly.

## Verification (headless)
- Secret Plant act 1, left/right oscillation with teleports across the act: band tile mismatches 10,578 -> 616 (-94%).
  The seam-break excess fell from 7.7 to 5.6 on average.
- All-stage-style sweeps, band tile mismatches: Secret Plant 1,953 -> 1,078, Neo South Island 3,329 -> 1,713,
  Aquatic Base 4,564 -> 3,779. Most of what remains is title-card and fade frames.
- Rings (Neo South Island, Cosmic Casino, Aquatic Relief and Gigantic Angel, natural collection with left/right movement): Gigantic Angel ghost rings in the
  bands 32 -> 0. Every collected-ring bitmap bit sits on a ROM-map ring.
- NSI boss, Sonic held against the arena wall while Eggman roams: the tail fragment that appeared at the far right of the right
  band while Eggman was at the left edge is gone in every frame of the fight.
- ctest 16/16. 4:3 is byte-identical to r104 over 300 frames.

## New headless switches
`RUNOSC=R:L` (alternate right/left), `TELEPORTS=f:x:y,...`, `RUNRIGHT_END=frame`, `BANDDUMP=frame` (every band tile with
map coords), `RINGBITDUMP=frame` (collected-ring bitmap), `WIDEHISTDBG=word` (history writes of one tile word).
Checkers in tools/: `band_check.py`, `seam_check.py`, `ring_check.py`.
