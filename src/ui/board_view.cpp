#include "ui/board_view.hpp"

#include "core/movegen.hpp"
#include "ui/theme.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace theia::ui {

using namespace core;

namespace {

constexpr double kSlideSeconds = 0.12;

/// From the promotion square towards the middle of the board, most wanted first.
constexpr std::array<PieceType, 4> kPromotionPieces = {PieceType::Queen, PieceType::Knight,
                                                       PieceType::Rook, PieceType::Bishop};

/// The square that shows the `index`th promotion piece.
Square promotionSquare(Square target, Color side, std::size_t index) noexcept {
    Square square = target;
    for (std::size_t i = 0; i < index; ++i) {
        square = square - forward(side);
    }
    return square;
}

/// Fast start, gentle stop; from 0 to 1.
float easeOut(float progress) noexcept {
    const float rest = 1.0F - progress;
    return 1.0F - rest * rest * rest;
}

/// The squares the piece on `from` can move to.
Bitboard targetsFrom(const Position& position, Square from) noexcept {
    Bitboard targets = 0;
    for (const Move move : legalMoves(position)) {
        if (move.from() == from) {
            targets |= bitboardOf(move.to());
        }
    }
    return targets;
}

} // namespace

/// Draws the parts of a board at their place on the screen.
class BoardView::Painter {
public:
    Painter(ImDrawList& list, const BoardGeometry& board, const PieceAtlas& pieces) noexcept
        : list_(list), board_(board), pieces_(pieces) {}

    void squares() {
        fill(board_.origin, 8.0F * board_.squareSize, theme::kDarkSquare);
        for (const Square square : core::squares(kLightSquares)) {
            tint(square, theme::kLightSquare);
        }
    }

    /// Ranks down the left edge and files along the bottom, inside the squares.
    void coordinates() {
        const float fontSize = std::round(0.2F * board_.squareSize);
        const float margin = std::round(0.05F * board_.squareSize);
        const bool whiteBelow = board_.bottom == Color::White;
        const File leftFile = whiteBelow ? File::A : File::H;
        const Rank bottomRank = whiteBelow ? Rank::One : Rank::Eight;
        for (std::size_t i = 0; i < 8; ++i) {
            const Square rankSquare = makeSquare(leftFile, static_cast<Rank>(i));
            const char rank = static_cast<char>('1' + i);
            label(board_.topLeft(rankSquare) + ImVec2{margin, margin}, rankSquare, rank, fontSize);

            const Square fileSquare = makeSquare(static_cast<File>(i), bottomRank);
            const char file = static_cast<char>('a' + i);
            const ImVec2 size = ImGui::GetFont()->CalcTextSizeA(fontSize, board_.squareSize, 0.0F,
                                                                &file, &file + 1);
            const ImVec2 corner =
                board_.topLeft(fileSquare) +
                ImVec2{board_.squareSize - margin, board_.squareSize - margin / 2};
            label(corner - size, fileSquare, file, fontSize);
        }
    }

    void tint(Square square, ImU32 color) {
        fill(board_.topLeft(square), board_.squareSize, color);
    }

    /// Marks an empty square as a possible target.
    void dot(Square square) {
        list_.AddCircleFilled(board_.center(square), 0.15F * board_.squareSize, theme::kTarget);
    }

    /// Marks a piece as a possible capture.
    void ring(Square square) {
        list_.AddCircle(board_.center(square), 0.45F * board_.squareSize, theme::kTarget, 0,
                        0.08F * board_.squareSize);
    }

    void arrow(Square from, Square to) {
        const ImVec2 start = board_.center(from);
        const ImVec2 tip = board_.center(to);
        const ImVec2 span = tip - start;
        const float length = std::hypot(span.x, span.y);
        const ImVec2 along = span / length * board_.squareSize;
        const ImVec2 across{-along.y, along.x};
        const ImVec2 neck = tip - along * 0.38F;
        // One outline, so a translucent arrow does not overlap itself.
        for (const ImVec2 point :
             {start + across * 0.08F, neck + across * 0.08F, neck + across * 0.22F, tip,
              neck - across * 0.22F, neck - across * 0.08F, start - across * 0.08F}) {
            list_.PathLineTo(point);
        }
        list_.PathFillConcave(theme::kArrow);
    }

    void piece(Piece piece, Square square, float opacity = 1.0F) {
        pieces_.draw(list_, piece, board_.topLeft(square), opacity);
    }

    void slidingPiece(Piece piece, Square from, Square to, float progress) {
        const ImVec2 start = board_.topLeft(from);
        pieces_.draw(list_, piece, start + (board_.topLeft(to) - start) * progress);
    }

