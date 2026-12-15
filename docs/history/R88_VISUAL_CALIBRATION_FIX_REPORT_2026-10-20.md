# r88 — retained oracle calibration / widescreen visual investigation

**Date:** 2026-10-20  
**Status:** targeted source change; still needs in-game visual acceptance on the user's exact defect scene.  
**Package type:** source checkpoint plus diagnostics (not a Windows playable build; ROM not bundled).

## Progress bar

`[███████░░░] 70%` — the stale ring-to-ROM calibration failure is now reproduced and addressed in a narrow candidate patch. Overall widescreen visual correctness remains unverified; the checkerboard seen in the supplied manual-play video was not reproduced by this fixed-route capture.

## What changed

In `src/ngpc/k2ge.h` and `src/ngpc/k2ge.cpp`, a low native-window oracle score now requests a new calibration attempt without immediately disabling the last validated mapping. A successful fresh calibration replaces the old offset and clears the pending request. If a scan fails, the last mapping remains available while retries are rate-limited by the existing 45-frame backoff.

This avoids two bad behaviours observed during testing:

1. The original 60% invalidation threshold allowed a stale horizontal offset to remain active even after agreement fell substantially.
2. The stricter experiment disabled the oracle entirely for a long stretch whenever a fresh candidate could not meet the 90% search threshold, leaving side rendering to fall back to history.

## Controlled evidence

Both runs used the same ROM (`/mnt/data/cartridge(4).ngc`), route (`tests/gameplay-route-42.txt`), `WIDE=1`, and a 3001-frame run.

| Measurement | Baseline r85 | r88 candidate |
|---|---:|---:|
| Plane 0 calibration offset at frame 3000 | `(6,41)` | `(0,41)` |
| Plane 0 native-window oracle agreement | 661‰ (66.1%) | 939‰ (93.9%) |
| Plane 0 mismatches in the 399-cell diagnostic window | 135 | 24 |
| Plane 1 agreement | 1000‰ | 1000‰ |

That is **111 fewer plane-0 mismatches**, an 82.2% reduction in that sampled window. The calibration trace explains the difference: r88 initially calibrated to `(6,41)`, then at frame 2240 detected 879‰ agreement and immediately found a replacement `(0,41)` at 979‰. It retained that last proven mapping when later samples became ambiguous, and reacquired stronger calibrations when the search could validate them.

At frame 3000 the same route produced 939‰ agreement and 24 mismatches, rather than the baseline's 661‰ and 135 mismatches. This is a repeatable diagnostic improvement, not proof that every side tile is correct.

## Regression / validation

- `cmake --build build-r88 --config Release --parallel 2`: passed.
- `ctest --test-dir build-r88 --output-on-failure`: **15/15 passed**.
- The central 160-pixel image crop was pixel-identical between the baseline and r88 for sampled frames 2400, 2700, and 3000. This is consistent with the existing invariant that the original native framebuffer is copied into the center.
- Sampled side-band pixels changed after the recalibration update; calibration and mismatch statistics show the improvement above.

## Remaining work

- The supplied 23-second gameplay frame with the broad brown checkerboard background was inspected again, but this route/capture did not reproduce that exact visual symptom. It still needs a route or live capture that reaches the same scene and direction of travel.
- The rings rendered as narrow strips in the supplied video are still a separate object/sprite-bound investigation.
- No changes were made to Super Sonic physics, collision, object rewards, or the native center composition.
- No Windows/SDL playable build was produced, and no claim of complete widescreen acceptance is made.

## Reproduction commands

Baseline diagnostic:

```sh
WIDE=1 WIDECALDBG=1 WIDESTATS=1 WIDEMISMATCH=3000 \
  ./build-r85/spa-headless '/mnt/data/cartridge(4).ngc' \
  tests/gameplay-route-42.txt 3001 out 3000:3000:1
```

Candidate diagnostic:

```sh
WIDE=1 WIDECALDBG=1 WIDESTATS=1 WIDEMISMATCH=3000 \
  ./build-r88/spa-headless '/mnt/data/cartridge(4).ngc' \
  tests/gameplay-route-42.txt 3001 out 3000:3000:1
```

See `r88-ring-track/targeted-after.stderr` for targeted mismatch rows and `r88-ring-track/retained-cal.stderr` for the recalibration lifecycle.
