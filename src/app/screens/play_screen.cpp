#include "app/screens/play_screen.hpp"

#include "app/file_dialog.hpp"
#include "core/pgn.hpp"
#include "engine/strength.hpp"
#include "ui/theme.hpp"
#include "ui/widgets/material.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <random>
#include <span>
#include <string_view>
#include <utility>

namespace theia::app {

using core::Color;

namespace {

constexpr const char* kNewGameDialog = "New game";
constexpr const char* kResignDialog = "Resign?";
constexpr const char* kNoticeDialog = "Theia";

void showText(std::string_view text) {
    ImGui::TextUnformatted(text.data(), text.data() + text.size());
}

/// The width of one of `count` equal items that fill a row.
float columnWidth(int count) {
    const float gaps = ImGui::GetStyle().ItemSpacing.x * static_cast<float>(count - 1);
    return std::floor((ImGui::GetContentRegionAvail().x - gaps) / static_cast<float>(count));
}

bool button(const char* label, float width, bool enabled = true) {
    ImGui::BeginDisabled(!enabled);
    const bool pressed = ImGui::Button(label, {width, 0.0F});
    ImGui::EndDisabled();
    return pressed;
}

/// The button a dialog recommends; Enter presses it too.
bool primaryButton(const char* label, float width) {
    ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Header));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_HeaderActive));
    const bool pressed = ImGui::Button(label, {width, 0.0F});
    ImGui::PopStyleColor(2);
    return pressed || ImGui::IsKeyPressed(ImGuiKey_Enter, false);
}

/// One of several buttons of which one is chosen.
bool choiceButton(const char* label, float width, bool chosen) {
    ImGui::PushStyleColor(ImGuiCol_Button,
                          ImGui::GetStyleColorVec4(chosen ? ImGuiCol_Header : ImGuiCol_Button));
    const bool pressed = ImGui::Button(label, {width, 0.0F});
    ImGui::PopStyleColor();
    return pressed;
}

/// Begins a dialog in the middle of the window and returns whether it is open; only then call
/// ImGui::EndPopup(). Esc closes it.
bool beginDialog(const char* name) {
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, {0.5F, 0.5F});
    ImGui::SetNextWindowSize({22.0F * ImGui::GetFontSize(), 0.0F}); // As high as its contents.
    const bool open =
        ImGui::BeginPopupModal(name, nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove);
    if (open && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        ImGui::CloseCurrentPopup();
    }
    return open;
}

Color randomSide() {
    return std::random_device{}() % 2 == 0 ? Color::White : Color::Black;
}

} // namespace

ui::Sound soundFor(const core::Game& game) noexcept {
    if (game.isOver()) {
        return ui::Sound::GameEnd;
    }
    if (game.position().inCheck()) {
        return ui::Sound::Check;
    }
    return game.moves().back().isCapture() ? ui::Sound::Capture : ui::Sound::Move;
}

PlayScreen::PlayScreen(Match match, ui::PieceArt art, ui::Fonts fonts,
                       std::function<void(ui::Sound)> playSound)
    : match_(std::move(match)), art_(std::move(art)), fonts_(fonts),
      playSound_(std::move(playSound)), dialogToOpen_(kNewGameDialog) {}

ui::NextFrame PlayScreen::draw() {
    match_.update();
    followGame();

    const ImGuiViewport& viewport = *ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport.WorkPos);
    ImGui::SetNextWindowSize(viewport.WorkSize);
    constexpr ImGuiWindowFlags kFlags =
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground |
        ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse;
    ImGui::Begin("play", nullptr, kFlags);
    if (!ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) {
        handleKeys();
    }
    const PlayLayout layout = layOutPlayScreen(viewport.WorkSize, ImGui::GetFontSize());
    drawBoard(layout);
    drawPanel(layout);

    if (dialogToOpen_ != nullptr) {
        ImGui::OpenPopup(std::exchange(dialogToOpen_, nullptr));
    }
    drawNewGameDialog();
    drawResignDialog();
    drawNotice();
    ImGui::End();

    return board_.animating() ? ui::NextFrame::Immediately : ui::NextFrame::OnEvent;
}

/// Reacts to what happened in the game since the last frame.
void PlayScreen::followGame() {
    const core::Game& game = match_.game();
    if (latest() > knownPlies_ || (game.isOver() && !knownOver_)) {
        playSound_(soundFor(game));
    }
    if (latest() != knownPlies_) {
        shownPly_ = latest();
    }
    knownPlies_ = latest();
    knownOver_ = game.isOver();
}

/// Shows the end of a game that has just replaced another one, from the user's side.
void PlayScreen::showLatest() {
    shownPly_ = latest();
    knownPlies_ = latest();
    knownOver_ = match_.game().isOver();
    board_.setBottom(match_.player());
}

