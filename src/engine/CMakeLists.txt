add_library(theia_engine STATIC
    process.cpp
    strength.cpp
    uci_engine.cpp
    uci_parse.cpp)
add_library(theia::engine ALIAS theia_engine)

target_include_directories(theia_engine PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(theia_engine PUBLIC theia::core)
theia_target_defaults(theia_engine)
