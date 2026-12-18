#pragma once

#include "core/move.hpp"
#include "core/parse_error.hpp"
#include "core/position.hpp"
#include "core/types.hpp"

#include <expected>
#include <optional>
#include <string>
#include <string_view>

namespace theia::core {

/// "e4" for Square::E4.
[[nodiscard]] std::string squareName(Square square);
[[nodiscard]] std::optional<Square> parseSquare(std::string_view text) noexcept;

/// Long algebraic notation as UCI engines use it: "e2e4", "e7e8q", castling as "e1g1".
[[nodiscard]] std::string toUci(Move move);
/// Reads a UCI move and checks that it is legal in `position`.
[[nodiscard]] std::expected<Move, ParseError> parseUci(const Position& position,
                                                       std::string_view text);

/// Standard algebraic notation, as players write it: "Nf3", "exd5", "O-O", "e8=Q+", "Qxf7#".
/// `move` must be legal in `position`.
[[nodiscard]] std::string toSan(const Position& position, Move move);

/// Reads SAN leniently: castling with zeros ("0-0"), a missing or wrong check sign, promotion
/// without '=' ("e8Q"), annotations ("e4!?"), long algebraic ("Ng1-f3") and UCI ("g1f3") are all
/// accepted. Fails if the move is illegal or ambiguous.
[[nodiscard]] std::expected<Move, ParseError> parseSan(const Position& position,
                                                       std::string_view text);

} // namespace theia::core
