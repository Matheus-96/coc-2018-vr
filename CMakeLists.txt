cmake_minimum_required(VERSION 3.28)
project(coc2018vr VERSION 0.1.0 LANGUAGES CXX)

if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "The plugin needs MSVC for x64. Build with scripts/build.ps1.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
# Static runtime, so players do not need the Visual C++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_compile_options(/W4 /WX /permissive- /utf-8 /EHsc)
add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)

# Ninja learns which headers each file uses from the text cl prints before them,
# which is translated. CMake reads the accents of the Portuguese one wrongly,
# and then editing a header rebuilds nothing. So read it again, in the code page
# set by scripts/build.ps1.
file(WRITE "${CMAKE_BINARY_DIR}/show_includes.cpp" "#include \"show_includes.hpp\"\n")
file(WRITE "${CMAKE_BINARY_DIR}/show_includes.hpp" "")
execute_process(
  COMMAND "${CMAKE_CXX_COMPILER}" /nologo /utf-8 /showIncludes /Zs show_includes.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
  OUTPUT_VARIABLE show_includes ERROR_VARIABLE show_includes ENCODING UTF-8)
if(NOT show_includes MATCHES "\n([^\n]*: +)[^\n]*show_includes\\.hpp")
  message(FATAL_ERROR "Unexpected output of cl /showIncludes: ${show_includes}")
endif()
set(CMAKE_CL_SHOWINCLUDES_PREFIX "${CMAKE_MATCH_1}")

# The shaders of the vignette, as headers with their bytes.
find_program(FXC fxc REQUIRED)
foreach(shader IN ITEMS "cover vs_4_0" "darken ps_4_0")
  separate_arguments(shader)
  list(GET shader 0 entry)
  list(GET shader 1 model)
  add_custom_command(
    OUTPUT "${CMAKE_BINARY_DIR}/shaders/vignette_${entry}.h"
    COMMAND "${CMAKE_COMMAND}" -E make_directory shaders
    COMMAND "${FXC}" /nologo /WX /T ${model} /E ${entry} /Fh shaders/vignette_${entry}.h "${CMAKE_SOURCE_DIR}/plugin/src/vignette.hlsl"
    DEPENDS plugin/src/vignette.hlsl VERBATIM)
endforeach()

# Logic that needs neither the game nor UEVR.
add_library(core STATIC
  plugin/src/aim.cpp
  plugin/src/arms.cpp
  plugin/src/belongings.cpp
  plugin/src/body.cpp
  plugin/src/caption.cpp
  plugin/src/config.cpp
  plugin/src/crouch.cpp
  plugin/src/engine_memory.cpp
  plugin/src/fall.cpp
  plugin/src/gamepad.cpp
  plugin/src/hands.cpp
  plugin/src/inspect.cpp
  plugin/src/math.cpp
  plugin/src/menu_button.cpp
  plugin/src/overlay.cpp
  plugin/src/panel.cpp
  plugin/src/pointer.cpp
  plugin/src/reach.cpp
  plugin/src/requests.cpp
  plugin/src/screen.cpp
  plugin/src/steady.cpp
  plugin/src/turning.cpp
  plugin/src/vignette.cpp
  "${CMAKE_BINARY_DIR}/shaders/vignette_cover.h"
  "${CMAKE_BINARY_DIR}/shaders/vignette_darken.h")
target_include_directories(core PUBLIC plugin/src PRIVATE "${CMAKE_BINARY_DIR}/shaders")
target_link_libraries(core PUBLIC gdi32 user32)

add_library(coc2018vr SHARED plugin/src/carrying.cpp plugin/src/controls.cpp plugin/src/effects.cpp plugin/src/explorer.cpp plugin/src/game_screen.cpp plugin/src/inspecting.cpp plugin/src/mouse.cpp plugin/src/player.cpp plugin/src/player_hands.cpp plugin/src/plugin.cpp plugin/src/room.cpp plugin/src/shooting.cpp plugin/src/signs.cpp plugin/src/trace.cpp plugin/src/using.cpp plugin/src/writing.cpp)
target_include_directories(coc2018vr SYSTEM PRIVATE plugin/third_party/uevr simulator/third_party/openxr)
target_compile_definitions(coc2018vr PRIVATE COC2018VR_VERSION="${PROJECT_VERSION}")
target_link_libraries(coc2018vr PRIVATE core)
# Without PDBALTPATH the DLL carries the full path of the build folder,
# which includes the name of the Windows user.
target_link_options(coc2018vr PRIVATE /INCREMENTAL:NO /PDBALTPATH:%_PDB%)

