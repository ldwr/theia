# Build settings.
#
# Project-wide settings (architecture, static linking, library assertions) apply to all code,
# third-party included. Warnings and clang-tidy apply only to Theia's own targets, through
# theia_target_defaults().

set(THEIA_ARCH "native" CACHE STRING
    "Value for -march: native for local builds, x86-64-v3 for distribution builds")
option(THEIA_CLANG_TIDY "Run clang-tidy on Theia's own sources while compiling" OFF)

add_compile_options("-march=${THEIA_ARCH}")

# GCC on Windows assumes stack slots are aligned for AVX/AVX-512 moves but only aligns the stack
# to 16 bytes (GCC bug 54412), so aligned vector moves to the stack can fault. Encoding them as
# unaligned moves avoids that and costs nothing on modern CPUs when the data is aligned anyway.
# With LTO the code is assembled at link time, so the linker needs the flag too.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    add_compile_options(-Wa,-muse-unaligned-vector-move)
    add_link_options(-Wa,-muse-unaligned-vector-move)
endif()

add_compile_definitions($<$<CONFIG:Debug>:_GLIBCXX_ASSERTIONS>)

# A self-contained exe: no MinGW runtime DLLs next to it.
add_link_options(-static)

# Clang links GCC's static libstdc++ here. Its driver does not add winpthreads after it the way
# GCC's does, and GNU ld rejects a string helper that both Clang and libstdc++ emit; lld accepts it.
if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    add_link_options(-fuse-ld=lld -pthread)
endif()

if(THEIA_CLANG_TIDY)
    find_program(THEIA_CLANG_TIDY_EXE NAMES clang-tidy REQUIRED)
endif()

add_library(theia_defaults INTERFACE)
target_compile_options(theia_defaults INTERFACE
    -Wall -Wextra -Wpedantic
    -Wshadow -Wconversion -Wsign-conversion
    -Werror)
# Windows 10 is the oldest supported version; MinGW's headers otherwise default to Windows 7's API.
target_compile_definitions(theia_defaults INTERFACE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00)

# Debug builds stop at undefined behaviour. The toolchain ships no sanitizer runtimes (so no ASan),
# but UBSan's trap mode needs none: UB raises an illegal instruction (0xC000001D) at the fault.
target_compile_options(theia_defaults INTERFACE
    "$<$<CONFIG:Debug>:-fsanitize=undefined;-fsanitize-trap=undefined>")

# Applies Theia's warnings, definitions and (optionally) clang-tidy to one of its own targets.
function(theia_target_defaults target)
    target_link_libraries(${target} PRIVATE theia_defaults)
    if(THEIA_CLANG_TIDY)
        set_target_properties(${target} PROPERTIES CXX_CLANG_TIDY "${THEIA_CLANG_TIDY_EXE}")
    endif()
endfunction()
