add_executable(theia_core_tests
    core/fen_test.cpp
    core/game_test.cpp
    core/movegen_test.cpp
    core/notation_test.cpp
    core/perft_test.cpp
    core/pgn_test.cpp
    core/see_test.cpp)
target_link_libraries(theia_core_tests PRIVATE theia::core doctest::doctest_with_main)
theia_target_defaults(theia_core_tests)
add_test(NAME core COMMAND theia_core_tests)
