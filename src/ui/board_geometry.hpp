#pragma once

#include "core/types.hpp"

#include <imgui.h>

#include <cstddef>
#include <optional>

namespace theia::ui {

/// Where the board and its squares are on the screen.
struct BoardGeometry {
    ImVec2 origin;      ///< Top left corner.
    float squareSize;   ///< In whole pixels, so squares and pieces are sharp.
    core::Color bottom; ///< The side at the bottom of the screen.

    [[nodiscard]] constexpr ImVec2 topLeft(core::Square square) const noexcept {
        const std::size_t file = core::toIndex(core::fileOf(square));
        const std::size_t rank = core::toIndex(core::rankOf(square));
        const bool whiteBelow = bottom == core::Color::White;
        const std::size_t column = whiteBelow ? file : 7 - file;
        const std::size_t row = whiteBelow ? 7 - rank : rank;
        return {origin.x + static_cast<float>(column) * squareSize,
                origin.y + static_cast<float>(row) * squareSize};
    }

    [[nodiscard]] constexpr ImVec2 center(core::Square square) const noexcept {
        const ImVec2 corner = topLeft(square);
        return {corner.x + squareSize / 2, corner.y + squareSize / 2};
    }

    /// The square under `point`, if it is on the board.
    [[nodiscard]] constexpr std::optional<core::Square> squareAt(ImVec2 point) const noexcept {
        const float x = (point.x - origin.x) / squareSize;
        const float y = (point.y - origin.y) / squareSize;
        const bool onBoard = x >= 0 && x < 8 && y >= 0 && y < 8;
        if (!onBoard) {
            return std::nullopt;
        }
        const auto column = static_cast<std::size_t>(x);
        const auto row = static_cast<std::size_t>(y);
        const bool whiteBelow = bottom == core::Color::White;
        return core::makeSquare(static_cast<core::File>(whiteBelow ? column : 7 - column),
                                static_cast<core::Rank>(whiteBelow ? 7 - row : row));
    }
};

} // namespace theia::ui
