#include "ui/fonts.hpp"

#include <format>

namespace theia::ui {
namespace {

std::expected<ImFont*, std::string> loadFont(const std::filesystem::path& file) {
    const std::u8string path = file.u8string(); // ImGui takes file names in UTF-8.
    const char* name = reinterpret_cast<const char*>(path.c_str());
    ImFontConfig config;
    config.Flags |= ImFontFlags_NoLoadError; // Reported below instead.
    ImFont* font = ImGui::GetIO().Fonts->AddFontFromFileTTF(name, 0.0F, &config);
    if (font == nullptr) {
        return std::unexpected(std::format("Cannot load the font {}.", name));
    }
    return font;
}

} // namespace

std::expected<Fonts, std::string> loadFonts(const std::filesystem::path& folder) {
    const auto regular = loadFont(folder / "Inter-Regular.ttf");
    if (!regular) {
        return std::unexpected(regular.error());
    }
    const auto semibold = loadFont(folder / "Inter-SemiBold.ttf");
    if (!semibold) {
        return std::unexpected(semibold.error());
    }
    return Fonts{.regular = *regular, .semibold = *semibold};
}

} // namespace theia::ui
