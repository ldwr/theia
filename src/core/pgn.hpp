#pragma once

#include "core/game.hpp"
#include "core/parse_error.hpp"

#include <expected>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace theia::core {

struct PgnTag {
    std::string name;
    std::string value;
};

struct PgnGame {
    std::vector<PgnTag> tags; ///< In file order.
    Game game;
};

/// Reads the first game in `text`. Comments, variations and annotation glyphs are skipped; moves
/// are read as lenient SAN. The game keeps playing past threefold repetition and the fifty-move
/// rule, as recorded games often do (see DrawClaims).
[[nodiscard]] std::expected<PgnGame, ParseError> readPgn(std::string_view text);

/// Writes `game` as PGN in export format. The Seven Tag Roster comes first, filled from `tags`
/// or with "?" where missing; Result, SetUp and FEN always come from the game itself.
[[nodiscard]] std::string writePgn(const Game& game, std::span<const PgnTag> tags = {});

} // namespace theia::core
