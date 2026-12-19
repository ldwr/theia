#include "app/screens/play_layout.hpp"
#include "app/screens/play_screen.hpp"
#include "core/movegen.hpp"
#include "core/notation.hpp"
#include "ui/board_geometry.hpp"
#include "ui/ui_session.hpp"
#include "wait.hpp"

#include <doctest/doctest.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <new>
#include <random>
#include <string_view>
#include <utility>
#include <vector>

using namespace theia;
using core::Color;
using core::Square;

namespace {

std::atomic<std::size_t> allocations = 0;

void* countedAllocation(std::size_t size) {
    ++allocations;
    return std::malloc(size); // NOLINT(cppcoreguidelines-no-malloc)
}

} // namespace

// Counts every allocation in this program; the steady-state test needs it.
void* operator new(std::size_t size) {
    if (void* memory = countedAllocation(size)) {
        return memory;
    }
    throw std::bad_alloc{};
}
void operator delete(void* memory) noexcept {
    std::free(memory);
}
void operator delete(void* memory, std::size_t /*size*/) noexcept {
    std::free(memory);
}

namespace {

constexpr ImVec2 kWindow{1280.0F, 800.0F};

/// Makes ImGui count its allocations too. Must come before its context is created.
struct CountedImGui {
    CountedImGui() {
        ImGui::SetAllocatorFunctions(
            [](std::size_t size, void*) { return countedAllocation(size); },
            [](void* memory, void*) { std::free(memory); });
    }
};

/// The whole play screen against the scripted engine.
struct Screen {
    Screen() {
        session.draw();
        session.draw();
        session.tap(ImGuiKey_Enter); // "Play" in the new game dialog: White, weakest level.
        session.draw();
    }

    [[nodiscard]] ImVec2 at(Square square) const {
        const auto layout = app::layOutPlayScreen(ImGui::GetIO().DisplaySize, fontSize);
        return ui::BoardGeometry{layout.board, static_cast<float>(layout.squareSize), bottom}
            .center(square);
    }
    void move(Square from, Square to) { session.drag(at(from), at(to)); }

    void awaitReply() {
        REQUIRE(test::waitUntil([this] {
            session.draw();
            return screen.match().playerToMove() || screen.match().game().isOver();
        }));
        session.draw(); // The frame that shows it.
    }

    static app::PlayScreen makeScreen(std::vector<ui::Sound>& sounds) {
        const std::filesystem::path assets = THEIA_ASSETS;
        const auto fonts = ui::loadFonts(assets / "fonts");
        REQUIRE(fonts);
        auto pieces = ui::PieceArt::load(assets / "pieces" / "cburnett");
        REQUIRE(pieces);
        return app::PlayScreen{app::Match{app::Opponent{THEIA_FAKE_ENGINE, {}}}, std::move(*pieces),
                               *fonts, [&sounds](ui::Sound sound) { sounds.push_back(sound); }};
    }

    CountedImGui counted;
    std::vector<ui::Sound> sounds;
    float fontSize = 0;
    Color bottom = Color::White; ///< Change it together with pressing F.
    ui::NextFrame next = ui::NextFrame::OnEvent;
    test::UiSession session{kWindow, [this] {
                                fontSize = ImGui::GetFontSize();
                                next = screen.draw();
                            }};
    app::PlayScreen screen = makeScreen(sounds);
};

} // namespace

TEST_CASE("playing with the mouse") {
    Screen game;
    game.move(Square::E2, Square::E4);
    REQUIRE(game.screen.match().game().moves().size() == 1);
    game.awaitReply();
    CHECK(game.screen.match().game().moves().size() == 2);
    CHECK(game.sounds.size() == 2);
    CHECK(game.sounds.front() == ui::Sound::Move);

    game.move(Square::D2, Square::D4);
    CHECK(game.screen.match().game().moves().size() == 3);
}

TEST_CASE("whole games with the mouse, in windows of any size") {
    for (const unsigned seed : {1U, 2U, 3U, 4U}) {
        CAPTURE(seed);
        std::mt19937 random{seed};
        const auto below = [&random](std::size_t end) { return random() % end; };
        Screen game;
        const core::Game& played = game.screen.match().game();
        while (!played.isOver()) {
            if (below(8) == 0) {
                ImGui::GetIO().DisplaySize = {480.0F + static_cast<float>(below(1500)),
                                              400.0F + static_cast<float>(below(1100))};
            }
            if (below(8) == 0) {
                game.session.tap(ImGuiKey_F);
                game.bottom = ~game.bottom;
            }
            game.session.draw();

            const std::size_t ply = played.moves().size();
            const core::MoveList moves = core::legalMoves(played.position());
            const core::Move move = moves[below(moves.size())];
            CAPTURE(played.position().fen());
            CAPTURE(core::toUci(move));
            if (below(2) == 0) {
                game.move(move.from(), move.to());
            } else {
                game.session.click(game.at(move.from()));
                game.session.click(game.at(move.to()));
            }
            if (move.isPromotion()) {
                // The picker shows queen, knight, rook and bishop from the last rank downwards.
                constexpr std::array kRanks = {core::Rank::Seven, core::Rank::Five, core::Rank::Six,
                                               core::Rank::Eight};
                const auto piece =
                    core::toIndex(move.promotionPiece()) - core::toIndex(core::PieceType::Knight);
                game.session.click(
                    game.at(core::makeSquare(core::fileOf(move.to()), kRanks[piece])));
            }
            REQUIRE(played.moves().size() > ply);
            REQUIRE(played.moves()[ply] == move);
            game.awaitReply();
        }
        CHECK(game.sounds.back() == ui::Sound::GameEnd);
    }
}

