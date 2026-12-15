# r99: plane-0 camera-limit shift (root cause of misplaced tiles/rings in widescreen)

Root cause (verified headless, realplay route, Act 1 + Act 2):
The game keeps one camera struct per scroll plane (stride 0x16): plane 0 pos at 0x5056, limits at
0x5064/0x5066; plane 1 pos at 0x506C, limits at 0x507A/0x507C. Plane 0's position is derived from its
own limit start: pos0 = start0 + (cam1 - start1). The SetCameraLimits hook only shrank plane 1
(`A != 0`), so in widescreen start1 = 119 but start0 stayed 64 and plane 0 scrolled 55 px behind the
camera for the entire level (native: scroll0 == scroll1 == cam; wide before fix: scroll0 == cam - 55).

Visible effects: plane-0 content (rings drawn as tiles, loop stairs/posts, foreground decor, waterfalls)
drawn 55 px out of place, duplicated rows of rings, and an oracle calibration that kept jumping between
x offsets 0/6/7 tiles (55/8 = 6.9) with repeated recalibration requests.

Fix (src/port/hooks.cpp): SetCameraLimits shrinks planes 0 and 1; SetCameraPos clamps against the
plane's own limit start (0x5064 + 0x16 * plane).

Evidence: scroll0 - scroll1 == 0 on every gameplay frame (was 201 = -55). Each act calibrates once at
1000 permille with offset x = 0 and never requests recalibration (before: 6 recalibrations in Act 1,
match down to 674). Player/camera trajectory identical to r98 (cam 1963/2329/3784 at 2100/2400/3000).
15/15 CTests. Diagnostic added: CAMREG=1 prints per-frame camera RAM vs. scroll registers.
Not verified: Windows SDL build play, zones beyond NSI Act 1/2.
