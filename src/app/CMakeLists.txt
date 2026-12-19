# Everything but main(), so that tests can use it.
add_library(theia_app STATIC
    file_dialog.cpp
    match.cpp
    opponent.cpp
    screens/play_layout.cpp
    screens/play_screen.cpp)
add_library(theia::app ALIAS theia_app)

target_include_directories(theia_app PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(theia_app
    PUBLIC theia::core theia::engine theia::ui
    PRIVATE comdlg32)
theia_target_defaults(theia_app)

add_executable(theia
    main.cpp)
target_link_libraries(theia PRIVATE theia::app)
theia_target_defaults(theia)

# Optimised builds are GUI-subsystem programs with no console window. Debug builds keep the
# console so diagnostics on stderr stay visible.
set_target_properties(theia PROPERTIES WIN32_EXECUTABLE $<NOT:$<CONFIG:Debug>>)