void PlayScreen::handleKeys() {
    if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow) && shownPly_ > 0) {
        --shownPly_;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_RightArrow) && shownPly_ < latest()) {
        ++shownPly_;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Home)) {
        shownPly_ = 0;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_End)) {
        shownPly_ = latest();
    }
    if (ImGui::IsKeyPressed(ImGuiKey_F, false)) {
        board_.flip();
    }
}

void PlayScreen::drawBoard(const PlayLayout& layout) {
    const core::Game& game = match_.game();
    boardPieces_.fit(art_, layout.squareSize);
    const ui::BoardScene scene{
        .position = game.positions()[shownPly_],
        .lastMove = shownPly_ > 0 ? game.moves()[shownPly_ - 1] : core::Move::none(),
        .movable = shownPly_ == latest() && match_.playerToMove(),
    };
    if (const auto move = board_.draw(scene, boardPieces_, layout.board, layout.squareSize)) {
        match_.play(*move);
    }
}

// Side panel -------------------------------------------------------------------------------------

void PlayScreen::drawPanel(const PlayLayout& layout) {
    smallPieces_.fit(art_, static_cast<int>(1.4F * ImGui::GetFontSize()));

    ImGui::SetCursorScreenPos(layout.panel);
    ImGui::BeginChild("panel", layout.panelSize, ImGuiChildFlags_None,
                      ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar);
    // As on the board, the side at the top comes first.
    drawPlayer(~board_.bottom());

    // The score sheet takes the height that everything below it leaves.
    const float gap = ImGui::GetStyle().ItemSpacing.y;
    const float playerHeight =
        ImGui::GetTextLineHeight() + gap + static_cast<float>(smallPieces_.size());
    const float statusHeight = 2 * ImGui::GetTextLineHeight();
    const float buttonsHeight = 3 * ImGui::GetFrameHeight() + 2 * gap; // With the navigation row.
    const float below = buttonsHeight + statusHeight + playerHeight + 3 * gap;
    const float sheetHeight = std::max(ImGui::GetContentRegionAvail().y - below, 1.0F);
    if (const auto ply = scoreSheet_.draw(match_.game(), shownPly_, {0.0F, sheetHeight})) {
        shownPly_ = *ply;
    }
    drawNavigation();

    const float statusTop = ImGui::GetCursorPosY();
    drawStatus();
    ImGui::SetCursorPosY(statusTop + statusHeight + gap);

    drawActions();
    drawPlayer(board_.bottom());
    ImGui::EndChild();
}

/// A player's name and what they have captured.
void PlayScreen::drawPlayer(Color side) {
    ImGui::PushFont(fonts_.semibold, 0.0F);
    showText(match_.name(side));
    ImGui::PopFont();
    if (side != match_.player() && match_.opponent().thinking()) {
        ImGui::SameLine();
        ImGui::TextDisabled("thinking…");
    }
    ui::drawMaterial(side, match_.game(), shownPly_, smallPieces_);
}

void PlayScreen::drawNavigation() {
    const float width = columnWidth(5);
    const bool atStart = shownPly_ == 0;
    const bool atEnd = shownPly_ == latest();
    if (button("«", width, !atStart)) {
        shownPly_ = 0;
    }
    ImGui::SetItemTooltip("First position (Home)");
    ImGui::SameLine();
    if (button("‹", width, !atStart)) {
        --shownPly_;
    }
    ImGui::SetItemTooltip("Back one move (Left arrow)");
    ImGui::SameLine();
    if (button("›", width, !atEnd)) {
        ++shownPly_;
    }
    ImGui::SetItemTooltip("Forward one move (Right arrow)");
    ImGui::SameLine();
    if (button("»", width, !atEnd)) {
        shownPly_ = latest();
    }
    ImGui::SetItemTooltip("Latest position (End)");
    ImGui::SameLine();
    if (button("Flip", width)) {
        board_.flip();
    }
    ImGui::SetItemTooltip("Turn the board around (F)");
}

/// What is going on, in one or two lines.
void PlayScreen::drawStatus() {
    const core::Game& game = match_.game();
    ImGui::PushTextWrapPos(0.0F);
    if (const std::string& problem = match_.opponent().problem(); !problem.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, ui::theme::kError);
        showText(problem);
        ImGui::PopStyleColor();
        if (ImGui::SmallButton("Try again")) {
            match_.retry();
        }
    } else if (shownPly_ != latest()) {
        ImGui::TextDisabled("An earlier position. Press » to return to the game.");
    } else if (game.isOver()) {
        ImGui::PushFont(fonts_.semibold, 0.0F);
        ImGui::PushStyleColor(ImGuiCol_Text, ui::theme::kAccentText);
        showText(core::describe(game.outcome()));
        ImGui::PopStyleColor();
        ImGui::PopFont();
    } else if (match_.playerToMove()) {
        showText(game.position().inCheck() ? "You are in check." : "Your move.");
    } else {
        ImGui::TextDisabled("Waiting for the opponent's move.");
    }
    ImGui::PopTextWrapPos();
}

