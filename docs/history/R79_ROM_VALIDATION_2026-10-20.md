# R79 — ROM-backed r78 validation (2026-10-20)

## Inputs
- Source: Claude-provided `sonic-pocket-r78-source(1).zip`
- ROM: user-provided `cartridge(4).ngc` (2 MiB)
- Build: clean CMake Release build in `build-verify`
- Executable: `build-verify/spa-headless`

## Build/tests
- Clean configure and Release compilation succeeded.
- CTest: 15/15 passed.

## Runtime checks
Ran `tests/gameplay-route-transition.txt` for 4,700 frames in two separate processes:
- normal: `WIDE=0`
- wide: `WIDE=1`
Both processes completed normally.
- Both runs loaded layout pointer `0x002A3590` at frame 1907.
- Both runs remained on that layout through frame 4700; no later layout-pointer transition was observed.
- Wide-mode WIDESTATS: plane 1 remained at 1000/1000 native-window agreement; plane 0 varied across samples (669 at frame 2400, 994 at 2700, 1000 at 3000, 979 at 3300, 1000 at 3600, 989 at 4200, 969 at 4500; final 979). This is calibration/native-window agreement, not proof that all extended scenery is correct.

## Interpretation
- The r78 parser/environment fixes compile and pass all included tests.
- The ROM-backed run confirms the level is loaded and active in both modes, avoiding the earlier title-screen-only state.
- This route did NOT demonstrate a second real layout/scene transition. Therefore r78's broader claim of a verified scene transition is not independently reproduced by this run.
- No source logic was changed in this validation checkpoint; this is a reproducible build + runtime evidence package, not a claimed gameplay fix.

## Next steps
1. Improve the input route so it reaches a known stage exit and confirm layout pointer change while gameplay is visible.
2. Capture and compare identical normal/wide frames at 2400, 2700, 3000, 3600 and 4500.
3. Investigate plane-0 oracle agreement dips and validate side tiles/object visibility.
4. Do not patch the camera reset unless a real gameplay failure is reproduced independently of the route parser.
