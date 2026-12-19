#pragma once

#include <imgui.h>

#include <expected>
#include <filesystem>
#include <string>

namespace theia::ui {

/// The app's fonts. ImGui owns them and rasterises each at whatever size it is used.
struct Fonts {
    ImFont* regular;  ///< The default font.
    ImFont* semibold; ///< For titles and names.
};

/// Loads the fonts from `folder` into the current ImGui context.
[[nodiscard]] std::expected<Fonts, std::string> loadFonts(const std::filesystem::path& folder);

} // namespace theia::ui
