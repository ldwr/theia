cmake_minimum_required(VERSION 4.0)

project(Theia
    VERSION 0.1.0
    DESCRIPTION "A simple, elegant, yet complete chess program"
    HOMEPAGE_URL "https://github.com/ldwr/theia"
    LANGUAGES C CXX)

if(NOT WIN32)
    message(FATAL_ERROR "Theia currently targets Windows only.")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF) # Headers only; skip the module dependency scan.

# Everything runnable lands in build/<preset>/bin, next to the assets and engine it needs.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")
include(CompilerOptions)
include(Dependencies)

enable_testing()

add_subdirectory(src)
add_subdirectory(tests)
add_subdirectory(bench)
add_subdirectory(tools)

# The engine (built by tools/build_stockfish.ps1) belongs next to the executables. Checked on every
# build, so it arrives as soon as it has been built, without reconfiguring.
add_custom_target(engine_copy ALL
    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${PROJECT_SOURCE_DIR}/engines/stockfish.exe"
            "-DDESTINATION=${CMAKE_RUNTIME_OUTPUT_DIRECTORY}" -P "${PROJECT_SOURCE_DIR}/cmake/CopyIfPresent.cmake"
    VERBATIM)

add_custom_target(assets_copy ALL
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
            "${PROJECT_SOURCE_DIR}/assets" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/assets"
    VERBATIM)