# The simulated headset, an OpenXR runtime for the tests in the game. Not part
# of what players install. See docs/headset-simulado.md.
add_library(headset STATIC
  simulator/src/image.cpp
  simulator/src/recorder.cpp
  simulator/src/script.cpp)
target_include_directories(headset PUBLIC simulator/src)
target_include_directories(headset SYSTEM PUBLIC simulator/third_party/openxr)
target_link_libraries(headset PUBLIC core windowscodecs ole32)

add_library(coc2018vr_headset SHARED simulator/src/runtime.cpp)
target_link_libraries(coc2018vr_headset PRIVATE headset d3d11 dxgi)
target_link_options(coc2018vr_headset PRIVATE /INCREMENTAL:NO /PDBALTPATH:%_PDB%)
configure_file(simulator/coc2018vr_headset.json coc2018vr_headset.json COPYONLY)

# Opens the game for a test and closes it. Not part of what players install.
# See docs/testes-no-jogo.md.
add_library(runner STATIC
  runner/src/audio.cpp
  runner/src/backup.cpp
  runner/src/game.cpp
  runner/src/session.cpp)
target_include_directories(runner PUBLIC runner/src)
target_link_libraries(runner PUBLIC ole32 user32)

add_executable(coc2018vr_runner WIN32 runner/src/main.cpp)
target_link_libraries(coc2018vr_runner PRIVATE runner headset shell32)

enable_testing()

add_executable(math_test plugin/tests/math_test.cpp)
target_link_libraries(math_test PRIVATE core)
add_test(NAME math COMMAND math_test)

add_executable(arms_test plugin/tests/arms_test.cpp)
target_link_libraries(arms_test PRIVATE core)
add_test(NAME arms COMMAND arms_test)

add_executable(config_test plugin/tests/config_test.cpp)
target_link_libraries(config_test PRIVATE core)
add_test(NAME config COMMAND config_test)

add_executable(engine_memory_test plugin/tests/engine_memory_test.cpp)
target_link_libraries(engine_memory_test PRIVATE core)
add_test(NAME engine_memory COMMAND engine_memory_test)

add_executable(requests_test plugin/tests/requests_test.cpp)
target_link_libraries(requests_test PRIVATE core)
add_test(NAME requests COMMAND requests_test)

add_executable(steady_test plugin/tests/steady_test.cpp)
target_link_libraries(steady_test PRIVATE core)
add_test(NAME steady COMMAND steady_test)

add_executable(share_test plugin/tests/share_test.cpp)
target_link_libraries(share_test PRIVATE core)
add_test(NAME share COMMAND share_test)

add_executable(body_test plugin/tests/body_test.cpp)
target_link_libraries(body_test PRIVATE core)
add_test(NAME body COMMAND body_test)

add_executable(crouch_test plugin/tests/crouch_test.cpp)
target_link_libraries(crouch_test PRIVATE core)
add_test(NAME crouch COMMAND crouch_test)

add_executable(menu_button_test plugin/tests/menu_button_test.cpp)
target_link_libraries(menu_button_test PRIVATE core)
add_test(NAME menu_button COMMAND menu_button_test)

add_executable(screen_test plugin/tests/screen_test.cpp)
target_link_libraries(screen_test PRIVATE core)
add_test(NAME screen COMMAND screen_test)

add_executable(overlay_test plugin/tests/overlay_test.cpp)
target_link_libraries(overlay_test PRIVATE core)
add_test(NAME overlay COMMAND overlay_test)

add_executable(panel_test plugin/tests/panel_test.cpp)
target_link_libraries(panel_test PRIVATE core)
add_test(NAME panel COMMAND panel_test)

add_executable(gamepad_test plugin/tests/gamepad_test.cpp)
target_link_libraries(gamepad_test PRIVATE core)
add_test(NAME gamepad COMMAND gamepad_test)

