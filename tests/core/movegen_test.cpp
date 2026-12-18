#include "core/movegen.hpp"
#include "core/notation.hpp"
#include "core/position.hpp"
#include "helpers.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

using namespace theia::core;
using namespace theia::core::test;

namespace {

/// The legal moves in UCI form, sorted, for easy comparison.
std::vector<std::string> movesIn(std::string_view fen, Validation validation = Validation::Strict) {
    std::vector<std::string> moves;
    for (const Move move : legalMoves(fromFen(fen, validation))) {
        moves.push_back(toUci(move));
    }
    std::ranges::sort(moves);
    return moves;
}

} // namespace

TEST_CASE("the starting position has 20 moves") {
    CHECK(movesIn(kStartFen).size() == 20);
}

TEST_CASE("positions without kings, for lessons") {
    CHECK(movesIn("8/8/8/8/3R4/8/8/8 w - - 0 1", Validation::Relaxed).size() == 14);
    CHECK(movesIn("8/8/8/8/3K4/8/8/8 w - - 0 1", Validation::Relaxed).size() == 8);
    // Black has no king, but its rook still attacks a2 and b2.
    CHECK(movesIn("8/8/8/8/8/8/3r4/K7 w - - 0 1", Validation::Relaxed) ==
          std::vector<std::string>{"a1b1"});
}

TEST_CASE("double check allows only king moves") {
    // Knight on f6 and rook on e1 both check the king on e8.
    CHECK(movesIn("4k3/8/5N2/8/8/8/8/K3R3 b - - 0 1") ==
          std::vector<std::string>{"e8d8", "e8f7", "e8f8"});
}

TEST_CASE("a pinned piece moves only along its pin") {
    // The bishop on d2 is pinned by the bishop on a5 and may only move along a5-e1.
    CHECK(movesIn("4k3/8/8/b7/8/8/3B4/4K3 w - - 0 1") ==
          std::vector<std::string>{"d2a5", "d2b4", "d2c3", "e1d1", "e1e2", "e1f1", "e1f2"});
}

TEST_CASE("castling") {
    CHECK(std::ranges::contains(movesIn("4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1"), "e1g1"));
    CHECK(std::ranges::contains(movesIn("4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1"), "e1c1"));
    // The king may not cross the attacked f1, but the rook may cross the attacked b1.
    const auto moves = movesIn("4kr2/8/8/8/8/8/1r6/R3K2R w KQ - 0 1");
    CHECK_FALSE(std::ranges::contains(moves, "e1g1"));
    CHECK(std::ranges::contains(moves, "e1c1"));
    // Neither is allowed out of check.
    const auto inCheck = movesIn("4r1k1/8/8/8/8/8/8/R3K2R w KQ - 0 1");
    CHECK_FALSE(std::ranges::contains(inCheck, "e1g1"));
    CHECK_FALSE(std::ranges::contains(inCheck, "e1c1"));
}
