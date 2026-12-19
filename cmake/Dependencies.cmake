# Third-party libraries, pinned to exact releases and verified by SHA-256.
#
# Every dependency is declared here; FetchContent_MakeAvailable (below) fetches the ones that are in
# use. They are built with warnings off and their headers are SYSTEM, so Theia's -Werror never fires
# on code we do not own. Licenses: see THIRD_PARTY.md.

include(FetchContent)

# GLFW 3.5.1 (zlib): window, input, GL context.
FetchContent_Declare(glfw
    URL      https://github.com/glfw/glfw/releases/download/3.5.1/glfw-3.5.1.zip
    URL_HASH SHA256=ea79bc5feffc254c87291980c2d0bce9acebb68c4983b79f961dcd2cb8a611a0
    DOWNLOAD_NO_PROGRESS TRUE
    SYSTEM EXCLUDE_FROM_ALL)

# Dear ImGui 1.93.1 (MIT): UI, with the GLFW and OpenGL 3 backends. It has no CMake build of its
# own; the imgui target is defined below.
FetchContent_Declare(imgui
    URL      https://github.com/ocornut/imgui/archive/refs/tags/v1.93.1.tar.gz
    URL_HASH SHA256=ab054563b427b32d3096a1bd975813d355aaabecfeb537f13cfda9d1dedfe2af
    DOWNLOAD_NO_PROGRESS TRUE
    SYSTEM EXCLUDE_FROM_ALL)

# nanosvg (zlib), master at 2026-07-09: rasterises the piece SVGs. It has no releases. Only its two
# headers are used (SOURCE_SUBDIR names no real folder, so its own CMake build is ignored); the
# nanosvg target is defined below.
FetchContent_Declare(nanosvg
    URL      https://github.com/memononen/nanosvg/archive/239e102ec2c691f2902e20ace2ed36ee4a35cfe6.tar.gz
    URL_HASH SHA256=2bc68bdb518d7800252042e5cad50a0ab321596f0cbf49ef2a752926329063d2
    DOWNLOAD_NO_PROGRESS TRUE
    SOURCE_SUBDIR headers-only SYSTEM EXCLUDE_FROM_ALL)

# toml++ 3.5.1 (MIT): lesson, settings and progress files.
FetchContent_Declare(tomlplusplus
    URL      https://github.com/marzer/tomlplusplus/archive/refs/tags/v3.5.1.tar.gz
    URL_HASH SHA256=4821c769370a6489b6a37814f16f3769eee0f2e733a5c129d5d99e2515a95c2b
    DOWNLOAD_NO_PROGRESS TRUE
    SYSTEM EXCLUDE_FROM_ALL)

# miniaudio 0.11.26 (public domain / MIT-0): sound. Its own CMake build is ignored in the same way.
FetchContent_Declare(miniaudio
    URL      https://github.com/mackron/miniaudio/archive/refs/tags/0.11.26.tar.gz
    URL_HASH SHA256=838ba55a21c9142adf7b76bdc4351e5cd8b7ae128f46b25ec25f94ae9969c600
    DOWNLOAD_NO_PROGRESS TRUE
    SOURCE_SUBDIR single-file SYSTEM EXCLUDE_FROM_ALL)

# doctest 2.5.3 (MIT): unit tests.
FetchContent_Declare(doctest
    URL      https://github.com/doctest/doctest/archive/refs/tags/v2.5.3.tar.gz
    URL_HASH SHA256=174ebc4e769928959614789c5b4e9c3d0a0f81a62bb608756b127bfebfb21331
    DOWNLOAD_NO_PROGRESS TRUE
    SYSTEM EXCLUDE_FROM_ALL)

set(GLFW_BUILD_DOCS OFF)
set(GLFW_BUILD_EXAMPLES OFF)
set(GLFW_BUILD_TESTS OFF)
set(GLFW_INSTALL OFF)
set(DOCTEST_NO_INSTALL ON)
set(DOCTEST_WITH_TESTS OFF)

FetchContent_MakeAvailable(glfw imgui nanosvg miniaudio doctest)

target_compile_options(glfw PRIVATE -w)
target_compile_options(doctest_with_main PRIVATE -w)

add_library(imgui STATIC
    "${imgui_SOURCE_DIR}/imgui.cpp"
    "${imgui_SOURCE_DIR}/imgui_draw.cpp"
    "${imgui_SOURCE_DIR}/imgui_tables.cpp"
    "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
    "${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp"
    "${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp")
target_include_directories(imgui SYSTEM PUBLIC "${imgui_SOURCE_DIR}" "${imgui_SOURCE_DIR}/backends")
target_compile_definitions(imgui PUBLIC
    IMGUI_DISABLE_OBSOLETE_FUNCTIONS
    IMGUI_DEFINE_MATH_OPERATORS)
target_compile_options(imgui PRIVATE -w)
target_link_libraries(imgui PUBLIC glfw)
set_target_properties(imgui PROPERTIES EXCLUDE_FROM_ALL TRUE)

file(CONFIGURE OUTPUT "${nanosvg_BINARY_DIR}/nanosvg.c" CONTENT [[
#include <math.h>
#include <stdio.h>
#include <string.h>
#define NANOSVG_IMPLEMENTATION
#include "nanosvg.h"
#define NANOSVGRAST_IMPLEMENTATION
#include "nanosvgrast.h"
]])
add_library(nanosvg STATIC EXCLUDE_FROM_ALL "${nanosvg_BINARY_DIR}/nanosvg.c")
target_include_directories(nanosvg SYSTEM PUBLIC "${nanosvg_SOURCE_DIR}/src")
target_compile_options(nanosvg PRIVATE -w)

# Only what short WAV files on Windows 10 need. The switches change the library's structs, so they
# are PUBLIC.
add_library(miniaudio STATIC EXCLUDE_FROM_ALL "${miniaudio_SOURCE_DIR}/miniaudio.c")
target_include_directories(miniaudio SYSTEM PUBLIC "${miniaudio_SOURCE_DIR}")
target_compile_definitions(miniaudio PUBLIC
    MA_ENABLE_ONLY_SPECIFIC_BACKENDS MA_ENABLE_WASAPI
    MA_NO_ENCODING MA_NO_GENERATION MA_NO_FLAC MA_NO_MP3)
target_compile_options(miniaudio PRIVATE -w)
