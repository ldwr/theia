#pragma once

#include "core/bitboard.hpp"
#include "core/move.hpp"
#include "core/position.hpp"
#include "core/types.hpp"
#include "ui/board_geometry.hpp"
#include "ui/piece_atlas.hpp"
#include "ui/slides.hpp"

#include <imgui.h>

#include <optional>
#include <vector>

namespace theia::ui {

/// What the board shows.
struct BoardScene {
    const core::Position& position;
    core::Move lastMove = core::Move::none(); ///< The move that led here, highlighted.
    bool movable = false;                     ///< Whether the user may move for the side to move.
};

/// The chess board: shows a position and lets the user play on it.
///
/// Moves are made by dragging a piece or by clicking it and then its target; a promotion asks for
/// the piece. Right-clicking marks a square and right-dragging draws an arrow. When the position
/// changes, the pieces slide to their new squares.
class BoardView {
public:
    /// Draws the board as an ImGui item and handles the mouse over it. Returns the move the user
    /// makes, which is legal; the board expects to be given the new position with the next frame.
    /// The atlas must be fitted to `squareSize`.
    [[nodiscard]] std::optional<core::Move> draw(const BoardScene& scene, const PieceAtlas& pieces,
                                                 ImVec2 origin, int squareSize);

    /// Whether pieces are moving, so the next frame should follow at once.
    [[nodiscard]] bool animating() const noexcept;

    /// The side at the bottom.
    [[nodiscard]] core::Color bottom() const noexcept { return bottom_; }
    void setBottom(core::Color side) noexcept { bottom_ = side; }
    void flip() noexcept { bottom_ = ~bottom_; }

private:
    struct Arrow {
        core::Square from;
        core::Square to;

        friend bool operator==(Arrow, Arrow) noexcept = default;
    };

    /// A pawn move waiting for the user to choose the new piece.
    struct Promotion {
        core::Square from;
        core::Square to;
        core::Color side;
    };

    class Painter;

    void follow(const core::Position& position);
    void deselect() noexcept;

    std::optional<core::Move> handleMouse(const BoardScene& scene,
                                          std::optional<core::Square> pointed);
    std::optional<core::Move> press(const BoardScene& scene, core::Square square);
    std::optional<core::Move> release(const core::Position& position,
                                      std::optional<core::Square> pointed);
    std::optional<core::Move> moveSelectedTo(const core::Position& position, core::Square square);
    std::optional<core::Move> choosePiece(Promotion promotion, const core::Position& position,
                                          std::optional<core::Square> pointed);
    void annotate(std::optional<core::Square> pointed);

    void paint(Painter& painter, const BoardScene& scene,
               std::optional<core::Square> pointed) const;
    void paintPieces(Painter& painter, const core::Position& position) const;
    void paintTargets(Painter& painter, const core::Position& position,
                      std::optional<core::Square> pointed) const;
    static void paintPromotion(Painter& painter, const Promotion& promotion,
                               std::optional<core::Square> pointed);

    core::Color bottom_ = core::Color::White;

    std::optional<core::Position> shown_; // The position of the last frame.
    SlideOrigins slides_{};
    double slideEnd_ = 0; // In ImGui time.

    core::Square selected_ = core::Square::None;
    bool dragging_ = false;                   // The selected piece follows the mouse.
    bool deselectOnRelease_ = false;          // It was selected before it was pressed again.
    core::Move dropped_ = core::Move::none(); // Dropped by hand, so the piece must not slide.
    std::optional<Promotion> promotion_;

    std::optional<core::Square> markStart_; // Where the right button went down.
    core::Bitboard marks_ = 0;
    std::vector<Arrow> arrows_;
};

} // namespace theia::ui
