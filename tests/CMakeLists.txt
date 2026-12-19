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

# A scripted stand-in for Stockfish, so the engine client is tested without it.
add_executable(fake_uci_engine engine/fake_uci_engine.cpp)
target_link_libraries(fake_uci_engine PRIVATE theia::core)
theia_target_defaults(fake_uci_engine)

add_executable(theia_engine_tests
    engine/stockfish_test.cpp
    engine/uci_engine_test.cpp
    engine/uci_parse_test.cpp)
target_link_libraries(theia_engine_tests PRIVATE theia::engine doctest::doctest_with_main)
target_compile_definitions(theia_engine_tests PRIVATE
    THEIA_FAKE_ENGINE="$<TARGET_FILE:fake_uci_engine>"
    THEIA_STOCKFISH="${PROJECT_SOURCE_DIR}/engines/stockfish.exe")
add_dependencies(theia_engine_tests fake_uci_engine)
theia_target_defaults(theia_engine_tests)

add_test(NAME engine COMMAND theia_engine_tests --test-suite-exclude=integration)
# Needs engines/stockfish.exe; skipped without it. Run on its own with: ctest -L integration
add_test(NAME engine_integration COMMAND theia_engine_tests --test-suite=integration)
set_tests_properties(engine_integration PROPERTIES LABELS integration)
