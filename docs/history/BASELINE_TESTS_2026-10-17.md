# Build 204 baseline test record — 2026-10-17

Environment: Linux x86_64, GCC 14.2, CMake Release build. This is a source-level compile/test check, not a Windows `.exe` or real-gameplay verification.

Commands:

```sh
cmake -S . -B build-native-audit -DCMAKE_BUILD_TYPE=Release
cmake --build build-native-audit -j2
ctest --test-dir build-native-audit --output-on-failure
```

Result: all targets available without SDL3 compiled, and all three registered ROM-independent tests passed:

- `k2ge_palette_override`
- `super_sonic_session`
- `widescreen_geometry`

The ROM-driven `super_sprites` test is only registered when `SPA_ROM` is provided. No cartridge image was included in the supplied build archive, so that test and in-game behavior were not verified.

The SDL3 frontend target was not built in this environment because SDL3's CMake package was not found. The Windows build script downloads SDL3 and uses Visual Studio 2022, but a Windows build was not run here.
