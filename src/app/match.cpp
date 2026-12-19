#include "app/match.hpp"

#include <windows.h>

#include <algorithm>
#include <format>
#include <utility>

namespace theia::app {

using namespace core;

namespace {

/// The user's name in game records, by which resume() recognises their side.
constexpr std::string_view kPlayerName = "You";

std::string opponentName(const engine::Level& level) {
    return level.elo ? std::format("Stockfish ({}, {})", level.name, *level.elo)
                     : std::format("Stockfish ({})", level.name);
}

/// Today's date as PGN writes it.
std::string today() {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    return std::format("{:04}.{:02}.{:02}", now.wYear, now.wMonth, now.wDay);
}

/// `recorded` under the app's rules, where threefold repetition and the fifty-move rule end the
/// game. A game that was played on past such a draw stays as it is.
Game underAppRules(const Game& recorded) {
    Game game{recorded.startingPosition()};
    for (const Move move : recorded.moves()) {
        if (!game.play(move)) {
            return recorded;
        }
    }
    game.adjudicate(recorded.outcome().result);
    return game;
}

} // namespace

Match::Match(Opponent opponent) : opponent_(std::move(opponent)), level_(engine::levels().front()) {
    start(player_, level_);
}

void Match::start(Color player, const engine::Level& level) {
    level_ = level;
    player_ = player;
    game_ = Game{};
    const bool white = player == Color::White;
    tags_ = {{"Event", "Casual game"},
             {"Site", "Theia"},
             {"Date", today()},
             {"White", white ? std::string{kPlayerName} : opponentName(level)},
             {"Black", white ? opponentName(level) : std::string{kPlayerName}}};
    opponent_.newGame(level);
    letOpponentThink();
}

void Match::resume(PgnGame recorded) {
    tags_ = std::move(recorded.tags);
    game_ = underAppRules(recorded.game);
    if (name(Color::White) == kPlayerName) {
        player_ = Color::White;
    } else if (name(Color::Black) == kPlayerName) {
        player_ = Color::Black;
    } else {
        player_ = game_.position().sideToMove();
    }
    opponent_.newGame(level_);
    letOpponentThink();
}

void Match::update() {
    if (const auto move = opponent_.takeMove(game_)) {
        // Always legal: the engine client checks moves against the searched position.
        static_cast<void>(game_.play(*move));
    }
}

bool Match::play(Move move) {
    if (!playerToMove() || !game_.play(move)) {
        return false;
    }
    letOpponentThink();
    return true;
}

void Match::takeBack() {
    if (!canTakeBack()) {
        return;
    }
    opponent_.cancel();
    do {
        game_.undo();
    } while (game_.position().sideToMove() != player_);
}

bool Match::canTakeBack() const noexcept {
    const bool playerBegan = game_.startingPosition().sideToMove() == player_;
    return game_.moves().size() >= (playerBegan ? 1U : 2U);
}

void Match::resign() {
    opponent_.cancel();
    game_.resign(player_);
}

bool Match::playerToMove() const noexcept {
    return !game_.isOver() && game_.position().sideToMove() == player_;
}

std::string_view Match::name(Color side) const noexcept {
    const std::string_view role = side == Color::White ? "White" : "Black";
    const auto tag = std::ranges::find(tags_, role, &PgnTag::name);
    return tag != tags_.end() ? std::string_view{tag->value} : "?";
}

std::string Match::pgn() const {
    return writePgn(game_, tags_);
}

void Match::letOpponentThink() {
    if (!game_.isOver() && !playerToMove()) {
        opponent_.think(game_);
    }
}

} // namespace theia::app
