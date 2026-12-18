#pragma once

#include "core/move.hpp"
#include "core/position.hpp"

namespace theia::core {

/// Every legal move in `position`.
[[nodiscard]] MoveList legalMoves(const Position& position) noexcept;

} // namespace theia::core
