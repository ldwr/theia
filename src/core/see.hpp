#pragma once

#include "core/move.hpp"
#include "core/position.hpp"
#include "core/types.hpp"

#include <array>

namespace theia::core {

/// Piece values in centipawns, in PieceType order. The king's is large so that it never joins
/// an exchange it would lose.
inline constexpr std::array<int, kPieceTypeCount> kPieceValues = {100, 300, 300, 500, 900, 20'000};

/// Static exchange evaluation: the material `move` wins, in centipawns, if both sides then keep
/// capturing on its target square with their least valuable piece, each free to stop when going
/// on would lose. Pins are ignored. A quiet move scores how much the moved piece loses if taken.
[[nodiscard]] int staticExchange(const Position& position, Move move) noexcept;

} // namespace theia::core
