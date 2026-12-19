#pragma once

#include <imgui.h>

namespace theia::app {

/// Where the parts of the play screen go, in pixels.
struct PlayLayout {
    ImVec2 board; ///< Top left corner.
    int squareSize;
    ImVec2 panel; ///< Top left corner.
    ImVec2 panelSize;
};

/// Fits the board and the side panel into a window of the given size. The panel goes next to the
/// board or below it, whichever leaves more room for the board. `fontSize` sets the scale.
[[nodiscard]] PlayLayout layOutPlayScreen(ImVec2 window, float fontSize) noexcept;

} // namespace theia::app
