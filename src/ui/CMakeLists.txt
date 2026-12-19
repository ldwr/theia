find_package(OpenGL REQUIRED)

add_library(theia_ui STATIC
    audio.cpp
    board_view.cpp
    fonts.cpp
    piece_atlas.cpp
    slides.cpp
    texture.cpp
    theme.cpp
    widgets/material.cpp
    widgets/score_sheet.cpp
    window.cpp)
add_library(theia::ui ALIAS theia_ui)

target_include_directories(theia_ui PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(theia_ui
    PUBLIC theia::core imgui
    PRIVATE glfw miniaudio nanosvg OpenGL::GL)
theia_target_defaults(theia_ui)
