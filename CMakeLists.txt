cmake_minimum_required(VERSION 3.25)
project(SonicPocket LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
enable_testing()

# --- NGPC machine: TLCS-900/H interpreter, K2GE video, T6W28 sound, Z80 core, HLE BIOS ---
if(MSVC)
  # Link the C/C++ runtime statically, so the program starts without the VC++ Redistributable.
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

add_library(tlcs900 STATIC src/cpu/tlcs900/tlcs900.cpp)
target_include_directories(tlcs900 PUBLIC src)
add_library(z80core STATIC third_party/z80/z80.c)
target_include_directories(z80core PUBLIC third_party/z80)
# Renderer, widescreen, interpolation, drop dash and option rows: from Sonic Pocket Redux (r112).
add_library(ngpc STATIC
  src/ngpc/ngpc_cpu.cpp src/ngpc/k2ge.cpp src/ngpc/machine.cpp src/ngpc/t6w28.cpp
  src/ngpc/k2ge_render.cpp src/ngpc/k2ge_interp.cpp src/ngpc/level_map.cpp src/ngpc/sprite_trace.cpp
  src/ngpc/wide_levels.cpp src/ngpc/wide_sprites.cpp src/ngpc/drop_dash.cpp src/ngpc/hook_call.cpp
  src/ngpc/option_screen.cpp
  src/common/png.cpp src/common/cartridge.cpp)
target_include_directories(ngpc PUBLIC src)
target_link_libraries(ngpc PUBLIC tlcs900 z80core)

# --- Port layer: Super Sonic hooks and the shared per-frame host (frontend + headless) ---
add_library(port STATIC src/port/hooks.cpp src/port/super_state.cpp src/port/super_sprites.cpp src/port/game_host.cpp)
target_include_directories(port PUBLIC src src/apps)
target_link_libraries(port PUBLIC ngpc)

# --- Frontend (SDL3: an installed package, or fetched with -DSPA_FETCH_SDL=ON) ---
option(SPA_FETCH_SDL "Download and build SDL3 if it is not installed" OFF)
find_package(SDL3 CONFIG QUIET)
if(NOT SDL3_FOUND AND SPA_FETCH_SDL)
  include(FetchContent)
  set(SDL_SHARED ON CACHE BOOL "" FORCE)
  set(SDL_STATIC OFF CACHE BOOL "" FORCE)
  set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
  set(SDL_TESTS OFF CACHE BOOL "" FORCE)
  set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(SDL3 GIT_REPOSITORY https://github.com/libsdl-org/SDL.git GIT_TAG release-3.4.8 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(SDL3)
  set(SDL3_FOUND TRUE)
endif()
if(SDL3_FOUND)
  set(SPA_FRONTEND_SOURCES src/apps/sonic_pocket.cpp)
  if(WIN32)
    enable_language(RC)
    list(APPEND SPA_FRONTEND_SOURCES assets/icon/sonic-pocket.rc)
  endif()
  add_executable(sonic-pocket ${SPA_FRONTEND_SOURCES})
  target_link_libraries(sonic-pocket PRIVATE port SDL3::SDL3)
  if(WIN32)
    # A GUI program: no console window opens behind the game. main() stays the entry point.
    set_target_properties(sonic-pocket PROPERTIES WIN32_EXECUTABLE ON)
    if(MSVC)
      target_link_options(sonic-pocket PRIVATE /ENTRY:mainCRTStartup)
    endif()
  endif()
  if(WIN32)
    add_custom_command(TARGET sonic-pocket POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:SDL3::SDL3> $<TARGET_FILE_DIR:sonic-pocket>
      COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/NOTICE.txt $<TARGET_FILE_DIR:sonic-pocket>)
  endif()
endif()

# --- Headless runner (same hooks as the frontend): screenshots, level forcing, Super tests ---
add_executable(spa-headless src/apps/headless.cpp)
target_link_libraries(spa-headless PRIVATE port)

# --- Tests ---
set(SPA_ROM "" CACHE FILEPATH "Cartridge image (only needed by the ROM-driven tests)")
foreach(t k2ge_palette_override super_sprites super_sonic_session native_world)
  add_executable(test-${t} tests/test_${t}.cpp)
  target_link_libraries(test-${t} PRIVATE port)
endforeach()
add_test(NAME k2ge_palette_override COMMAND test-k2ge_palette_override)
add_test(NAME super_sonic_session COMMAND test-super_sonic_session)
# Redux's checks that need no cartridge.
add_executable(cartridge-test tests/cartridge_test.cpp)
target_link_libraries(cartridge-test PRIVATE ngpc)
add_test(NAME cartridge COMMAND cartridge-test)
add_executable(wide-view-test tests/wide_view_test.cpp)
target_link_libraries(wide-view-test PRIVATE ngpc)
add_test(NAME wide_view COMMAND wide-view-test)
# r112: the merged host (Super Sonic + widescreen + interpolation + drop dash) on the real cartridge.
add_executable(test-game_host tests/test_game_host.cpp)
target_link_libraries(test-game_host PRIVATE port)
add_test(NAME native_world COMMAND test-native_world)
if(SPA_ROM)
  add_test(NAME super_sprites COMMAND test-super_sprites ${SPA_ROM})
  add_test(NAME game_host COMMAND test-game_host ${SPA_ROM})
endif()

# Native level-data parser (data-only; does not use emulated VRAM semantics).
add_executable(test-native_level_data tests/test_native_level_data.cpp)
target_include_directories(test-native_level_data PRIVATE src)
add_test(NAME native_level_data COMMAND test-native_level_data)
add_executable(render-native-view tools/render_native_view.cpp)
target_include_directories(render-native-view PRIVATE src)
add_executable(test-native_level_renderer tests/test_native_level_renderer.cpp)
target_include_directories(test-native_level_renderer PRIVATE src)
add_test(NAME native_level_renderer COMMAND test-native_level_renderer)
add_executable(test-native_palette tests/test_native_palette.cpp)
target_include_directories(test-native_palette PRIVATE src)
add_test(NAME native_palette COMMAND test-native_palette)
# The collision tables are extracted from the game's own data, so they are not in the repository.
# Generate src/apps/native_collision_profiles.generated.h from your own disassembly to build this test.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/apps/native_collision_profiles.generated.h")
  add_executable(test-native_collision tests/test_native_collision.cpp)
  target_include_directories(test-native_collision PRIVATE src)
  add_test(NAME native_collision COMMAND test-native_collision)
endif()
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../disasm/SonicPocketAdventure_disasm+tools/disassembly/level/1-1_BlkPlane1.bin")
  add_test(NAME native_level_data_real
    COMMAND test-native_level_data "${CMAKE_CURRENT_SOURCE_DIR}/../disasm/SonicPocketAdventure_disasm+tools/disassembly")
  add_test(NAME native_level_renderer_real
    COMMAND test-native_level_renderer "${CMAKE_CURRENT_SOURCE_DIR}/../disasm/SonicPocketAdventure_disasm+tools/disassembly")
  add_test(NAME native_palette_real
    COMMAND test-native_palette "${CMAKE_CURRENT_SOURCE_DIR}/../disasm/SonicPocketAdventure_disasm+tools/disassembly")
endif()

# Optional disassembly-backed collision-table extraction regression.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
  add_test(NAME player_trace_analyzer
    COMMAND ${Python3_EXECUTABLE} -m unittest tests/test_analyze_player_trace.py)
  add_test(NAME collision_trace_analyzer
    COMMAND ${Python3_EXECUTABLE} -m unittest tests/test_analyze_collision_trace.py)
  add_test(NAME scene_transition_analyzer
    COMMAND ${Python3_EXECUTABLE} -m unittest tests/test_analyze_scene_transition.py)
  add_test(NAME gameplay_frame_guard
    COMMAND ${Python3_EXECUTABLE} -m unittest tests/test_check_gameplay_frames.py)
  add_test(NAME blank_scene_analyzer
    COMMAND ${Python3_EXECUTABLE} -m unittest tests/test_analyze_blank_scene.py)
  add_test(NAME widescreen_ab_comparison
    COMMAND ${Python3_EXECUTABLE} -m unittest tests/test_compare_widescreen_runs.py)
  add_test(NAME check_rom_free
    COMMAND ${Python3_EXECUTABLE} -m unittest tests/test_check_rom_free.py)
  add_test(NAME rominfo
    COMMAND ${Python3_EXECUTABLE} -m unittest tests/test_rominfo.py)
  set_tests_properties(player_trace_analyzer collision_trace_analyzer scene_transition_analyzer gameplay_frame_guard blank_scene_analyzer widescreen_ab_comparison check_rom_free rominfo PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endif()
set(SPA_DISASSEMBLY_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../disasm/SonicPocketAdventure_disasm+tools/disassembly")
if(Python3_Interpreter_FOUND AND EXISTS "${SPA_DISASSEMBLY_ROOT}/spa.asm"
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tools/extract_collision_profiles.py")
  add_test(NAME collision_profile_extraction
    COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_extract_collision_profiles.py"
      "${CMAKE_CURRENT_SOURCE_DIR}/tools/extract_collision_profiles.py" "${SPA_DISASSEMBLY_ROOT}/spa.asm")
endif()
