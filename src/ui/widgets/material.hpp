#pragma once

#include "core/game.hpp"
#include "core/position.hpp"
#include "core/types.hpp"
#include "ui/piece_atlas.hpp"

#include <array>
#include <cstddef>

namespace theia::ui {

/// How many pieces of each type, indexed by PieceType.
using PieceCounts = std::array<int, core::kPieceTypeCount>;

/// The pieces `side` has captured in the first `plies` moves of `game`.
[[nodiscard]] PieceCounts capturedBy(core::Color side, const core::Game& game, std::size_t plies);

/// How many pawns' worth of material `side` is ahead; negative when it is behind.
[[nodiscard]] int materialLead(core::Color side, const core::Position& position) noexcept;

/// Draws the pieces `side` has captured after `plies` moves, and "+3" if it is ahead in material.
void drawMaterial(core::Color side, const core::Game& game, std::size_t plies,
                  const PieceAtlas& pieces);

} // namespace theia::ui