TEST_CASE("looking back at earlier positions") {
    Screen game;
    game.move(Square::E2, Square::E4);
    game.awaitReply();

    game.session.tap(ImGuiKey_Home);
    game.move(Square::D2, Square::D4); // The board shows the past: nothing to move.
    CHECK(game.screen.match().game().moves().size() == 2);
    game.session.tap(ImGuiKey_LeftArrow); // Already at the start.
    game.session.tap(ImGuiKey_RightArrow);
    game.session.tap(ImGuiKey_RightArrow);
    game.session.tap(ImGuiKey_RightArrow); // Already at the end.
    game.move(Square::D2, Square::D4);
    CHECK(game.screen.match().game().moves().size() == 3);
}

TEST_CASE("the dialog keeps the mouse off the board") {
    Screen game;
    game.session.draw();
    const auto layout = app::layOutPlayScreen(kWindow, game.fontSize);
    const float em = game.fontSize;
    // "Resign": the last button of the first action row, above the second row and the player.
    const float rowHeight = em + 2 * ImGui::GetStyle().FramePadding.y;
    const float gap = ImGui::GetStyle().ItemSpacing.y;
    const float playerHeight = em + gap + static_cast<float>(static_cast<int>(1.4F * em));
    const ImVec2 resign{layout.panel.x + layout.panelSize.x - 2 * em,
                        layout.panel.y + layout.panelSize.y - playerHeight - 2 * gap -
                            1.5F * rowHeight};
    game.session.click(resign);
    game.session.draw();
    game.move(Square::E2, Square::E4);
    CHECK(game.screen.match().game().moves().empty());
    game.session.tap(ImGuiKey_Enter);
    CHECK(game.screen.match().game().outcome().termination == core::Termination::Resignation);
    game.session.draw();
    CHECK(game.sounds == std::vector{ui::Sound::GameEnd});
}

TEST_CASE("sounds tell what happened") {
    const auto after = [](std::string_view fen, std::string_view san) {
        core::Game game{core::Position::fromFen(fen).value()};
        REQUIRE(game.play(core::parseSan(game.position(), san).value()));
        return app::soundFor(game);
    };
    constexpr std::string_view kFen = "4k3/8/8/3p4/4P3/8/R7/4K3 w - - 0 1";
    CHECK(after(kFen, "e5") == ui::Sound::Move);
    CHECK(after(kFen, "exd5") == ui::Sound::Capture);
    CHECK(after(kFen, "Ra8+") == ui::Sound::Check);
    CHECK(after("6k1/5ppp/8/8/8/8/8/R3K3 w - - 0 1", "Ra8#") == ui::Sound::GameEnd);
}

TEST_CASE("the layout fits any window") {
    constexpr float kFontSize = 16.0F;
    for (int w = 480; w <= 3840; w += 37) {
        for (int h = 400; h <= 2160; h += 31) {
            const auto width = static_cast<float>(w);
            const auto height = static_cast<float>(h);
            CAPTURE(width);
            CAPTURE(height);
            const auto layout = app::layOutPlayScreen({width, height}, kFontSize);
            const auto side = static_cast<float>(8 * layout.squareSize);
            REQUIRE(layout.squareSize >= 18);
            REQUIRE(layout.board.x >= 0);
            REQUIRE(layout.board.y >= 0);
            REQUIRE(layout.board.x + side <= width);
            REQUIRE(layout.board.y + side <= height);
            REQUIRE(layout.panel.x + layout.panelSize.x <= width);
            REQUIRE(layout.panel.y + layout.panelSize.y <= height);
            const bool apart =
                layout.panel.x >= layout.board.x + side || layout.panel.y >= layout.board.y + side;
            REQUIRE(apart);
        }
    }
}

TEST_CASE("a frame in which nothing happens allocates nothing") {
    Screen game;
    game.move(Square::E2, Square::E4);
    game.awaitReply();
    for (int i = 0; i < 120; ++i) {
        game.session.draw(); // ImGui's buffers reach their final size, and sounds and slides end.
    }
    CHECK(game.next == ui::NextFrame::OnEvent);
    const std::size_t before = allocations;
    CHECK(before > 0); // It does count.
    for (int i = 0; i < 100; ++i) {
        game.session.draw();
    }
    CHECK(allocations == before);
}
