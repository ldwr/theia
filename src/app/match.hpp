#pragma once

#include "app/opponent.hpp"
#include "core/game.hpp"
#include "core/move.hpp"
#include "core/pgn.hpp"
#include "core/types.hpp"
#include "engine/strength.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace theia::app {

/// One game between the user and the engine.
class Match {
public:
    /// Begins with a new game in which the user plays White at the weakest level.
    explicit Match(Opponent opponent);

    void start(core::Color player, const engine::Level& level);

    /// Goes on with a recorded game. The user takes the side they had in it or, if neither player
    /// is the user, the side to move.
    void resume(core::PgnGame recorded);

    /// Plays the opponent's move if it has arrived. Call once per frame.
    void update();

    /// Plays the user's move. Returns whether it was the user's turn and the move is legal.
    bool play(core::Move move);

    /// Takes back the user's last move, and the opponent's reply if there was one.
    void takeBack();
    [[nodiscard]] bool canTakeBack() const noexcept;

    /// The user gives up.
    void resign();

    /// Lets an opponent that has a problem try again.
    void retry() { letOpponentThink(); }

    [[nodiscard]] const core::Game& game() const noexcept { return game_; }
    [[nodiscard]] core::Color player() const noexcept { return player_; }
    [[nodiscard]] bool playerToMove() const noexcept;
    [[nodiscard]] const Opponent& opponent() const noexcept { return opponent_; }

    [[nodiscard]] std::string_view name(core::Color side) const noexcept;
    [[nodiscard]] std::string pgn() const;

private:
    void letOpponentThink();

    Opponent opponent_;
    engine::Level level_;
    core::Game game_;
    core::Color player_ = core::Color::White;
    std::vector<core::PgnTag> tags_; // Include the players' names.
};

} // namespace theia::app
