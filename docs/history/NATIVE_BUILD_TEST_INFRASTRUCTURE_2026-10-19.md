
## r63 gameplay-frame guard

Added `tools/check_gameplay_frames.py` and unit tests to flag captured PNGs that
are nearly a single color (including fully black frames). This is deliberately
only a smoke-test guardrail: it detects a known blank-output symptom but does
not claim that a visually nonblank frame is the correct scene or that a level
transition succeeded. Run it against a headless capture directory with:

```sh
python tools/check_gameplay_frames.py /path/to/capture
```

On the current 4,700-frame transition-route reproduction, frames 4629–4632 are
nonblank blue-dominant frames, while frames 4633–4637 are entirely black. The
route therefore fails the new guard. This is an observed failure, not a passing
transition test. It remains necessary to find a route that reaches a known exit
and to validate tile continuity independently.

## r67 follow-up: near-solid frame comparison

The normal-vs-widescreen capture comparator now flags near-solid frames using a
quantized dominant-color ratio (99.5% by default), not only exact all-black
frames. It reports the dominant-color ratio per matching frame, so slight fade
or clear-color variants are easier to distinguish. This remains a heuristic:
a legitimate full-screen fade or intentionally uniform scene can be flagged and
must be reviewed alongside state telemetry. No gameplay or renderer behavior was
changed in this diagnostic-only pass.

## r68 follow-up: clean native build and improved near-solid diagnostics

- Configured a fresh Linux Release build in `build-r68` with Ninja and completed all 36 compile/link steps, including `spa-headless`, the native renderer helper, and native collision/world/palette/renderer test executables.
- `ctest --test-dir build-r68 --output-on-failure`: **13/13 passed**.
- Focused Python diagnostic suite: **16/16 passed** (scene-transition, player trace, blank-frame guard, A/B comparator).
- Corrected the A/B comparator so it reports near-solid frames whenever either image's dominant quantized color reaches 99.5%, not only when a frame is exactly black. Added coverage for a non-black near-solid frame; exact all-black classification remains separate so the heuristic does not silently turn a fade/background into a confirmed failure.
- This is build/test infrastructure progress only. No ROM-driven run was performed in this step, so it does not resolve the known blank frames or prove a genuine stage transition, side-tile correctness, freeze resolution, or object spawn distance. The ROM is not included in this source package.
