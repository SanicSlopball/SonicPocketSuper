# r90 Candidate — Stale Tile-Ring / Widescreen Visual Repair

**Date:** 2026-10-20  
**Status:** Targeted candidate; full manual-video acceptance not yet verified.

## Progress

`███████░░░ 75%` — diagnosis and a bounded candidate patch are in place, with repeatable headless route evidence and all tests passing. This is investigation progress, not an estimate that widescreen is 75% complete.

## What the latest video showed

The new gameplay recording still shows two visible symptoms:

1. A transient brown checkerboard/terrain corruption while moving forward (most visible in the sampled frame near 23 seconds, with the symptom mostly clearing by approximately 27 seconds).
2. Ring graphics that can appear as narrow vertical yellow strips.

The deterministic headless route does not reproduce the exact scene/timing from the video. Therefore a better score on that route is not, by itself, proof the manual-video defect is fixed.

## Evidence that motivated this patch

Trace work found repeated blank/nonblank disagreements at the scrolling tile-map frontier and at reused slots in the 32×32 physical map ring. The same physical address can validly map to different source coordinates after a wrap, so a write of blank word `0x1E00` is not sufficient proof of a faulty write by itself. However, the previous live-override policy allowed any nonblank live tile to replace a ROM-oracle blank. That let stale nonblank contents from a reused ring slot remain visible where the oracle described an empty cell.

The previous policy was effectively:

```cpp
return (live_word & 0x01ff) != 0 || (rom_word & 0x01ff) == 0;
```

The candidate now requires both the ROM word and the live word to be nonblank before preserving a live override. This rejects stale nonblank words in ROM-defined blank cells while retaining nonblank-to-nonblank overrides for dynamic changes.

## Candidate changes

### 1. Narrow live-override rule

`src/ngpc/extended_tile_mapping.h`:

```cpp
return (rom_word & 0x01ff) != 0 && (live_word & 0x01ff) != 0;
```

### 2. High-confidence native-window blank/nonblank repair

`src/ngpc/k2ge.cpp` now has a second guard in the native-window draw path. It is active only when:

- widescreen/extended rendering is enabled;
- the plane's ROM map oracle is calibrated and available; and
- the latest oracle match score for that plane is at least 800‰.

When enabled, it replaces the live map word only where exactly one of the live map and ROM oracle reports tile-index zero (blank). Nonblank-to-nonblank differences are deliberately left alone. It does not run in normal-width mode and is disabled when alignment confidence falls below 800‰. This is a targeted attempt to prevent stale/non-streamed ring slots from appearing as terrain/object occlusion, not a general map replacement.

### 3. Test updates

`tests/test_widescreen_geometry.cpp` now covers the revised blank/nonblank override decision. Diagnostic plane/sprite isolation environment switches remain available for continued investigation.

## Controlled results

Fresh Release configuration/build and CTest run from `/mnt/data/r90work` completed successfully with the ROM path configured:

- **15/15 CTests passed** (`ctest-r90.log`).
- On `tests/gameplay-route-42.txt`, the prior plane-0 override counts at frame 3000 were 2,781 captures / 46,108 uses. With the new policy, that run showed 0/0 at frame 3000, while plane-0 sampled oracle agreement was 939‰. Plane 1 stayed at 1000‰.
- Candidate sampled plane-0 agreement: frame 2400 = 949‰; frame 2700 = 849‰; frame 3000 = 939‰; frame 3300 = 1000‰; frame 3600 = 1000‰. The center repair is confidence-gated, so at the transition route's frame 2400 score of 345‰ it remains inactive.
- Comparing old and candidate 2700 screenshots at 270×152 shows 1,681 pixels changed. This includes the native viewport, where blank/nonblank conflicts were corrected, and recovered several previously obscured scene/ring shapes. Frame 2400 changed 667 pixels; frame 3000 changed 860; frames 3300 and 3600 were pixel-identical in this route.
- The transition route changed 720 pixels at frame 3300 when its confidence was 949‰, while its low-confidence frame 2400 was untouched.

These results establish that the patch changes the targeted map cells under its gate. They do **not** establish that it eliminates the broad checkerboard in the supplied manual recording. The narrow ring strips also remain an independent unresolved symptom; the candidate does not yet include a ring sprite clipping fix.

## Files and repeatability

- Source: `sonic-pocket-r90-widescreen-candidate-source.zip`
- Before/after frame: `R90_VISUAL_BEFORE_AFTER_F2700.png`
- Evidence/log archive: `sonic-pocket-r90-visual-evidence.zip`
- Build/test log in source package: `build-r90.log`, `ctest-r90.log`
- ROM is not included. No Windows/SDL playable executable was produced as part of this candidate.

## Additional plane/sprite isolation test (frame 2700)

The diagnostic harness was rerun at frame 2700 with each render layer hidden independently. Pixel counts below are differences from the unmodified r90 candidate frame, not error counts:

- `WIDEHIDESPRITES=1`: 541 pixels changed. The ring-like outlines and edge pattern largely remain, so the principal artifact is not explained by sprite rendering alone.
- `WIDEHIDEPLANE0=1`: 900 pixels changed.
- `WIDEHIDEPLANE1=1`: 11,534 pixels changed; this removes a much larger share of the visible composition.

This supports prioritizing tile-map/scroll-plane mapping and composition before adding a separate sprite clipping change. The frame-2700 test is not the same scene as the most corrupted section around 23 seconds in the manual video, so it narrows the investigation but does not identify the final source of the video artifact. The three isolation screenshots are included in the evidence archive.

## Acceptance still required

Run the same forward-movement segment as the supplied video using the candidate build. Compare the time/location of the checkerboard and ring strips directly. If the checkerboard remains, use the existing plane/sprite isolation switches on that exact segment to distinguish tile-map corruption from sprite/background composition before making another renderer change. Do not claim full resolution until that comparison is repeatable.
