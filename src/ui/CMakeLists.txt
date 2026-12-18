find_package(OpenGL REQUIRED)

add_library(theia_ui STATIC
    window.cpp)
add_library(theia::ui ALIAS theia_ui)

target_include_directories(theia_ui PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(theia_ui
    PUBLIC imgui
    PRIVATE glfw OpenGL::GL)
theia_target_defaults(theia_ui)
