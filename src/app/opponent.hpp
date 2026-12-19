#pragma once

#include "core/game.hpp"
#include "core/move.hpp"
#include "engine/strength.hpp"
#include "engine/uci_engine.hpp"

#include <filesystem>
#include <functional>
#include <optional>
#include <string>

namespace theia::app {

/// The engine the user plays against. Its program starts when it first has to think, and is
/// restarted if it stops unexpectedly.
class Opponent {
public:
    /// `wake` is called from another thread when there is something to collect with takeMove().
    Opponent(std::filesystem::path program, std::function<void()> wake);

    /// Prepares for a new game at `level`.
    void newGame(const engine::Level& level);

    /// Starts thinking about the move to play in `game`, which must not be over.
    void think(const core::Game& game);

    /// Gives up thinking.
    void cancel();

    /// The move it has decided on, once it has. `game` is the game it is thinking about.
    [[nodiscard]] std::optional<core::Move> takeMove(const core::Game& game);

    [[nodiscard]] bool thinking() const noexcept { return search_.has_value(); }

    /// Why it cannot play, in words fit to show the user; empty if all is well. think() tries
    /// again.
    [[nodiscard]] const std::string& problem() const noexcept { return problem_; }

private:
    /// The running engine, started if need be; null if that fails, which sets the problem.
    engine::UciEngine* runningEngine();

    std::filesystem::path program_;
    std::function<void()> wake_;
    engine::Level level_;
    std::optional<engine::UciEngine> engine_;
    std::optional<engine::SearchId> search_;
    std::string problem_;
    int restarts_ = 0; // In this game.
};

} // namespace theia::app
