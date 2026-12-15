# r66 — Widescreen A/B diagnostic

## Purpose
Compare the same scripted route captured with `WIDE` unset and `WIDE=1`, using matching PNG frame numbers. This is a diagnostic comparison, not a fix for the black scene.

## Reproduction
With `cartridge.ngc` available, configure/build the project and run from this source directory:

```sh
TRANSITIONTRACE=1 ./build/spa-headless /path/to/cartridge.ngc tests/gameplay-route-transition.txt 4640 /tmp/normal 4628:4640:1
WIDE=1 TRANSITIONTRACE=1 ./build/spa-headless /path/to/cartridge.ngc tests/gameplay-route-transition.txt 4640 /tmp/wide 4628:4640:1
python tools/compare_widescreen_runs.py /tmp/normal /tmp/wide
```

## Observed result in the current recovered checkpoint
Both runs return exit status 0 and report zero hang frames. The normal capture is 160x152; the widened capture is 270x152 on frames 4633–4634, confirming the extended capture path is active at those frames.

- Normal: all-black frames 4633–4638.
- WIDE=1: all-black frames 4632–4637.
- Both runs share the black interval 4633–4637, while onset/offset differs by one frame.
- The trace in the wide run reports a camera reset at frame 2951, a layout change at frame 4633, and gate transitions around those events.

## Interpretation
The black-scene failure is **not exclusive to widescreen** in this scripted run, so attributing it solely to the extended renderer would be unsupported. The one-frame differences and the 270-pixel output at frames 4633–4634 still merit examination, but the shared black interval points toward a common scene/game lifecycle or capture-path issue. This A/B route does not prove a genuine level exit and must not be counted as level-transition acceptance.

## Changes in r66
- Added `tools/compare_widescreen_runs.py` to pair frames, detect all-black images, report output dimension differences, and distinguish shared failures from widescreen-only failures.
- Added three unit tests for shared black frames, wide-only black frames, and non-overlapping frame sets.
- Registered the test with CTest.

## Verification
- Clean Release build: successful, 36 build steps on initial configuration.
- CTest: 14/14 passed.
- Runtime A/B route: both runs completed with exit status 0; no hang frames reported.
- Remaining: root cause unresolved; no renderer logic changed.
