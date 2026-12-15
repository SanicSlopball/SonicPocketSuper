# Native-world foundation — 2026-10-17

## Scope

This change adds renderer-independent world-coordinate primitives in `src/apps/native_world.h`. It is deliberately not connected to the interpreter's live RAM or the existing K2GE renderer; doing so prematurely would risk changing the known-good Build204 gameplay. It is a small, testable foundation for a separate native gameplay implementation.

## Implemented

- 16.16 fixed-point conversion with correct floor behavior for negative coordinates.
- World and viewport dimensions are independent, so a 160px viewport and 270px (16:9 at 152px height) viewport derive different camera limits from the same level dimensions.
- Camera follow and clamping derive from world dimensions and the requested viewport; small levels clamp safely to origin.
- World-space object bounds and intersection tests.
- Separate `visible()` and `in_activation_window()` policies. Objects may be activated before they are visually on-screen; visibility no longer determines object lifetime.
- Unit test covers negative fixed-point rounding, camera edges, tiny levels, 4:3 vs wide object visibility, activation lead distance, and right/bottom exclusive boundaries.

## Verification

Command:

```sh
cmake -S . -B build-native-audit -DCMAKE_BUILD_TYPE=Release -DSPA_ROM="/path/to/cartridge.ngc"
cmake --build build-native-audit --parallel 2
ctest --test-dir build-native-audit --output-on-failure
```

Result in this session: 5/5 tests passed, including ROM-driven Super Sonic sprite test. A 7,600-frame headless interpreter smoke run completed with Super session active at the end. The `hang frames: 30` line is the intentional transformation hold (`session.transforming()`), not evidence of an emulator freeze. A captured frame at 7,200 shows the test route in a live level, but the route does not prove a level exit, transition correctness, or native gameplay.

## Limits / next implementation step

- These primitives are not yet wired into the SDL frontend, object loader, or K2GE.
- Existing `port/hooks.cpp` widescreen behavior still patches original game routines and is not promoted as a fixed native widescreen implementation.
- The executable still uses the TLCS-900/H interpreter and emulated NGPC hardware; this does not satisfy the requested no-emulation runtime.
- SDL3 was not found in the Linux audit build, so no GUI executable was produced or tested here.
- Next step: write an extractor/validator for the disassembly's level headers and plane block/tile resources, then build a native data-only level renderer that can be compared against the existing runtime screenshots before adding physics.