    /// Draws `piece` centred on the mouse.
    void heldPiece(Piece piece) {
        const float half = board_.squareSize / 2;
        pieces_.draw(list_, piece, ImGui::GetMousePos() - ImVec2{half, half});
    }

    /// Darkens the whole board.
    void shade() { fill(board_.origin, 8.0F * board_.squareSize, theme::kShade); }

private:
    void fill(ImVec2 corner, float size, ImU32 color) {
        list_.AddRectFilled(corner, corner + ImVec2{size, size}, color);
    }

    /// Writes one character in the colour of the opposite kind of square.
    void label(ImVec2 position, Square square, char text, float fontSize) {
        const bool light = contains(kLightSquares, square);
        list_.AddText(ImGui::GetFont(), fontSize, position,
                      light ? theme::kDarkSquare : theme::kLightSquare, &text, &text + 1);
    }

    ImDrawList& list_;
    const BoardGeometry& board_;
    const PieceAtlas& pieces_;
};

std::optional<Move> BoardView::draw(const BoardScene& scene, const PieceAtlas& pieces,
                                    ImVec2 origin, int squareSize) {
    const BoardGeometry board{
        .origin = origin, .squareSize = static_cast<float>(squareSize), .bottom = bottom_};
    follow(scene.position);
    if (!scene.movable) {
        deselect();
        promotion_.reset();
    }

    const float side = 8.0F * board.squareSize;
    ImGui::SetCursorScreenPos(origin);
    ImGui::InvisibleButton("board", {side, side},
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    const std::optional<Square> pointed =
        ImGui::IsItemHovered() ? board.squareAt(ImGui::GetMousePos()) : std::nullopt;

    const std::optional<Move> move = handleMouse(scene, pointed);

    Painter painter{*ImGui::GetWindowDrawList(), board, pieces};
    paint(painter, scene, pointed);
    return move;
}

bool BoardView::animating() const noexcept {
    return ImGui::GetTime() < slideEnd_;
}

/// Notices that the position is another than in the last frame: pieces slide, and everything that
/// referred to the old position goes.
void BoardView::follow(const Position& position) {
    if (shown_ == position) {
        return;
    }
    if (shown_) {
        slides_ = slidesBetween(*shown_, position);
        if (dropped_ != Move::none()) {
            slides_[toIndex(dropped_.to())] = Square::None;
        }
        slideEnd_ = ImGui::GetTime() + kSlideSeconds;
    }
    shown_ = position;
    dropped_ = Move::none();
    deselect();
    promotion_.reset();
    marks_ = 0;
    arrows_.clear();
}

void BoardView::deselect() noexcept {
    selected_ = Square::None;
    dragging_ = false;
}

// Input ------------------------------------------------------------------------------------------

std::optional<Move> BoardView::handleMouse(const BoardScene& scene, std::optional<Square> pointed) {
    if (promotion_) {
        return choosePiece(*promotion_, scene.position, pointed);
    }
    annotate(pointed);
    if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        deselect();
    }
    if (pointed && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        marks_ = 0;
        arrows_.clear();
        return press(scene, *pointed);
    }
    if (dragging_ && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
        return release(scene.position, pointed);
    }
    return std::nullopt;
}

/// The left button went down: the second click of a move, or picking up a piece.
std::optional<Move> BoardView::press(const BoardScene& scene, Square square) {
    if (const auto move = moveSelectedTo(scene.position, square)) {
        return move;
    }
    const Position& position = scene.position;
    if (scene.movable && contains(position.pieces(position.sideToMove()), square)) {
        deselectOnRelease_ = selected_ == square;
        selected_ = square;
        dragging_ = true;
    } else {
        deselect();
    }
    return std::nullopt;
}

/// The left button went up while a piece was held. Dropped where it cannot go, the piece returns
/// to its square and stays selected.
std::optional<Move> BoardView::release(const Position& position, std::optional<Square> pointed) {
    dragging_ = false;
    if (!pointed) {
        return std::nullopt;
    }
    if (*pointed == selected_) {
        if (deselectOnRelease_) {
            deselect();
        }
        return std::nullopt;
    }
    const auto move = moveSelectedTo(position, *pointed);
    if (move) {
        dropped_ = *move;
    }
    return move;
}

/// The selected piece's move to `square`, if it has one. A promotion opens the picker instead.
std::optional<Move> BoardView::moveSelectedTo(const Position& position, Square square) {
    if (selected_ == Square::None) {
        return std::nullopt;
    }
    for (const Move move : legalMoves(position)) {
        if (move.from() != selected_ || move.to() != square) {
            continue;
        }
        deselect();
        if (move.isPromotion()) {
            promotion_ = {.from = move.from(), .to = move.to(), .side = position.sideToMove()};
            return std::nullopt;
        }
        return move;
    }
    return std::nullopt;
}

