#include "app/match.hpp"
#include "app/opponent.hpp"
#include "app/screens/play_screen.hpp"
#include "ui/audio.hpp"
#include "ui/fonts.hpp"
#include "ui/piece_atlas.hpp"
#include "ui/window.hpp"

#include <windows.h>

#include <cstdio>
#include <exception>
#include <expected>
#include <filesystem>
#include <string>
#include <utility>

using namespace theia;

namespace {

/// Optimised builds have no console, so a fatal error also gets a message box.
void reportFatalError(const char* message) {
    std::fprintf(stderr, "theia: %s\n", message);
    MessageBoxA(nullptr, message, "Theia", MB_OK | MB_ICONERROR);
}

/// The folder of theia.exe, which also holds the assets and the engine.
std::filesystem::path programFolder() {
    constexpr DWORD kMaxLength = 32768; // Windows' limit for any path.
    std::wstring path(kMaxLength, L'\0');
    path.resize(GetModuleFileNameW(nullptr, path.data(), kMaxLength));
    return std::filesystem::path{path}.parent_path();
}

std::expected<void, std::string> runApp() {
    const std::filesystem::path folder = programFolder();
    const std::filesystem::path assets = folder / "assets";

    auto window = ui::Window::create(
        {.title = "Theia", .width = 1280, .height = 800, .minWidth = 480, .minHeight = 400});
    if (!window) {
        return std::unexpected(std::move(window.error()));
    }
    const auto fonts = ui::loadFonts(assets / "fonts");
    if (!fonts) {
        return std::unexpected(fonts.error());
    }
    auto pieces = ui::PieceArt::load(assets / "pieces" / "cburnett");
    if (!pieces) {
        return std::unexpected(std::move(pieces.error()));
    }
    ui::Audio audio{assets / "sounds"};

    app::PlayScreen screen{
        app::Match{app::Opponent{folder / "stockfish.exe", ui::Window::wake}},
        std::move(*pieces),
        *fonts,
        [&audio](ui::Sound sound) { audio.play(sound); },
    };
    window->run([&screen] { return screen.draw(); });
    return {};
}

} // namespace

int main() {
    try {
        if (const auto finished = runApp(); !finished) {
            reportFatalError(finished.error().c_str());
            return 1;
        }
        return 0;
    } catch (const std::exception& error) {
        reportFatalError(error.what());
        return 1;
    }
}
