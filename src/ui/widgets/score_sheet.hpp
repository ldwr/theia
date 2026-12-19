#pragma once

#include "core/game.hpp"
#include "core/move.hpp"
#include "core/position.hpp"

#include <imgui.h>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace theia::ui {

/// The moves of a game in two columns, White's and Black's.
class ScoreSheet {
public:
    /// Draws the sheet with the move that led to the position after `ply` moves highlighted.
    /// Returns the ply of the move the user clicks.
    [[nodiscard]] std::optional<std::size_t> draw(const core::Game& game, std::size_t ply,
                                                  ImVec2 size);

private:
    void follow(const core::Game& game);

    // The game as last drawn, and its moves in algebraic notation.
    core::Position start_ = core::Position::startingPosition();
    std::vector<core::Move> moves_;
    std::vector<std::string> names_;
    std::size_t ply_ = 0;
};

} // namespace theia::ui