void PlayScreen::drawActions() {
    const float width = columnWidth(3);
    if (button("New game", width)) {
        dialogToOpen_ = kNewGameDialog;
    }
    ImGui::SameLine();
    if (button("Take back", width, match_.canTakeBack())) {
        match_.takeBack();
    }
    ImGui::SameLine();
    if (button("Resign", width, !match_.game().isOver())) {
        dialogToOpen_ = kResignDialog;
    }

    if (button("Open PGN", width)) {
        openGame();
    }
    ImGui::SameLine();
    if (button("Save PGN", width)) {
        saveGame();
    }
    ImGui::SameLine();
    if (button("Copy FEN", width)) {
        ImGui::SetClipboardText(match_.game().positions()[shownPly_].fen().c_str());
    }
    ImGui::SetItemTooltip("Copy the position on the board");
}

// Dialogs ----------------------------------------------------------------------------------------

void PlayScreen::drawNewGameDialog() {
    if (!beginDialog(kNewGameDialog)) {
        return;
    }
    ImGui::TextDisabled("You play");
    const float sideWidth = columnWidth(3);
    const auto sideButton = [&](const char* label, Side side) {
        if (choiceButton(label, sideWidth, setup_.side == side)) {
            setup_.side = side;
        }
    };
    sideButton("White", Side::White);
    ImGui::SameLine();
    sideButton("Random", Side::Random);
    ImGui::SameLine();
    sideButton("Black", Side::Black);

    ImGui::TextDisabled("Stockfish's strength");
    const std::span<const engine::Level> levels = engine::levels();
    for (std::size_t i = 0; i < levels.size(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        if (ImGui::Selectable("##level", setup_.level == i,
                              ImGuiSelectableFlags_NoAutoClosePopups)) {
            setup_.level = i;
        }
        ImGui::SameLine(ImGui::GetStyle().WindowPadding.x + 0.5F * ImGui::GetFontSize());
        showText(levels[i].name);
        ImGui::SameLine(ImGui::GetWindowWidth() - 4.0F * ImGui::GetFontSize());
        if (const auto elo = levels[i].elo) {
            ImGui::Text("%d", *elo);
        } else {
            ImGui::TextUnformatted("full");
        }
        ImGui::PopID();
    }

    const float buttonWidth = columnWidth(2);
    if (button("Cancel", buttonWidth)) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (primaryButton("Play", buttonWidth)) {
        startGame();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void PlayScreen::drawResignDialog() {
    if (!beginDialog(kResignDialog)) {
        return;
    }
    ImGui::TextUnformatted("Give up and lose this game?");
    const float width = columnWidth(2);
    if (button("Play on", width)) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (primaryButton("Resign", width)) {
        match_.resign();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void PlayScreen::drawNotice() {
    if (!beginDialog(kNoticeDialog)) {
        return;
    }
    ImGui::PushTextWrapPos(0.0F);
    showText(notice_);
    ImGui::PopTextWrapPos();
    if (primaryButton("OK", columnWidth(1))) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

// Actions ----------------------------------------------------------------------------------------

void PlayScreen::startGame() {
    Color player = Color::White;
    if (setup_.side == Side::Black) {
        player = Color::Black;
    } else if (setup_.side == Side::Random) {
        player = randomSide();
    }
    match_.start(player, engine::levels()[setup_.level]);
    showLatest();
}

void PlayScreen::openGame() {
    const auto path = askForPgnToOpen();
    if (!path) {
        return;
    }
    std::ifstream file{*path, std::ios::binary};
    if (!file) {
        notify("The file cannot be read.");
        return;
    }
    auto game = core::readPgn(std::string{std::istreambuf_iterator{file}, {}});
    if (!game) {
        notify(std::move(game.error().message));
        return;
    }
    match_.resume(std::move(*game));
    showLatest();
}

void PlayScreen::saveGame() {
    const auto path = askWhereToSavePgn(L"game.pgn");
    if (!path) {
        return;
    }
    std::ofstream file{*path, std::ios::binary};
    file << match_.pgn();
    if (!file.flush()) {
        notify("The game cannot be saved there.");
    }
}

void PlayScreen::notify(std::string message) {
    notice_ = std::move(message);
    dialogToOpen_ = kNoticeDialog;
}

} // namespace theia::app
