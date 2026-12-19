#include "app/match.hpp"
#include "core/notation.hpp"
#include "core/pgn.hpp"
#include "wait.hpp"

#include <doctest/doctest.h>

#include <string>
#include <string_view>

using namespace theia;
using core::Color;

namespace {

app::Match matchAgainst(const char* engine) {
    return app::Match{app::Opponent{engine, {}}};
}

const engine::Level& weakest() {
    return engine::levels().front();
}

bool play(app::Match& match, std::string_view san) {
    const auto move = core::parseSan(match.game().position(), san);
    return move && match.play(*move);
}

/// Lets frames pass until the opponent has moved.
void awaitReply(app::Match& match) {
    REQUIRE(test::waitUntil([&match] {
        match.update();
        return match.playerToMove() || match.game().isOver();
    }));
}

core::PgnGame fromPgn(std::string_view text) {
    auto game = core::readPgn(text);
    REQUIRE(game);
    return std::move(*game);
}

} // namespace

TEST_CASE("the opponent answers the user's moves") {
    app::Match match = matchAgainst(THEIA_FAKE_ENGINE);
    CHECK(match.playerToMove());
    CHECK(match.name(Color::White) == "You");
    CHECK(match.name(Color::Black) == "Stockfish (Club, 1400)");

    REQUIRE(play(match, "e4"));
    CHECK_FALSE(match.playerToMove());
    CHECK(match.opponent().thinking());
    CHECK_FALSE(play(match, "e5")); // Not the user's turn.
    awaitReply(match);
    CHECK(match.game().moves().size() == 2);
    CHECK_FALSE(match.opponent().thinking());
}

TEST_CASE("the opponent begins when the user plays Black") {
    app::Match match = matchAgainst(THEIA_FAKE_ENGINE);
    match.start(Color::Black, weakest());
    CHECK_FALSE(match.playerToMove());
    awaitReply(match);
    CHECK(match.game().moves().size() == 1);
    CHECK_FALSE(match.canTakeBack()); // The user has not moved yet.
}

TEST_CASE("taking back") {
    app::Match match = matchAgainst(THEIA_FAKE_ENGINE);
    CHECK_FALSE(match.canTakeBack());
    REQUIRE(play(match, "e4"));

    SUBCASE("while the opponent thinks") {
        match.takeBack();
        CHECK_FALSE(match.opponent().thinking());
        CHECK(match.game().moves().empty());
        // The cancelled search must not produce a move, not even while the next one runs.
        REQUIRE(play(match, "d4"));
        awaitReply(match);
        CHECK(match.game().moves().size() == 2);
    }
    SUBCASE("after the reply") {
        awaitReply(match);
        match.takeBack();
        CHECK(match.game().moves().empty());
        CHECK(match.playerToMove());
    }
    SUBCASE("after resigning") {
        awaitReply(match);
        match.resign();
        CHECK(match.game().outcome().termination == core::Termination::Resignation);
        match.takeBack();
        CHECK_FALSE(match.game().isOver());
        CHECK(match.playerToMove());
    }
}

TEST_CASE("resigning while the opponent thinks") {
    app::Match match = matchAgainst(THEIA_FAKE_ENGINE);
    REQUIRE(play(match, "e4"));
    match.resign();
    CHECK(match.game().outcome().result == core::GameResult::BlackWins);
    CHECK_FALSE(match.opponent().thinking());
    match.update();
    CHECK(match.game().moves().size() == 1);
}

TEST_CASE("an engine that is missing is a problem that can be retried") {
    app::Match match = matchAgainst("no such engine.exe");
    CHECK(match.opponent().problem().empty()); // Not needed yet.
    REQUIRE(play(match, "e4"));
    CHECK(match.opponent().problem().starts_with("Cannot start the engine: "));
    match.retry();
    CHECK_FALSE(match.opponent().problem().empty());
    match.takeBack();
    CHECK(match.opponent().problem().empty());
    CHECK(match.playerToMove());
}

TEST_CASE("an engine that keeps stopping is given up after a few restarts") {
    // A program that ends at once, whatever it is asked.
    app::Match match = matchAgainst(THEIA_BROKEN_ENGINE);
    REQUIRE(play(match, "e4"));
    REQUIRE(test::waitUntil([&match] {
        match.update();
        return !match.opponent().problem().empty();
    }));
    CHECK(match.opponent().problem().starts_with("The engine stopped unexpectedly"));
    CHECK_FALSE(match.opponent().thinking());
    CHECK(match.game().moves().size() == 1);
}

TEST_CASE("a saved game resumes with the user on their side") {
    app::Match match = matchAgainst(THEIA_FAKE_ENGINE);
    match.start(Color::Black, engine::levels().back());
    awaitReply(match);
    const std::string pgn = match.pgn();
    CHECK(pgn.contains("[White \"Stockfish (Maximum)\"]"));
    CHECK(pgn.contains("[Black \"You\"]"));
    CHECK(pgn.contains("[Result \"*\"]"));

    app::Match resumed = matchAgainst(THEIA_FAKE_ENGINE);
    resumed.resume(fromPgn(pgn));
    CHECK(resumed.player() == Color::Black);
    CHECK(resumed.playerToMove());
    CHECK(resumed.name(Color::White) == "Stockfish (Maximum)");
    CHECK(resumed.pgn() == pgn);
}

TEST_CASE("a saved game resumes with the opponent's move when it is due") {
    app::Match match = matchAgainst(THEIA_FAKE_ENGINE);
    match.resume(fromPgn("[White \"You\"]\n[Black \"Stockfish\"]\n\n1. e4 *\n"));
    CHECK(match.opponent().thinking());
    awaitReply(match);
    CHECK(match.game().moves().size() == 2);
}

TEST_CASE("recorded games keep their result") {
    app::Match match = matchAgainst(THEIA_FAKE_ENGINE);
    match.resume(fromPgn("[White \"A\"]\n[Black \"B\"]\n\n1. e4 e5 1-0\n"));
    CHECK(match.game().outcome() ==
          core::GameOutcome{core::GameResult::WhiteWins, core::Termination::Unspecified});
    CHECK_FALSE(match.opponent().thinking());

    // Played on past a threefold repetition: every move is kept.
    match.resume(fromPgn("1. Nf3 Nf6 2. Ng1 Ng8 3. Nf3 Nf6 4. Ng1 Ng8 5. e4 *\n"));
    CHECK(match.game().moves().size() == 9);
    CHECK_FALSE(match.game().isOver());
    CHECK(match.player() == Color::Black); // Neither player is the user: the side to move.

    // Ends by threefold repetition, which the app claims.
    match.resume(fromPgn("1. Nf3 Nf6 2. Ng1 Ng8 3. Nf3 Nf6 4. Ng1 Ng8 *\n"));
    CHECK(match.game().outcome().termination == core::Termination::ThreefoldRepetition);
}
