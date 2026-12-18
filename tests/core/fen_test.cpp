#include "core/movegen.hpp"
#include "core/position.hpp"
#include "helpers.hpp"

#include <doctest/doctest.h>

#include <array>
#include <string_view>

using namespace theia::core;
using namespace theia::core::test;

namespace {

/// Checks every position up to `depth` plies from `position` against a fresh copy read from its
/// own FEN: this catches any mistake in updating the board, the rights or the hash key.
void checkIncrementalUpdates(const Position& position, int depth) {
    REQUIRE(fromFen(position.fen()) == position);
    if (depth == 0) {
        return;
    }
    for (const Move move : legalMoves(position)) {
        checkIncrementalUpdates(position.after(move), depth - 1);
    }
}

} // namespace

TEST_CASE("FEN round trip") {
    constexpr std::array<std::string_view, 5> kFens = {
        kStartFen,
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
        "8/8/1k6/2b5/2pP4/8/5K2/8 b - d3 0 1",
        "4k3/8/8/8/8/8/8/4K3 b - - 99 140",
    };
    for (const std::string_view fen : kFens) {
        CHECK(fromFen(fen).fen() == fen);
    }
}

TEST_CASE("FEN: move counters are optional") {
    CHECK(fromFen("4k3/8/8/8/8/8/8/4K3 w - -").fen() == "4k3/8/8/8/8/8/8/4K3 w - - 0 1");
}

TEST_CASE("positions after moves match their FEN exactly") {
    checkIncrementalUpdates(Position::startingPosition(), 3);
    checkIncrementalUpdates(
        fromFen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1"), 2);
    checkIncrementalUpdates(
        fromFen("r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1"), 3);
    checkIncrementalUpdates(fromFen("8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1"), 4);
}

TEST_CASE("transpositions have equal keys") {
    const Position a = afterMoves(Position::startingPosition(), {"Nf3", "Nf6", "Nc3"});
    const Position b = afterMoves(Position::startingPosition(), {"Nc3", "Nf6", "Nf3"});
    CHECK(a.key() == b.key());
    CHECK(a.key() != Position::startingPosition().key());
}

TEST_CASE("en passant square is kept only when a capture is legal") {
    // No black pawn can capture on e3.
    CHECK(afterMoves(Position::startingPosition(), {"e4"}).enPassantSquare() == Square::None);
    CHECK(fromFen("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1").fen() ==
          "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1");
    // The e5 pawn can capture on d6.
    CHECK(afterMoves(Position::startingPosition(), {"e4", "a6", "e5", "d5"}).enPassantSquare() ==
          Square::D6);
    // The c5 pawn could, but it would expose its king to the rook on h5.
    CHECK(afterMoves(fromFen("3k4/3p4/8/K1P4r/8/8/8/8 b - - 0 1"), {"d5"}).enPassantSquare() ==
          Square::None);
}

TEST_CASE("relaxed validation allows positions without kings") {
    CHECK_FALSE(Position::fromFen("8/8/8/8/3R4/8/8/8 w - - 0 1").has_value());
    CHECK(fromFen("8/8/8/8/3R4/8/8/8 w - - 0 1", Validation::Relaxed).fen() ==
          "8/8/8/8/3R4/8/8/8 w - - 0 1");
}

TEST_CASE("invalid FENs are rejected with a reason") {
    constexpr std::array<std::string_view, 17> kInvalid = {
        "",
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq",        // 3 fields
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR x KQkq - 0 1",  // side to move
        "rnbqkbnr/pppppppp/9/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",  // 9 squares
        "rnbqkbnr/pppppppp/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",    // 7 ranks
        "rnbqkbnr/ppppXppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",  // unknown piece
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkqK - 0 1", // a right twice
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQ1BNR w kq - 0 1",    // no white king
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBKKBNR w kq - 0 1",    // two white kings
        "rnbqkbnP/pppppppp/8/8/8/8/PPPPPPP1/RNBQKBNR w KQq - 0 1",   // pawn on rank 8
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBN1 w KQkq - 0 1",  // K right, no rook
        "4k3/8/8/8/8/8/8/4K2R w Q - 0 1",                            // Q right, no rook
        "4k3/4R3/8/8/8/8/8/4K3 w - - 0 1",                           // side not to move in check
        "4k3/8/8/8/8/8/8/4K3 w - e6 0 1",                            // no double push
        "4k3/8/8/8/8/8/8/4K3 w - - -1 1",                            // negative clock
        "4k3/8/8/8/8/8/8/4K3 w - - 0 0",                             // move zero
        "QQQQkQQQ/QQQQQQQQ/8/8/8/8/8/4K3 w - - 0 1",                 // impossible material
    };
    for (const std::string_view fen : kInvalid) {
        CAPTURE(fen);
        const auto position = Position::fromFen(fen);
        REQUIRE_FALSE(position.has_value());
        CHECK(position.error().message.starts_with("Invalid FEN: "));
    }
}
