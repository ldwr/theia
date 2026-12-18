add_executable(perft_bench perft_bench.cpp)
target_link_libraries(perft_bench PRIVATE theia::core)
theia_target_defaults(perft_bench)
