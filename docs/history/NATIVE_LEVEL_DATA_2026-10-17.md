# Native level-data extraction milestone — 2026-10-17

## Implemented in this checkpoint

- `src/apps/native_level_data.h`: strict native loader for raw block-plane files. The plane is decoded as row-major little-endian 16-bit block IDs. The loader rejects zero dimensions, size mismatches, failed reads, and out-of-range coordinate queries.
- `tests/test_native_level_data.cpp`: synthetic byte-order/bounds/size-mismatch tests, plus an optional real-data check for `1-1_BlkPlane1.bin` at 200 x 31 blocks.
- `tools/validate_level_headers.py`: reads `Levels.asm`, extracts 13 level header dimensions, associates the nearest included plane files, validates exact `width * height * 2` sizes, and checks structural divisibility for block-map records, tile patterns, and palette words.
- `docs/level_header_validation.json`: machine-readable validation output generated from the supplied disassembly.

## Confirmed resource structure

The disassembly README identifies `BlkPlane1/2` as level block planes and `BlkTileMap` as the map for 32x32-pixel blocks. File-size checks support the following layout:

- Block plane: one 16-bit ID per block cell, row-major; exact bytes = width-in-blocks x height-in-blocks x 2.
- Block tile map: each block record is 32 bytes (16 16-bit tile-map words for a 4x4 arrangement of 8x8 tiles). The size validator confirms every available block-map file is divisible by 32.
- TileData: 16 bytes per K2GE tile pattern; the size validator confirms every available tile-data file is divisible by 16.
- Palette resources: 16-bit words; available palette files have even byte lengths.

The per-word tile attributes (including all flip/palette semantics), collision encoding, object placement schema, and parallax rules still need exact decoding/verification before a native renderer can be considered accurate. The parser deliberately does not invent these meanings.

## Validation result

- 13 level headers parsed.
- 26 plane-file/header dimension checks passed.
- 36 block-map/tile-data/palette structural checks passed.
- 0 errors.
- CTest: 7/7 tests passed, including the ROM-driven Super sprite test and real 1-1 plane loader test.

## Still not a native game

This milestone only parses level block-plane data. It does not yet draw actual game tiles or implement physics, object behaviors, transitions, audio, or the native SDL frontend. The currently playable reference remains the TLCS-900/H + K2GE/T6W28 interpreter port. SDL3 is unavailable in this environment, so no GUI Windows executable was built here.

## Follow-up renderer layer

`src/apps/native_level_renderer.h` now samples decoded tile entries into an arbitrary viewport in world coordinates. It handles 2bpp pixel extraction, both tile flips, palette-bank slot assignment, and clipping at level edges. `tools/render_native_view.cpp` can produce an indexed PGM diagnostic for stage 1-1. This output is not RGB-color accurate and is not connected to gameplay yet; exact color output needs the game's plane palette assignment list resolved against the actual RGB444 palette data, including runtime palette changes.
