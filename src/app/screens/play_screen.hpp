#pragma once

#include "app/match.hpp"
#include "app/screens/play_layout.hpp"
#include "core/types.hpp"
#include "ui/audio.hpp"
#include "ui/board_view.hpp"
#include "ui/fonts.hpp"
#include "ui/piece_atlas.hpp"
#include "ui/widgets/score_sheet.hpp"
#include "ui/window.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

namespace theia::app {

/// The sound for the move just played in `game`, or for its end.
[[nodiscard]] ui::Sound soundFor(const core::Game& game) noexcept;

/// The screen on which the user plays against the engine.
class PlayScreen {
public:
    PlayScreen(Match match, ui::PieceArt art, ui::Fonts fonts,
               std::function<void(ui::Sound)> playSound);

    /// Draws the screen over the whole window. Call once per frame.
    [[nodiscard]] ui::NextFrame draw();

    [[nodiscard]] const Match& match() const noexcept { return match_; }

private:
    enum class Side : std::uint8_t { White, Random, Black };

    /// What the user has chosen in the new game dialog.
    struct Setup {
        Side side = Side::White;
        std::size_t level = 0; ///< Index into engine::levels().
    };

    void followGame();
    void showLatest();
    void handleKeys();

    void drawBoard(const PlayLayout& layout);
    void drawPanel(const PlayLayout& layout);
    void drawPlayer(core::Color side);
    void drawNavigation();
    void drawStatus();
    void drawActions();

    void drawNewGameDialog();
    void drawResignDialog();
    void drawNotice();

    void startGame();
    void openGame();
    void saveGame();
    void notify(std::string message);

    [[nodiscard]] std::size_t latest() const noexcept { return match_.game().moves().size(); }

    Match match_;
    ui::PieceArt art_;
    ui::Fonts fonts_;
    std::function<void(ui::Sound)> playSound_;

    ui::BoardView board_;
    ui::PieceAtlas boardPieces_;
    ui::PieceAtlas smallPieces_;
    ui::ScoreSheet scoreSheet_;

    std::size_t shownPly_ = 0; // The position on the board: 0 is the start of the game.

    // The game as of the last frame, to notice what happened since.
    std::size_t knownPlies_ = 0;
    bool knownOver_ = false;

    Setup setup_;
    const char* dialogToOpen_; // Opened at the end of the frame; null for none.
    std::string notice_;
};

} // namespace theia::app
