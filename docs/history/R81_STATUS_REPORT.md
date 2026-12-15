# r81 status report — 2026-10-20

## Package type
Source + handoff checkpoint. It is not a newly verified Windows/playable desktop executable. The existing Linux `spa-headless` diagnostic binary was built from this baseline.

## Verification
- ROM-backed testing has used `/mnt/data/cartridge(4).ngc`.
- Release build baseline compiled successfully.
- Latest CTest run: 15/15 passed.
- Normal-mode runs with `WIDE` unset and `WIDE=0` matched for the tested route.
- A session-end divergence remains between normal and widescreen runs and has not been explained or fixed.
- Plane 1 native-window oracle agreement is consistently 1000/1000 in wide mode at sampled points. Plane 0 is variable and remains unresolved.
- No gameplay code change is claimed in this checkpoint; this is a validated baseline plus explicit investigation plan.

## Estimated progress
- Build/test baseline: complete for this source checkpoint.
- Freeze/session divergence diagnosis: ongoing; previous estimate 90% referred to diagnosis progress, not a confirmed fix.
- Overall widescreen goal: unverified; do not increase percentage until side-tile accuracy, object rendering, and a genuine scene transition are validated.