/// The promotion picker is open: a click chooses a piece or, anywhere else, cancels the move.
std::optional<Move> BoardView::choosePiece(Promotion promotion, const Position& position,
                                           std::optional<Square> pointed) {
    const bool clicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left) ||
                         ImGui::IsMouseClicked(ImGuiMouseButton_Right);
    if (!clicked && !ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        return std::nullopt;
    }
    promotion_.reset();
    if (!pointed || !ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        return std::nullopt;
    }
    for (std::size_t i = 0; i < kPromotionPieces.size(); ++i) {
        if (*pointed == promotionSquare(promotion.to, promotion.side, i)) {
            const bool capture = position.pieceOn(promotion.to) != Piece::None;
            return Move::promotion(promotion.from, promotion.to, kPromotionPieces[i], capture);
        }
    }
    return std::nullopt;
}

/// The right button toggles marks (click) and arrows (drag).
void BoardView::annotate(std::optional<Square> pointed) {
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
        markStart_ = pointed;
    }
    if (!ImGui::IsMouseReleased(ImGuiMouseButton_Right) || !markStart_) {
        return;
    }
    const Square start = *markStart_;
    markStart_.reset();
    if (!pointed) {
        return;
    }
    if (*pointed == start) {
        marks_ ^= bitboardOf(start);
    } else if (const Arrow arrow{.from = start, .to = *pointed}; std::erase(arrows_, arrow) == 0) {
        arrows_.push_back(arrow);
    }
}

// Drawing ----------------------------------------------------------------------------------------

void BoardView::paint(Painter& painter, const BoardScene& scene,
                      std::optional<Square> pointed) const {
    const Position& position = scene.position;
    painter.squares();
    if (scene.lastMove != Move::none()) {
        painter.tint(scene.lastMove.from(), theme::kLastMove);
        painter.tint(scene.lastMove.to(), theme::kLastMove);
    }
    if (position.inCheck()) {
        painter.tint(lowestSquare(position.pieces(position.sideToMove(), PieceType::King)),
                     theme::kCheck);
    }
    for (const Square square : squares(marks_)) {
        painter.tint(square, theme::kMarked);
    }
    if (selected_ != Square::None) {
        painter.tint(selected_, theme::kSelected);
    }
    painter.coordinates();
    if (selected_ != Square::None) {
        paintTargets(painter, position, pointed);
    }
    for (const Arrow& arrow : arrows_) {
        painter.arrow(arrow.from, arrow.to);
    }
    paintPieces(painter, position);
    if (promotion_) {
        paintPromotion(painter, *promotion_, pointed);
    }
}

void BoardView::paintTargets(Painter& painter, const Position& position,
                             std::optional<Square> pointed) const {
    for (const Square target : squares(targetsFrom(position, selected_))) {
        if (dragging_ && pointed == target) {
            painter.tint(target, theme::kDropTarget);
        } else if (position.pieceOn(target) != Piece::None) {
            painter.ring(target);
        } else {
            painter.dot(target);
        }
    }
}

/// Pieces at rest first, then the sliding ones, then the one in the user's hand on top.
void BoardView::paintPieces(Painter& painter, const Position& position) const {
    const double remaining = std::max(slideEnd_ - ImGui::GetTime(), 0.0);
    const float progress = easeOut(1.0F - static_cast<float>(remaining / kSlideSeconds));
    const bool sliding = remaining > 0;

    for (const Square square : squares(position.occupied())) {
        if (sliding && slides_[toIndex(square)] != Square::None) {
            continue;
        }
        const bool held = dragging_ && square == selected_;
        painter.piece(position.pieceOn(square), square, held ? 0.3F : 1.0F);
    }
    if (sliding) {
        for (const Square square : squares(position.occupied())) {
            if (const Square from = slides_[toIndex(square)]; from != Square::None) {
                painter.slidingPiece(position.pieceOn(square), from, square, progress);
            }
        }
    }
    if (dragging_) {
        painter.heldPiece(position.pieceOn(selected_));
    }
}

void BoardView::paintPromotion(Painter& painter, const Promotion& promotion,
                               std::optional<Square> pointed) {
    painter.shade();
    for (std::size_t i = 0; i < kPromotionPieces.size(); ++i) {
        const Square square = promotionSquare(promotion.to, promotion.side, i);
        painter.tint(square, pointed == square ? theme::kPickerHovered : theme::kPickerSquare);
        painter.piece(makePiece(promotion.side, kPromotionPieces[i]), square);
    }
}

} // namespace theia::ui
