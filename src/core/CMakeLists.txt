add_library(theia_core STATIC
    attacks.cpp
    game.cpp
    movegen.cpp
    notation.cpp
    perft.cpp
    pgn.cpp
    position.cpp
    see.cpp)
add_library(theia::core ALIAS theia_core)

target_include_directories(theia_core PUBLIC "${PROJECT_SOURCE_DIR}/src")
theia_target_defaults(theia_core)
