#include "core/game.hpp"
#include "core/notation.hpp"
#include "core/position.hpp"
#include "helpers.hpp"

#include <doctest/doctest.h>

#include <string_view>

using namespace theia::core;
using namespace theia::core::test;

namespace {

constexpr GameOutcome kOngoing{};

} // namespace

TEST_CASE("checkmate") {
    Game game;
    play(game, {"f3", "e5", "g4", "Qh4#"});
    CHECK(game.outcome() == GameOutcome{GameResult::BlackWins, Termination::Checkmate});
    CHECK_FALSE(game.play(Move{Square::A2, Square::A3})); // the game is over
}

TEST_CASE("stalemate") {
    Game game{fromFen("k7/8/8/1Q6/8/8/8/K7 w - - 0 1")};
    play(game, {"Qb6"});
    CHECK(game.outcome() == GameOutcome{GameResult::Draw, Termination::Stalemate});
}

TEST_CASE("threefold repetition, claimed automatically") {
    Game game;
    play(game, {"Nf3", "Nf6", "Ng1", "Ng8", "Nf3", "Nf6", "Ng1"});
    CHECK(game.outcome() == kOngoing);
    play(game, {"Ng8"});
    CHECK(game.outcome() == GameOutcome{GameResult::Draw, Termination::ThreefoldRepetition});
}

TEST_CASE("without claims, only fivefold repetition ends the game") {
    Game game{Position::startingPosition(), DrawClaims::Never};
    for (int cycle = 0; cycle < 3; ++cycle) {
        play(game, {"Nf3", "Nf6", "Ng1", "Ng8"});
    }
    CHECK(game.outcome() == kOngoing); // the start position has occurred four times
    play(game, {"Nf3", "Nf6", "Ng1", "Ng8"});
    CHECK(game.outcome() == GameOutcome{GameResult::Draw, Termination::FivefoldRepetition});
}

TEST_CASE("fifty-move and seventy-five-move rules") {
    Game game{fromFen("4k3/8/8/8/8/8/8/R3K3 w - - 99 80")};
    play(game, {"Ra2"});
    CHECK(game.outcome() == GameOutcome{GameResult::Draw, Termination::FiftyMoveRule});

    Game unclaimed{fromFen("4k3/8/8/8/8/8/8/R3K3 w - - 149 80"), DrawClaims::Never};
    play(unclaimed, {"Ra2"});
    CHECK(unclaimed.outcome() == GameOutcome{GameResult::Draw, Termination::SeventyFiveMoveRule});
}

TEST_CASE("checkmate takes precedence over the fifty-move rule") {
    Game game{fromFen("7k/8/6K1/8/8/8/8/R7 w - - 99 80")};
    play(game, {"Ra8#"});
    CHECK(game.outcome() == GameOutcome{GameResult::WhiteWins, Termination::Checkmate});
}

TEST_CASE("insufficient material") {
    const auto drawn = [](std::string_view fen) { return Game{fromFen(fen)}.outcome().result; };
    CHECK(drawn("4k3/8/8/8/8/8/8/4K3 w - - 0 1") == GameResult::Draw);        // K v K
    CHECK(drawn("4k3/8/8/8/8/8/8/2B1K3 w - - 0 1") == GameResult::Draw);      // KB v K
    CHECK(drawn("4k3/8/8/8/8/8/8/1N2K3 w - - 0 1") == GameResult::Draw);      // KN v K
    CHECK(drawn("4kb2/8/8/8/8/8/8/2B1K3 w - - 0 1") == GameResult::Draw);     // bishops on dark
    CHECK(drawn("2b1k3/8/8/8/8/8/8/2B1K3 w - - 0 1") == GameResult::Ongoing); // light and dark
    CHECK(drawn("1n2k3/8/8/8/8/8/8/1N2K3 w - - 0 1") == GameResult::Ongoing); // KN v KN can mate
    CHECK(drawn("4k3/8/8/8/8/8/8/NN2K3 w - - 0 1") == GameResult::Ongoing);   // KNN v K
}

TEST_CASE("undo reopens the game") {
    Game game;
    play(game, {"f3", "e5", "g4", "Qh4#"});
    game.undo();
    CHECK(game.outcome() == kOngoing);
    CHECK(game.moves().size() == 3);
    CHECK(game.positions().size() == 4);
}

TEST_CASE("resignation, agreement and time") {
    Game resigned;
    resigned.resign(Color::White);
    CHECK(resigned.outcome() == GameOutcome{GameResult::BlackWins, Termination::Resignation});

    Game agreed;
    agreed.agreeDraw();
    CHECK(agreed.outcome() == GameOutcome{GameResult::Draw, Termination::DrawAgreement});

    Game flagged;
    flagged.flagFall(Color::Black);
    CHECK(flagged.outcome() == GameOutcome{GameResult::WhiteWins, Termination::Timeout});

    // White's flag falls, but Black's lone knight cannot mate a king and queen: a draw.
    Game cannotWin{fromFen("4k3/8/8/8/8/8/8/n2QK3 w - - 0 1")};
    cannotWin.flagFall(Color::White);
    CHECK(cannotWin.outcome() == GameOutcome{GameResult::Draw, Termination::Timeout});
}

TEST_CASE("outcomes in words") {
    Game game;
    CHECK(describe(game.outcome()).empty());
    play(game, {"f3", "e5", "g4", "Qh4#"});
    CHECK(describe(game.outcome()) == "Black wins by checkmate.");
    CHECK(describe({GameResult::WhiteWins, Termination::Timeout}) == "White wins on time.");
    CHECK(describe({GameResult::Draw, Termination::Stalemate}) == "Draw by stalemate.");
    CHECK(describe({GameResult::Draw, Termination::Unspecified}) == "Draw.");
}
