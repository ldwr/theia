#include "core/perft.hpp"
#include "core/position.hpp"
#include "helpers.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <string_view>

using namespace theia::core;
using namespace theia::core::test;

namespace {

struct PerftCase {
    std::string_view name;
    std::string_view fen;
    int depth;
    std::uint64_t sequences;
};

void checkAll(std::initializer_list<PerftCase> cases) {
    for (const PerftCase& test : cases) {
        CAPTURE(test.name);
        CAPTURE(test.fen);
        CHECK(perft(fromFen(test.fen), test.depth) == test.sequences);
    }
}

} // namespace

// Positions and counts from the Chess Programming Wiki's "Perft Results" page.
TEST_CASE("perft: standard positions") {
    checkAll({
        {"start", kStartFen, 5, 4'865'609},
        {"kiwipete", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 4,
         4'085'603},
        {"position 3", "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 6, 11'030'083},
        {"position 4", "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 5,
         15'833'292},
        {"position 4, mirrored", "r2q1rk1/pP1p2pp/Q4n2/bbp1p3/Np6/1B3NBn/pPPP1PPP/R3K2R b KQ - 0 1",
         5, 15'833'292},
        {"position 5", "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 4, 2'103'487},
        {"position 6", "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10",
         4, 3'894'594},
    });
}

// Edge cases, each built to catch one kind of generator bug.
TEST_CASE("perft: edge cases") {
    checkAll({
        {"illegal en passant (rank pin)", "3k4/3p4/8/K1P4r/8/8/8/8 b - - 0 1", 6, 1'134'888},
        {"illegal en passant (diagonal)", "8/8/4k3/8/2p5/8/B2P2K1/8 w - - 0 1", 6, 1'015'133},
        {"en passant gives check", "8/8/1k6/2b5/2pP4/8/5K2/8 b - d3 0 1", 6, 1'440'467},
        {"short castle gives check", "5k2/8/8/8/8/8/8/4K2R w K - 0 1", 6, 661'072},
        {"long castle gives check", "3k4/8/8/8/8/8/8/R3K3 w Q - 0 1", 6, 803'711},
        {"castling rights", "r3k2r/1b4bq/8/8/8/8/7B/R3K2R w KQkq - 0 1", 4, 1'274'206},
        {"castling prevented", "r3k2r/8/3Q4/8/8/5q2/8/R3K2R b KQkq - 0 1", 4, 1'720'476},
        {"promote out of check", "2K2r2/4P3/8/8/8/8/8/3k4 w - - 0 1", 6, 3'821'001},
        {"discovered check", "8/8/1P2K3/8/2n5/1q6/8/5k2 b - - 0 1", 5, 1'004'658},
        {"promote to give check", "4k3/1P6/8/8/8/8/K7/8 w - - 0 1", 6, 217'342},
        {"underpromote to give check", "8/P1k5/K7/8/8/8/8/8 w - - 0 1", 6, 92'683},
        {"self stalemate", "K1k5/8/P7/8/8/8/8/8 w - - 0 1", 6, 2'217},
        {"stalemate and checkmate", "8/k1P5/8/1K6/8/8/8/8 w - - 0 1", 7, 567'584},
        {"stalemate and checkmate 2", "8/8/2k5/5q2/5n2/8/5K2/8 b - - 0 1", 4, 23'527},
    });
}
