add_executable(perft_bench perft_bench.cpp)
target_link_libraries(perft_bench PRIVATE theia::core)
theia_target_defaults(perft_bench)

add_executable(ui_bench ui_bench.cpp)
target_include_directories(ui_bench PRIVATE "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(ui_bench PRIVATE theia::app)
target_compile_definitions(ui_bench PRIVATE THEIA_ASSETS="${PROJECT_SOURCE_DIR}/assets")
theia_target_defaults(ui_bench)
