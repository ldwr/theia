#include "core/movegen.hpp"
#include "core/notation.hpp"
#include "core/position.hpp"
#include "helpers.hpp"

#include <doctest/doctest.h>

#include <array>
#include <string>
#include <string_view>

using namespace theia::core;
using namespace theia::core::test;

namespace {

/// The SAN of the move given in UCI form.
std::string san(std::string_view fen, std::string_view uci) {
    const Position position = fromFen(fen);
    const auto move = parseUci(position, uci);
    REQUIRE_MESSAGE(move.has_value(), uci);
    return toSan(position, *move);
}

/// The UCI form of the move given in (lenient) SAN, or the error message.
std::string uciOf(std::string_view fen, std::string_view text) {
    const auto move = parseSan(fromFen(fen), text);
    return move ? toUci(*move) : move.error().message;
}

constexpr std::string_view kRooks = "4k3/8/8/8/8/8/8/R4RK1 w - - 0 1";
constexpr std::string_view kQueens = "4k3/8/8/8/8/Q7/8/Q1Q1K3 w - - 0 1";

} // namespace

TEST_CASE("SAN: pieces, pawns and captures") {
    CHECK(san(kStartFen, "e2e4") == "e4");
    CHECK(san(kStartFen, "g1f3") == "Nf3");
    CHECK(san("4k3/8/8/3p4/4P3/8/8/4K3 w - - 0 1", "e4d5") == "exd5");
}

TEST_CASE("SAN: disambiguation prefers file, then rank, then both") {
    CHECK(san(kRooks, "a1d1") == "Rad1");
    CHECK(san(kRooks, "f1d1") == "Rfd1");
    CHECK(san("4k3/8/8/R7/8/8/8/R3K3 w - - 0 1", "a1a3") == "R1a3");
    CHECK(san(kQueens, "a1b2") == "Qa1b2");
    CHECK(san(kQueens, "a3b2") == "Q3b2");
    CHECK(san(kQueens, "c1b2") == "Qcb2");
    // The e2 knight is pinned, so only the b1 knight can reach c3.
    CHECK(san("k3r3/8/8/8/8/8/4N3/1N2K3 w - - 0 1", "b1c3") == "Nc3");
}

TEST_CASE("SAN: castling, promotion, check and mate") {
    CHECK(san("4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1", "e1g1") == "O-O");
    CHECK(san("4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1", "e1c1") == "O-O-O");
    CHECK(san("7k/4P3/8/8/8/8/8/4K3 w - - 0 1", "e7e8q") == "e8=Q+");
    CHECK(san("7k/4P3/8/8/8/8/8/4K3 w - - 0 1", "e7e8n") == "e8=N");
    CHECK(san("rnbqkbnr/pppp1ppp/8/4p3/6P1/5P2/PPPPP2P/RNBQKBNR b KQkq - 0 2", "d8h4") == "Qh4#");
}

TEST_CASE("SAN reading is lenient") {
    CHECK(uciOf(kStartFen, "Nf3") == "g1f3");
    CHECK(uciOf(kStartFen, "Nf3+") == "g1f3");   // wrong check sign
    CHECK(uciOf(kStartFen, "e4!?") == "e2e4");   // annotation
    CHECK(uciOf(kStartFen, "Ng1-f3") == "g1f3"); // long algebraic
    CHECK(uciOf(kStartFen, "g1f3") == "g1f3");   // UCI
    CHECK(uciOf("4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1", "0-0") == "e1g1");
    CHECK(uciOf("4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1", "O-O-O") == "e1c1");
    CHECK(uciOf("7k/4P3/8/8/8/8/8/4K3 w - - 0 1", "e8Q") == "e7e8q");
    CHECK(uciOf("7k/4P3/8/8/8/8/8/4K3 w - - 0 1", "e8=r") == "e7e8r");
}

TEST_CASE("SAN reading explains failures") {
    CHECK(uciOf(kStartFen, "Nf4") == "'Nf4' is not a legal move.");
    CHECK(uciOf(kRooks, "Rd1") == "'Rd1' is ambiguous: more than one piece can make it.");
    CHECK(uciOf(kStartFen, "hello") == "'hello' is not a move.");
    CHECK(uciOf(kStartFen, "O-O") == "'O-O' is not legal here: castling is not allowed.");
}

TEST_CASE("every legal move survives SAN and UCI round trips") {
    constexpr std::array<std::string_view, 5> kFens = {
        kStartFen,
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
        "8/8/1k6/2b5/2pP4/8/5K2/8 b - d3 0 1",
        kQueens,
    };
    for (const std::string_view fen : kFens) {
        const Position position = fromFen(fen);
        for (const Move move : legalMoves(position)) {
            CAPTURE(toUci(move));
            CHECK(parseSan(position, toSan(position, move)) == move);
            CHECK(parseUci(position, toUci(move)) == move);
        }
    }
}

TEST_CASE("square names") {
    CHECK(squareName(Square::A1) == "a1");
    CHECK(squareName(Square::H8) == "h8");
    CHECK(parseSquare("e4") == Square::E4);
    CHECK_FALSE(parseSquare("i1"));
    CHECK_FALSE(parseSquare("e9"));
    CHECK_FALSE(parseSquare("e"));
}
