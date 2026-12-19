#include "engine/strength.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <thread>

namespace theia::engine {
namespace {

using namespace std::chrono_literals;

constexpr std::array<Level, 7> kLevels = {{
    {"Club", 1400, 500ms},
    {"Club+", 1600, 500ms},
    {"Strong", 1800, 500ms},
    {"Expert", 2000, 500ms},
    {"Candidate Master", 2300, 500ms},
    {"Master", 2700, 500ms},
    {"Maximum", std::nullopt, 2s},
}};

/// Two threads stay free for the window and everything else the computer does.
unsigned fullStrengthThreads() {
    return std::max(std::thread::hardware_concurrency(), 3U) - 2U;
}

} // namespace

std::span<const Level> levels() noexcept {
    return kLevels;
}

void applyLevel(UciEngine& engine, const Level& level) {
    const bool limited = level.elo.has_value();
    engine.setOption("Threads", std::to_string(limited ? 1U : fullStrengthThreads()));
    engine.setOption("Hash", limited ? "16" : "256");
    engine.setOption("UCI_LimitStrength", limited ? "true" : "false");
    if (limited) {
        engine.setOption("UCI_Elo", std::to_string(*level.elo));
    }
}

} // namespace theia::engine
