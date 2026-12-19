#include "core/game.hpp"
#include "core/notation.hpp"
#include "core/position.hpp"
#include "ui/board_geometry.hpp"
#include "ui/board_view.hpp"
#include "ui/piece_atlas.hpp"
#include "ui_session.hpp"

#include <doctest/doctest.h>

#include <optional>
#include <string>
#include <string_view>

using namespace theia;
using core::Color;
using core::Square;

namespace {

constexpr int kSquareSize = 60;
constexpr ImVec2 kOrigin{20.0F, 30.0F};

/// A board in a window, played on with the mouse. Moves it returns are played in `game`.
struct Board {
    explicit Board(std::string_view fen = core::kStartFen)
        : game(core::Position::fromFen(fen).value()) {
        session.draw();
    }

    void frame() {
        ImGui::SetNextWindowPos({0, 0});
        ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
        ImGui::Begin("window", nullptr, ImGuiWindowFlags_NoDecoration);
        const ui::BoardScene scene{.position = game.position(), .movable = movable};
        if (const auto move = view.draw(scene, pieces, kOrigin, kSquareSize)) {
            last = core::toSan(game.position(), *move);
            CHECK(game.play(*move));
        }
        ImGui::End();
    }

    [[nodiscard]] ImVec2 at(Square square) const {
        return ui::BoardGeometry{kOrigin, kSquareSize, view.bottom()}.center(square);
    }
    void click(Square square) { session.click(at(square)); }
    void drag(Square from, Square to) { session.drag(at(from), at(to)); }

    core::Game game;
    bool movable = true;
    std::string last; ///< The last move the user made.
    ui::BoardView view;
    ui::PieceAtlas pieces; // Never fitted: nothing is rendered.
    test::UiSession session{{520.0F, 540.0F}, [this] { frame(); }};
};

} // namespace

TEST_CASE("squares and points convert both ways") {
    for (const Color bottom : {Color::White, Color::Black}) {
        const ui::BoardGeometry board{.origin = kOrigin, .squareSize = 60, .bottom = bottom};
        for (const Square square : core::squares(~core::Bitboard{0})) {
            CHECK(board.squareAt(board.topLeft(square)) == square);
            CHECK(board.squareAt(board.center(square)) == square);
        }
    }
    const ui::BoardGeometry white{.origin = kOrigin, .squareSize = 60, .bottom = Color::White};
    CHECK(white.squareAt(kOrigin) == Square::A8);
    CHECK(white.squareAt(kOrigin + ImVec2{479.0F, 479.0F}) == Square::H1);
    CHECK(white.squareAt(kOrigin - ImVec2{1.0F, 0.0F}) == std::nullopt);
    CHECK(white.squareAt(kOrigin + ImVec2{0.0F, 480.0F}) == std::nullopt);
}

TEST_CASE("moves by dragging") {
    Board board;
    board.drag(Square::E2, Square::E4);
    CHECK(board.last == "e4");
    board.drag(Square::B8, Square::C6);
    CHECK(board.last == "Nc6");
}

TEST_CASE("moves by clicking") {
    Board board;
    board.click(Square::G1);
    CHECK(board.last.empty());
    board.click(Square::F3);
    CHECK(board.last == "Nf3");
}

TEST_CASE("clicking another piece selects it instead") {
    Board board;
    board.click(Square::G1);
    board.click(Square::B1);
    board.click(Square::F3); // Not reachable from b1.
    CHECK(board.last.empty());
    board.click(Square::B1);
    board.click(Square::C3);
    CHECK(board.last == "Nc3");
}

TEST_CASE("a second click or Esc deselects") {
    Board board;
    SUBCASE("second click") {
        board.click(Square::E2);
        board.click(Square::E2);
    }
    SUBCASE("Esc") {
        board.click(Square::E2);
        board.session.tap(ImGuiKey_Escape);
    }
    SUBCASE("Esc while dragging") {
        board.session.press(board.at(Square::E2));
        board.session.tap(ImGuiKey_Escape);
        board.session.release(board.at(Square::E4));
    }
    board.click(Square::E4);
    CHECK(board.last.empty());
}

TEST_CASE("a piece dropped where it cannot go stays selected") {
    Board board;
    SUBCASE("on an illegal square") {
        board.drag(Square::E2, Square::E5);
    }
    SUBCASE("outside the board") {
        board.session.drag(board.at(Square::E2), {5.0F, 5.0F});
    }
    CHECK(board.last.empty());
    board.click(Square::E4);
    CHECK(board.last == "e4");
}

TEST_CASE("only the side to move moves, and only when allowed") {
    Board board;
    board.drag(Square::E7, Square::E5);
    CHECK(board.last.empty());
    board.movable = false;
    board.drag(Square::E2, Square::E4);
    CHECK(board.last.empty());
}

TEST_CASE("a flipped board") {
    Board board;
    board.view.flip();
    CHECK(board.view.bottom() == Color::Black);
    board.drag(Square::D2, Square::D4);
    CHECK(board.last == "d4");
}

TEST_CASE("castling") {
    Board board{"r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1"};
    board.drag(Square::E1, Square::G1);
    CHECK(board.last == "O-O");
    board.click(Square::E8);
    board.click(Square::C8);
    CHECK(board.last == "O-O-O");
}

TEST_CASE("en passant") {
    Board board{"4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1"};
    board.drag(Square::E5, Square::D6);
    CHECK(board.last == "exd6");
}

TEST_CASE("promotion asks for the piece") {
    Board board{"1r2k3/P7/8/8/8/8/p7/4K3 w - - 0 1"};
    SUBCASE("queen, next to the pawn's square") {
        board.drag(Square::A7, Square::A8);
        CHECK(board.last.empty());
        board.click(Square::A8);
        CHECK(board.last == "a8=Q");
    }
    SUBCASE("knight, by clicking and capturing") {
        board.click(Square::A7);
        board.click(Square::B8);
        board.click(Square::B7);
        CHECK(board.last == "axb8=N");
    }
    SUBCASE("rook and bishop, downwards from the last rank") {
        board.drag(Square::A7, Square::A8);
        board.click(Square::A6);
        CHECK(board.last == "a8=R");
    }
    SUBCASE("cancelled, then black promotes upwards") {
        board.drag(Square::A7, Square::A8);
        board.click(Square::E4);
        CHECK(board.last.empty());
        board.drag(Square::E1, Square::F1);
        CHECK(board.last == "Kf1");
        board.drag(Square::A2, Square::A1);
        board.click(Square::A4);
        CHECK(board.last == "a1=B");
    }
    SUBCASE("cancelled with Esc") {
        board.drag(Square::A7, Square::A8);
        board.session.tap(ImGuiKey_Escape);
        board.click(Square::A8);
        CHECK(board.last.empty());
    }
}

TEST_CASE("pieces slide after a change, not after being dropped by hand") {
    Board board;
    CHECK_FALSE(board.view.animating());
    board.click(Square::E2);
    board.session.press(board.at(Square::E4));
    board.session.draw();
    CHECK(board.view.animating());
    board.session.draw(0.2F);
    CHECK_FALSE(board.view.animating());
}
