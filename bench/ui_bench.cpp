// ui_bench: how long the play screen takes to build a frame and the pieces take to rasterise.
// Nothing is shown, so the graphics driver's share of a frame is not included.

#include "app/screens/play_screen.hpp"
#include "ui/fonts.hpp"
#include "ui/piece_atlas.hpp"
#include "ui/ui_session.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <stdexcept>
#include <utility>
#include <vector>

using namespace theia;

namespace {

/// The median time of `repeats` calls, in microseconds.
template <typename Function>
double medianMicroseconds(int repeats, Function function) {
    using Clock = std::chrono::steady_clock;
    std::vector<double> times;
    for (int i = 0; i < repeats; ++i) {
        const auto start = Clock::now();
        function(i);
        times.push_back(std::chrono::duration<double, std::micro>(Clock::now() - start).count());
    }
    const auto middle = times.begin() + static_cast<std::ptrdiff_t>(times.size() / 2);
    std::ranges::nth_element(times, middle);
    return *middle;
}

ui::PieceArt loadArt(const std::filesystem::path& assets) {
    auto art = ui::PieceArt::load(assets / "pieces" / "cburnett");
    if (!art) {
        throw std::runtime_error(art.error());
    }
    return std::move(*art);
}

void run() {
    const std::filesystem::path assets = THEIA_ASSETS;

    std::printf("Rasterising the pieces\n");
    const ui::PieceArt art = loadArt(assets);
    ui::PieceAtlas atlas;
    for (const int size : {20, 60, 96, 160, 240}) {
        // Alternates between two sizes, as the atlas does nothing for the size it already has.
        const double time = medianMicroseconds(40, [&](int i) { atlas.fit(art, size + i % 2); });
        std::printf("  %3d px  %8.0f us\n", size, time);
    }

    app::PlayScreen* screen = nullptr; // Comes after the session, whose context its fonts need.
    test::UiSession session{{1280.0F, 800.0F}, [&screen] { (void)screen->draw(); }};
    const auto fonts = ui::loadFonts(assets / "fonts");
    if (!fonts) {
        throw std::runtime_error(fonts.error());
    }
    app::PlayScreen playScreen{app::Match{app::Opponent{"stockfish.exe", {}}}, loadArt(assets),
                               *fonts, [](ui::Sound) {}};
    screen = &playScreen;
    const double withDialog = medianMicroseconds(2000, [&session](int) { session.draw(); });
    session.tap(ImGuiKey_Enter);
    const double board = medianMicroseconds(2000, [&session](int) { session.draw(); });
    std::printf("Building a frame\n  new game dialog  %6.1f us\n  board            %6.1f us\n",
                withDialog, board);
}

} // namespace

int main() {
    try {
        run();
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "ui_bench: %s\n", error.what());
        return 1;
    }
}
