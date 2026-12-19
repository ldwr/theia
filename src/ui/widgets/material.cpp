#include "ui/widgets/material.hpp"

#include "core/bitboard.hpp"
#include "core/move.hpp"

#include <imgui.h>

namespace theia::ui {
namespace {

using namespace core;

/// In pawns, indexed by PieceType.
constexpr PieceCounts kValues = {1, 3, 3, 5, 9, 0};

} // namespace

PieceCounts capturedBy(Color side, const Game& game, std::size_t plies) {
    PieceCounts counts{};
    for (std::size_t i = 0; i < plies; ++i) {
        const Position& position = game.positions()[i];
        const Move move = game.moves()[i];
        if (position.sideToMove() != side || !move.isCapture()) {
            continue;
        }
        const PieceType captured = move.flag() == MoveFlag::EnPassant
                                       ? PieceType::Pawn
                                       : typeOf(position.pieceOn(move.to()));
        ++counts[toIndex(captured)];
    }
    return counts;
}

int materialLead(Color side, const Position& position) noexcept {
    int lead = 0;
    for (std::size_t i = 0; i < kPieceTypeCount; ++i) {
        const auto type = static_cast<PieceType>(i);
        lead += kValues[i] *
                (popcount(position.pieces(side, type)) - popcount(position.pieces(~side, type)));
    }
    return lead;
}

void drawMaterial(Color side, const Game& game, std::size_t plies, const PieceAtlas& pieces) {
    const auto size = static_cast<float>(pieces.size());
    const ImVec2 start = ImGui::GetCursorScreenPos();
    ImVec2 next = start;
    const PieceCounts counts = capturedBy(side, game, plies);
    for (std::size_t i = 0; i < counts.size(); ++i) {
        for (int n = 0; n < counts[i]; ++n) {
            pieces.draw(*ImGui::GetWindowDrawList(), makePiece(~side, static_cast<PieceType>(i)),
                        next);
            next.x += 0.4F * size; // Equal pieces overlap.
        }
        if (counts[i] > 0) {
            next.x += 0.35F * size;
        }
    }
    ImGui::Dummy({next.x - start.x + 0.25F * size, size});
    if (const int lead = materialLead(side, game.positions()[plies]); lead > 0) {
        ImGui::SameLine(0.0F, 0.0F);
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (size - ImGui::GetTextLineHeight()) / 2);
        ImGui::TextDisabled("+%d", lead);
    }
}

} // namespace theia::ui
