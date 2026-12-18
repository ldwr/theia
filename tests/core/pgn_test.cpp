#include "core/game.hpp"
#include "core/notation.hpp"
#include "core/pgn.hpp"
#include "core/position.hpp"
#include "helpers.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

using namespace theia::core;
using namespace theia::core::test;

namespace {

Game played(std::initializer_list<std::string_view> moves,
            const Position& start = Position::startingPosition()) {
    Game game{start};
    play(game, moves);
    return game;
}

PgnGame read(std::string_view pgn) {
    auto game = readPgn(pgn);
    REQUIRE_MESSAGE(game.has_value(), (game ? "" : game.error().message));
    return std::move(*game);
}

std::string tagValue(const PgnGame& pgn, std::string_view name) {
    const auto tag = std::ranges::find(pgn.tags, name, &PgnTag::name);
    return tag == pgn.tags.end() ? "" : tag->value;
}

} // namespace

TEST_CASE("PGN export format") {
    CHECK(writePgn(played({"f3", "e5", "g4", "Qh4#"})) == R"([Event "?"]
[Site "?"]
[Date "????.??.??"]
[Round "?"]
[White "?"]
[Black "?"]
[Result "0-1"]

1. f3 e5 2. g4 Qh4# 0-1
)");
}

TEST_CASE("PGN round trip keeps moves, tags and start position") {
    const Position start =
        fromFen("r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R b KQkq - 2 2");
    const Game game = played({"Nf6", "Nc3", "Bb4", "Bb5", "O-O", "O-O"}, start);
    const std::vector<PgnTag> tags = {{"White", "Ann \"The Rook\" Lee"},
                                      {"Opening", "Four Knights"}};

    const std::string pgn = writePgn(game, tags);
    CHECK(pgn.contains("[SetUp \"1\"]"));
    CHECK(pgn.contains("2... Nf6 3. Nc3"));

    const PgnGame back = read(pgn);
    CHECK(std::ranges::equal(back.game.moves(), game.moves()));
    CHECK(back.game.startingPosition() == game.startingPosition());
    CHECK(tagValue(back, "White") == "Ann \"The Rook\" Lee");
    CHECK(tagValue(back, "Opening") == "Four Knights");
}

TEST_CASE("PGN reading skips comments, variations and glyphs") {
    const PgnGame pgn = read(R"([Event "Casual"]
[Result "1-0"]

% an escaped line
1.e4 {best by test} e5 2. Nf3 (2. f4 exf4 (2...d5)) Nc6 $1 3.Bb5 a6 ; the Ruy Lopez
4. Ba4 1-0

[Event "Next game"]
1. d4 *
)");
    CHECK(pgn.game.moves().size() == 7);
    CHECK(pgn.game.outcome() == GameOutcome{GameResult::WhiteWins, Termination::Unspecified});
    CHECK(tagValue(pgn, "Event") == "Casual");
}

TEST_CASE("PGN reading plays on past an unclaimed threefold repetition") {
    const PgnGame pgn = read("1. Nf3 Nf6 2. Ng1 Ng8 3. Nf3 Nf6 4. Ng1 Ng8 5. e4 *");
    CHECK(pgn.game.moves().size() == 9);
    CHECK_FALSE(pgn.game.isOver());
}

TEST_CASE("PGN errors say where") {
    const auto bad = readPgn("1. e4 e5 2. Ke3 *");
    REQUIRE_FALSE(bad);
    CHECK(bad.error().message == "Invalid PGN: at 2. 'Ke3' is not a legal move.");
    CHECK_FALSE(readPgn("1. e4 {unclosed").has_value());
    CHECK_FALSE(readPgn("[Event \"x\"\n1. e4").has_value());
}

TEST_CASE("PGN movetext wraps at 80 columns") {
    Game game;
    for (int cycle = 0; cycle < 10; ++cycle) {
        for (const std::string_view san : {"Nf3", "Nf6", "Ng1", "Ng8"}) {
            const auto move = parseSan(game.position(), san);
            REQUIRE(move.has_value());
            if (!game.play(*move)) {
                break;
            }
        }
    }
    std::istringstream lines{writePgn(game)};
    for (std::string line; std::getline(lines, line);) {
        CHECK(line.size() <= 80);
    }
}