add_executable(pointer_test plugin/tests/pointer_test.cpp)
target_link_libraries(pointer_test PRIVATE core)
add_test(NAME pointer COMMAND pointer_test)

add_executable(hands_test plugin/tests/hands_test.cpp)
target_link_libraries(hands_test PRIVATE core)
add_test(NAME hands COMMAND hands_test)

add_executable(inspect_test plugin/tests/inspect_test.cpp)
target_link_libraries(inspect_test PRIVATE core)
add_test(NAME inspect COMMAND inspect_test)

add_executable(reach_test plugin/tests/reach_test.cpp)
target_link_libraries(reach_test PRIVATE core)
add_test(NAME reach COMMAND reach_test)

add_executable(fall_test plugin/tests/fall_test.cpp)
target_link_libraries(fall_test PRIVATE core)
add_test(NAME fall COMMAND fall_test)

add_executable(belongings_test plugin/tests/belongings_test.cpp)
target_link_libraries(belongings_test PRIVATE core)
add_test(NAME belongings COMMAND belongings_test)
add_executable(aim_test plugin/tests/aim_test.cpp)
target_link_libraries(aim_test PRIVATE core)
add_test(NAME aim COMMAND aim_test)

add_executable(turning_test plugin/tests/turning_test.cpp)
target_link_libraries(turning_test PRIVATE core)
add_test(NAME turning COMMAND turning_test)

add_executable(vignette_test plugin/tests/vignette_test.cpp)
target_link_libraries(vignette_test PRIVATE core d3d11)
add_test(NAME vignette COMMAND vignette_test)

# Loads the real DLL the way UEVR does, with a fake UEVR.
add_executable(plugin_test plugin/tests/plugin_test.cpp)
target_include_directories(plugin_test SYSTEM PRIVATE plugin/third_party/uevr)
add_test(NAME plugin COMMAND plugin_test $<TARGET_FILE:coc2018vr> ${PROJECT_VERSION})
add_test(NAME plugin_explore COMMAND plugin_test $<TARGET_FILE:coc2018vr> ${PROJECT_VERSION} explore)

# Installs and removes the mod in folders made for the test.
add_test(NAME install COMMAND powershell -NoProfile -ExecutionPolicy Bypass
  -File ${CMAKE_SOURCE_DIR}/scripts/test-install.ps1 -Plugin $<TARGET_FILE:coc2018vr> -Out ${CMAKE_SOURCE_DIR}/out/install-test)

add_executable(script_test simulator/tests/script_test.cpp)
target_link_libraries(script_test PRIVATE headset)
add_test(NAME headset_script COMMAND script_test)

add_executable(image_test simulator/tests/image_test.cpp)
target_link_libraries(image_test PRIVATE headset)
add_test(NAME headset_image COMMAND image_test)

# Uses the simulated headset the way UEVR does, with a software D3D11 device.
add_executable(runtime_test simulator/tests/runtime_test.cpp)
target_link_libraries(runtime_test PRIVATE headset d3d11)
add_dependencies(runtime_test coc2018vr_headset)
add_test(NAME headset_runtime COMMAND runtime_test ${CMAKE_BINARY_DIR}/coc2018vr_headset.json ${CMAKE_SOURCE_DIR}/out/headset-test)

add_executable(backup_test runner/tests/backup_test.cpp)
target_link_libraries(backup_test PRIVATE runner)
add_test(NAME runner_backup COMMAND backup_test ${CMAKE_SOURCE_DIR}/out/backup-test)

# Runs the real runner with stand-ins for the game and for UEVR.
add_executable(fake_game WIN32 runner/tests/fake_game.cpp)
add_library(fake_uevr SHARED runner/tests/fake_uevr.cpp)
add_executable(runner_test runner/tests/runner_test.cpp)
target_link_libraries(runner_test PRIVATE runner)
add_dependencies(runner_test coc2018vr_runner fake_game fake_uevr)
add_test(NAME runner COMMAND runner_test $<TARGET_FILE:coc2018vr_runner> $<TARGET_FILE:fake_game> $<TARGET_FILE:fake_uevr> ${CMAKE_SOURCE_DIR}/out/runner-test)
