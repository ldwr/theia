#pragma once

#include "core/position.hpp"
#include "core/types.hpp"

#include <array>

namespace theia::ui {

/// For every square, the square its piece slides in from; Square::None if the piece stays put.
using SlideOrigins = std::array<core::Square, core::kSquareCount>;

/// How the pieces of `before` travel to become `after`: each piece that is new on its square comes
/// from the nearest square that an equal piece left. It takes no account of moves, so it serves
/// playing, taking back and jumping through a game alike.
[[nodiscard]] SlideOrigins slidesBetween(const core::Position& before,
                                         const core::Position& after) noexcept;

} // namespace theia::ui
