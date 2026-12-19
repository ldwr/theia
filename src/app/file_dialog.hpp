#pragma once

#include <filesystem>
#include <optional>
#include <string_view>

namespace theia::app {

/// Asks the user for a PGN file to open; empty if they cancel. Blocks until they answer.
[[nodiscard]] std::optional<std::filesystem::path> askForPgnToOpen();

/// Asks the user where to save a PGN file, proposing `name`; empty if they cancel. Blocks until
/// they answer.
[[nodiscard]] std::optional<std::filesystem::path> askWhereToSavePgn(std::wstring_view name);

} // namespace theia::app
