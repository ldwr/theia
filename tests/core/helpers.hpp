#pragma once

#include "core/game.hpp"
#include "core/notation.hpp"
#include "core/position.hpp"

#include <doctest/doctest.h>

#include <initializer_list>
#include <string_view>

namespace theia::core::test {

/// The position for `fen`, failing the test if it does not parse.
inline Position fromFen(std::string_view fen, Validation validation = Validation::Strict) {
    const auto parsed = Position::fromFen(fen, validation);
    REQUIRE_MESSAGE(parsed.has_value(), fen);
    return *parsed;
}

/// `start` after the given SAN moves, failing the test if any is illegal.
inline Position afterMoves(Position start, std::initializer_list<std::string_view> moves) {
    for (const std::string_view san : moves) {
        const auto move = parseSan(start, san);
        REQUIRE_MESSAGE(move.has_value(), san);
        start = start.after(*move);
    }
    return start;
}

/// Plays the given SAN moves in `game`, failing the test if any is refused.
inline void play(Game& game, std::initializer_list<std::string_view> moves) {
    for (const std::string_view san : moves) {
        const auto move = parseSan(game.position(), san);
        REQUIRE_MESSAGE(move.has_value(), san);
        REQUIRE_MESSAGE(game.play(*move), san);
    }
}

} // namespace theia::core::test
