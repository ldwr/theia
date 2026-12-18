#include "core/notation.hpp"
#include "core/position.hpp"
#include "core/see.hpp"
#include "helpers.hpp"

#include <doctest/doctest.h>

#include <string_view>

using namespace theia::core;
using namespace theia::core::test;

namespace {

int exchange(std::string_view fen, std::string_view san) {
    const Position position = fromFen(fen);
    const auto move = parseSan(position, san);
    REQUIRE_MESSAGE(move.has_value(), san);
    return staticExchange(position, *move);
}

} // namespace

// The first two are the Chess Programming Wiki's SEE examples.
TEST_CASE("static exchange evaluation") {
    CHECK(exchange("1k1r4/1pp4p/p7/4p3/8/P5P1/1PP4P/2K1R3 w - - 0 1", "Rxe5") == 100);
    CHECK(exchange("1k1r3q/1ppn3p/p4b2/4p3/8/P2N2P1/1PP1R1BP/2K1Q3 w - - 0 1", "Nxe5") == -200);
    // A knight stepping onto a square a pawn guards is simply lost.
    CHECK(exchange("4k3/8/4p3/8/8/8/8/1N2K3 w - - 0 1", "Nc3") == 0);
    CHECK(exchange("4k3/8/4p3/8/8/2N5/8/4K3 w - - 0 1", "Nd5") == -300);
    // Queen takes a pawn defended by a pawn: loses the queen for a pawn.
    CHECK(exchange("4k3/8/2p5/3p4/8/8/8/3QK3 w - - 0 1", "Qxd5") == -800);
    // En passant wins a pawn.
    CHECK(exchange("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1", "exd6") == 100);
}
