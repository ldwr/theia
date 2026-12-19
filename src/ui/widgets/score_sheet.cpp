#include "ui/widgets/score_sheet.hpp"

#include "core/notation.hpp"
#include "core/types.hpp"

#include <algorithm>

namespace theia::ui {

std::optional<std::size_t> ScoreSheet::draw(const core::Game& game, std::size_t ply, ImVec2 size) {
    follow(game);

    std::optional<std::size_t> clicked;
    if (ImGui::BeginChild("score sheet", size, ImGuiChildFlags_AlwaysUseWindowPadding)) {
        const float numberWidth = 2.6F * ImGui::GetFontSize();
        const float left = ImGui::GetCursorPosX();
        const float columnWidth = (ImGui::GetContentRegionAvail().x - numberWidth) / 2;
        // A game that starts with Black to move leaves White's first column empty.
        const std::size_t offset = start_.sideToMove() == core::Color::White ? 0 : 1;

        for (std::size_t i = 0; i < moves_.size(); ++i) {
            const std::size_t column = (i + offset) % 2;
            if (column == 0 || i == 0) {
                ImGui::TextDisabled("%d.", game.positions()[i].fullmoveNumber());
            }
            ImGui::SameLine(left + numberWidth + static_cast<float>(column) * columnWidth, 0.0F);
            ImGui::PushID(static_cast<int>(i));
            const bool current = i + 1 == ply;
            if (ImGui::Selectable(names_[i].c_str(), current, 0, {columnWidth, 0.0F})) {
                clicked = i + 1;
            }
            if (current && ply_ != ply) {
                ImGui::SetScrollHereY();
            }
            ImGui::PopID();
        }
        if (ply == 0 && ply_ != 0) {
            ImGui::SetScrollY(0.0F);
        }
        ply_ = ply;
    }
    ImGui::EndChild();
    return clicked;
}

/// Brings the written moves up to date, keeping those the game still has.
void ScoreSheet::follow(const core::Game& game) {
    if (start_ != game.startingPosition()) {
        start_ = game.startingPosition();
        moves_.clear();
    }
    const auto moves = game.moves();
    const auto firstChange = std::ranges::mismatch(moves_, moves).in1;
    moves_.erase(firstChange, moves_.end());
    names_.resize(moves_.size());
    for (std::size_t i = moves_.size(); i < moves.size(); ++i) {
        moves_.push_back(moves[i]);
        names_.push_back(core::toSan(game.positions()[i], moves[i]));
    }
}

} // namespace theia::ui
