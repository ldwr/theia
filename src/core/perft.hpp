#pragma once

#include "core/position.hpp"

#include <cstdint>

namespace theia::core {

/// The number of move sequences `depth` plies long from `position`: the standard check of a move
/// generator against published counts. Counts the last ply in bulk, without playing it.
[[nodiscard]] std::uint64_t perft(const Position& position, int depth) noexcept;

} // namespace theia::core
