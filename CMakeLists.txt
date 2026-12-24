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

# Logic that needs neither the game nor UEVR.
add_library(core STATIC
  plugin/src/config.cpp
  plugin/src/math.cpp)
target_include_directories(core PUBLIC plugin/src)

add_library(coc2018vr SHARED plugin/src/plugin.cpp)
target_include_directories(coc2018vr SYSTEM PRIVATE plugin/third_party/uevr)
target_compile_definitions(coc2018vr PRIVATE COC2018VR_VERSION="${PROJECT_VERSION}")
target_link_libraries(coc2018vr PRIVATE core)
# Without PDBALTPATH the DLL carries the full path of the build folder,
# which includes the name of the Windows user.
target_link_options(coc2018vr PRIVATE /INCREMENTAL:NO /PDBALTPATH:%_PDB%)

enable_testing()

add_executable(math_test plugin/tests/math_test.cpp)
target_link_libraries(math_test PRIVATE core)
add_test(NAME math COMMAND math_test)

add_executable(config_test plugin/tests/config_test.cpp)
target_link_libraries(config_test PRIVATE core)
add_test(NAME config COMMAND config_test)

# Loads the real DLL the way UEVR does, with a fake UEVR.
add_executable(plugin_test plugin/tests/plugin_test.cpp)
target_include_directories(plugin_test SYSTEM PRIVATE plugin/third_party/uevr)
add_test(NAME plugin COMMAND plugin_test $<TARGET_FILE:coc2018vr> ${PROJECT_VERSION})
