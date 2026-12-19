#include "app/screens/play_layout.hpp"

#include <algorithm>
#include <cmath>

namespace theia::app {
namespace {

// In multiples of the font size.
constexpr float kMargin = 1.0F;
constexpr float kMinPanelWidth = 17.0F;
constexpr float kMaxPanelWidth = 24.0F;
constexpr float kMinPanelHeight = 23.0F;

constexpr float kPanelShare = 0.27F; // Of the window's width.

int squareSizeFor(float width, float height) noexcept {
    return std::max(static_cast<int>(std::min(width, height) / 8), 1);
}

} // namespace

PlayLayout layOutPlayScreen(ImVec2 window, float fontSize) noexcept {
    const float margin = std::round(kMargin * fontSize);
    const ImVec2 room{window.x - 2 * margin, window.y - 2 * margin};

    const float panelWidth = std::round(
        std::clamp(kPanelShare * window.x, kMinPanelWidth * fontSize, kMaxPanelWidth * fontSize));
    const float panelHeight = std::round(kMinPanelHeight * fontSize);
    const int besidePanel = squareSizeFor(room.x - margin - panelWidth, room.y);
    const int abovePanel = squareSizeFor(room.x, room.y - margin - panelHeight);

    if (besidePanel >= abovePanel) {
        const auto side = static_cast<float>(8 * besidePanel);
        const float left = std::floor((window.x - side - margin - panelWidth) / 2);
        // Next to a small board the panel may be taller than it.
        const float height = std::min(std::max(side, panelHeight), room.y);
        return {.board = {left, std::floor((window.y - side) / 2)},
                .squareSize = besidePanel,
                .panel = {left + side + margin, std::floor((window.y - height) / 2)},
                .panelSize = {panelWidth, height}};
    }
    const auto side = static_cast<float>(8 * abovePanel);
    const float panelTop = margin + side + margin;
    return {.board = {std::floor((window.x - side) / 2), margin},
            .squareSize = abovePanel,
            .panel = {margin, panelTop},
            .panelSize = {room.x, window.y - margin - panelTop}};
}

} // namespace theia::app
