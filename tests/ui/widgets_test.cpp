#include "core/game.hpp"
#include "core/notation.hpp"
#include "core/position.hpp"
#include "ui/slides.hpp"
#include "ui/widgets/material.hpp"
#include "ui/widgets/score_sheet.hpp"
#include "ui_session.hpp"

#include <doctest/doctest.h>

#include <cstddef>
#include <initializer_list>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

using namespace theia;
using namespace theia::core;

namespace {

Position fromFen(std::string_view fen) {
    return Position::fromFen(fen).value();
}

Game played(std::initializer_list<std::string_view> moves,
            const Position& start = Position::startingPosition()) {
    Game game{start};
    for (const std::string_view san : moves) {
        REQUIRE(game.play(parseSan(game.position(), san).value()));
    }
    return game;
}

using Slides = std::vector<std::pair<Square, Square>>;

/// The slides between two positions, as (from, to) pairs in square order of `to`.
Slides slidesBetween(const Position& before, const Position& after) {
    const ui::SlideOrigins origins = ui::slidesBetween(before, after);
    Slides slides;
    for (std::size_t i = 0; i < origins.size(); ++i) {
        if (origins[i] != Square::None) {
            slides.emplace_back(origins[i], static_cast<Square>(i));
        }
    }
    return slides;
}

/// The slides when the last move of `game` is played.
Slides playing(const Game& game) {
    return slidesBetween(game.positions()[game.moves().size() - 1], game.position());
}

/// The slides when the last move of `game` is taken back.
Slides takingBack(const Game& game) {
    return slidesBetween(game.position(), game.positions()[game.moves().size() - 1]);
}

} // namespace

TEST_CASE("slides follow moves, forwards and back") {
    const Game knight = played({"Nf3"});
    CHECK(playing(knight) == Slides{{Square::G1, Square::F3}});
    CHECK(takingBack(knight) == Slides{{Square::F3, Square::G1}});

    const Game capture = played({"e4", "d5", "exd5"});
    CHECK(playing(capture) == Slides{{Square::E4, Square::D5}});
    // Taken back, the pawn returns and the captured one is simply there again.
    CHECK(takingBack(capture) == Slides{{Square::D5, Square::E4}});

    const Game castle = played({"O-O"}, fromFen("4k3/8/8/8/8/8/8/4K2R w K - 0 1"));
    CHECK(playing(castle) == Slides{{Square::H1, Square::F1}, {Square::E1, Square::G1}});
}

TEST_CASE("an unchanged or unrelated position has no slides to show") {
    const Position start = Position::startingPosition();
    CHECK(slidesBetween(start, start).empty());
    // A promoted pawn vanishes and the queen appears.
    const Game promotion = played({"a8=Q"}, fromFen("8/P3k3/8/8/8/8/8/4K3 w - - 0 1"));
    CHECK(playing(promotion).empty());
}

TEST_CASE("captured pieces and the lead in material") {
    const Game game = played({"e4", "d5", "exd5", "Qxd5", "Nc3", "Qe5+", "Be2", "Qxc3", "bxc3"});
    const std::size_t end = game.moves().size();
    CHECK(ui::capturedBy(Color::White, game, end) == ui::PieceCounts{1, 0, 0, 0, 1, 0});
    CHECK(ui::capturedBy(Color::Black, game, end) == ui::PieceCounts{1, 1, 0, 0, 0, 0});
    CHECK(ui::capturedBy(Color::White, game, 2) == ui::PieceCounts{});
    CHECK(ui::materialLead(Color::White, game.position()) == 6);
    CHECK(ui::materialLead(Color::Black, game.position()) == -6);

    const Game enPassant = played({"exd6"}, fromFen("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1"));
    CHECK(ui::capturedBy(Color::White, enPassant, 1) == ui::PieceCounts{1, 0, 0, 0, 0, 0});
}

TEST_CASE("the score sheet reports the clicked move") {
    Game game = played({"e4", "e5", "Nf3"});
    ui::ScoreSheet sheet;
    std::optional<std::size_t> clicked;
    ImVec2 firstRow{};
    test::UiSession session{{400.0F, 400.0F}, [&] {
                                ImGui::SetNextWindowPos({0, 0});
                                ImGui::SetNextWindowSize({400.0F, 400.0F});
                                ImGui::Begin("window", nullptr, ImGuiWindowFlags_NoDecoration);
                                const ImGuiStyle& style = ImGui::GetStyle();
                                firstRow = ImGui::GetCursorScreenPos() + style.WindowPadding +
                                           ImVec2{0.0F, ImGui::GetTextLineHeight() / 2};
                                if (const auto ply =
                                        sheet.draw(game, game.moves().size(), {0, 0})) {
                                    clicked = ply;
                                }
                                ImGui::End();
                            }};
    session.draw();
    const float lineHeight = 13.0F + 4.0F; // The unscaled default font and item spacing.

    session.click(firstRow + ImVec2{60.0F, 0.0F});
    CHECK(clicked == 1);
    session.click(firstRow + ImVec2{260.0F, 0.0F});
    CHECK(clicked == 2);
    session.click(firstRow + ImVec2{60.0F, lineHeight});
    CHECK(clicked == 3);

    // The sheet follows a game whose moves change or that starts elsewhere.
    game = played({"d5"}, fromFen("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1"));
    clicked.reset();
    session.draw();
    session.click(firstRow + ImVec2{60.0F, 0.0F});
    CHECK_FALSE(clicked); // White's column is empty.
    session.click(firstRow + ImVec2{260.0F, 0.0F});
    CHECK(clicked == 1);
}
