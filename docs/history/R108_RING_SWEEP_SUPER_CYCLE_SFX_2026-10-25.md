# r108: band ghost-ring sweep, Chaotic Space Super palette cycle, transformation SFX

## 1. Side-band ghost rings (NSI Act 1 / Act 2) - not reproduced, detector added
- New headless check `TRUEGHOST=1`: for every side-band ring tile drawn, ask the game's own collected-ring bitmap
  (independent of the renderer path that drew it) and flag tiles drawn while the band mapping is uncalibrated.
- Sweep (headless, every frame, NSI1 -> NSI2): 6 routes, about 45,000 frames: run right with and without the
  99-ring forcing, four left/right oscillation routes (two with Super Sonic), including deaths/respawns and act 1 -> 2.
  Result: **0 band rings drawn over a collected ring**. The only flagged frames are 4 frames per respawn while the
  mapping recalibrates; those rings are real (uncollected) and in the right place (checked visually, frames 3178-3186).
- Not reproduced, therefore NOT claimed fixed. To catch the user's case, `Run-Widescreen-RingTrace.bat` now also
  writes `BANDRING` lines to ring_trace.txt for any band ring that the game has already collected, or that is drawn
  while uncalibrated (map coords, word, source, camera, layout, frame). One line per tile per second at most.
- Other headless additions: `HOLDLEFT=f0:f1`, `SPRPALDUMP=frame`, `SPRPALLOG=1`, `PALIDLOG=1`, `PALWPC=1`,
  `SFXTEST=id:frame:out.wav` (+ `SFXMUTE=1`).

## 2. Super palette cycle = Chaotic Space boss fight
- Traced (LEVEL_FORCE=13, the Chaotic Space boss fight): the game itself toggles Super Sonic's body palette entry in
  PalObj_Sprite between 0x110 (gold) and 0x111 (white) every frame for the whole fight.
- Normal stages refresh sprite palettes only every second frame, so the host now toggles 0x110/0x111 every
  2 frames during gameplay (per-frame toggling aliased to steady gold, measured). Verified in NSI: VRAM body line
  alternates 00df/0fff (303/297 of 600 frames). Transformation flash unchanged. `SUPERNOCYCLE=1` = old steady gold.

## 3. Transformation SFX
- The game's sound queue: 16 bytes at 0x69EC, write index 0x69FD (the game's own writes traced). The host pushes one
  id when the transformation starts. Default 0x18; `SUPER_SFX=hex` picks another, `SUPER_SFX=0` = none
  (the launchers set the default; verified the id is queued at the transformation frame).
- All ids 0x00-0x7F were rendered with the emulator's own audio (music stopped with 0xFF): 14 distinct SFX,
  even ids 0x02-0x1C (odd ids and >= 0x1E are silent/duplicates). Files: sfx_audition.zip.

## Verification / caveats
- Headless only. ctest 16/16. The SDL frontend was not compiled here (no SDL3 in this environment); the new
  frontend trace code was syntax-checked against the real headers.
