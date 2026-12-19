#pragma once

#include "engine/uci_engine.hpp"

#include <chrono>
#include <optional>
#include <span>
#include <string_view>

namespace theia::engine {

/// A playing strength the user can choose.
struct Level {
    std::string_view name;
    std::optional<int> elo; ///< The rating the engine limits itself to; none for full strength.
    std::chrono::milliseconds moveTime;
};

/// Every level, weakest first.
[[nodiscard]] std::span<const Level> levels() noexcept;

/// Makes `engine` play at `level` from its next search on.
void applyLevel(UciEngine& engine, const Level& level);

} // namespace theia::engine
