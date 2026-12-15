# r113: Robotnik's machine no longer vanishes in the last fight (widescreen; builds on r112)

**Symptom** (Redux v0.1.0's known bug, inherited by r112): in the final level (12), in 16:9 or 16:10,
Robotnik's machine disappeared as it drifted out to the right of the arena. The hull went at once
while its left half was still well inside the picture, leaving Eggman's sprites floating at the edge.
Reproduced headless: `WIDE=1 LEVEL_FORCE=12 RINGFORCE=50` with Sonic idle, frame 3848.

**Cause.** The hull is a block of plane-1 tiles drawn by `0x3A5560`. Before drawing anything it calls the
game's object range test `0x39F4AC` (at `0x3A55EA`) and skips all of the drawing when that says "out of
range" (`JR C` at `0x3A55EE`). The test takes the object's x less the camera's, adds 64 and requires
it below `0x120` (unsigned): screen x -64..223 (`SUB DE,WA` 0x39F4B5, `ADD DE,0x40`, `CP DE,0x120`
0x39F4BB, `JR NC` 0x39F4BF -> `SCF`, `RET`). Redux widened the half-hull tests (`HULL_LEFT/RIGHT`) but
not this one, so with the hull's middle at x 224 the game dropped the whole hull while the wide
picture still showed x up to 215 + the hull's 76-pixel half width. (The original 160-pixel screen
loses the hull's last 12 pixels early the same way, as 76 > 64.)

Not the cause: Robotnik's run in the level's opening (Redux's `ACTOR_EXIT` already widens it; checked
pixel by pixel, he slides off the 270-pixel edge), the plane-1 lap window (its `p1_lo` jumps by 32 at
x 215 only because the game blanks the right half there, as intended).

**Fix** (`ngpc/wide_sprites.cpp`, `OBJECT_RANGE` hook at `0x39F4BF`): with a wide view the test keeps
an object for screen x from -64 - (view's left reach) to 224 + (view's right reach), as Redux's other
culls are widened. For the hull's call (return address `0x3A55EE`) the slack is its half width, 76, so
it leaves the picture whole. Original aspect: no change (the hook does nothing without a margin).

**Results**
- 16:9: the hull's leftmost pixel moves 211 -> 267 over frames 3836-3866 and leaves the 270-pixel
  edge; before, it was gone at 3848. 16:10: leaves the 243-pixel edge the same way.
- The test has 11 callers (bosses' bodies and objects). 14-level sweep, 16:9, 6000 frames each: wide
  frames and level agreement identical to r112; the player logs are byte-identical in 13 levels. In
  level 7 the camera updates one frame later at frame 3493 (an object kept a little longer moves the
  game's tick, as Redux documents for its other widened culls); positions agree again at 3600, 4500,
  5500 and 5999.
- `test-game_host` gains check 6: the hull stays a drawn plane-1 block on all 16 frames 3846-3861 as it
  leaves (2 of 16 without the fix). ctest 19/19.
- `spa-headless` gains `BOSSLOG=A:B` (bosses' screen x, plane-1 window) and `ITRACE=F` (every instruction
  of frame F), used to find this.

Still open from Redux's notes: level 12's boss tasks are not in `level_map`'s boss code ranges
(`boss_count` is 0 in the fight), so the plane-1 lap follows the block's last position rather than the
boss's x. It held through the whole fight in the runs above, but it is the less robust path.
