#pragma once

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace theia::core {

/// An enum value as an array index.
template <typename Enum>
[[nodiscard]] constexpr std::size_t toIndex(Enum value) noexcept {
    return static_cast<std::size_t>(std::to_underlying(value));
}

// Colours ----------------------------------------------------------------------------------------

enum class Color : std::uint8_t { White, Black };
inline constexpr std::size_t kColorCount = 2;

[[nodiscard]] constexpr Color operator~(Color color) noexcept {
    return color == Color::White ? Color::Black : Color::White;
}

// Pieces -----------------------------------------------------------------------------------------

enum class PieceType : std::uint8_t { Pawn, Knight, Bishop, Rook, Queen, King };
inline constexpr std::size_t kPieceTypeCount = 6;

/// A coloured piece. White pieces are 0-5 and Black pieces 6-11, each in PieceType order.
enum class Piece : std::uint8_t {
    WhitePawn,
    WhiteKnight,
    WhiteBishop,
    WhiteRook,
    WhiteQueen,
    WhiteKing,
    BlackPawn,
    BlackKnight,
    BlackBishop,
    BlackRook,
    BlackQueen,
    BlackKing,
    None,
};
inline constexpr std::size_t kPieceCount = 12;

[[nodiscard]] constexpr Piece makePiece(Color color, PieceType type) noexcept {
    return static_cast<Piece>(toIndex(color) * kPieceTypeCount + toIndex(type));
}

[[nodiscard]] constexpr Color colorOf(Piece piece) noexcept {
    assert(piece != Piece::None);
    return toIndex(piece) < kPieceTypeCount ? Color::White : Color::Black;
}

[[nodiscard]] constexpr PieceType typeOf(Piece piece) noexcept {
    assert(piece != Piece::None);
    return static_cast<PieceType>(toIndex(piece) % kPieceTypeCount);
}

// Squares ----------------------------------------------------------------------------------------

enum class File : std::uint8_t { A, B, C, D, E, F, G, H };
enum class Rank : std::uint8_t { One, Two, Three, Four, Five, Six, Seven, Eight };

// clang-format off
/// Square 0 is a1, 7 is h1 and 63 is h8.
enum class Square : std::uint8_t {
    A1, B1, C1, D1, E1, F1, G1, H1,
    A2, B2, C2, D2, E2, F2, G2, H2,
    A3, B3, C3, D3, E3, F3, G3, H3,
    A4, B4, C4, D4, E4, F4, G4, H4,
    A5, B5, C5, D5, E5, F5, G5, H5,
    A6, B6, C6, D6, E6, F6, G6, H6,
    A7, B7, C7, D7, E7, F7, G7, H7,
    A8, B8, C8, D8, E8, F8, G8, H8,
    None,
};
// clang-format on
inline constexpr std::size_t kSquareCount = 64;

[[nodiscard]] constexpr Square makeSquare(File file, Rank rank) noexcept {
    return static_cast<Square>(toIndex(rank) * 8 + toIndex(file));
}

[[nodiscard]] constexpr File fileOf(Square square) noexcept {
    return static_cast<File>(toIndex(square) % 8);
}

[[nodiscard]] constexpr Rank rankOf(Square square) noexcept {
    return static_cast<Rank>(toIndex(square) / 8);
}

/// `rank` as seen from `color`'s side of the board: both sides' pawns start on Rank::Two.
[[nodiscard]] constexpr Rank relativeRank(Color color, Rank rank) noexcept {
    return color == Color::White ? rank : static_cast<Rank>(7 - toIndex(rank));
}

/// `square` as seen from `color`'s side: White's e1 is Black's e8.
[[nodiscard]] constexpr Square relativeSquare(Color color, Square square) noexcept {
    return color == Color::White ? square : static_cast<Square>(toIndex(square) ^ 56U);
}

// Directions -------------------------------------------------------------------------------------

/// A one-square step, as the change in square index.
enum class Direction : std::int8_t {
    North = 8,
    South = -8,
    East = 1,
    West = -1,
    NorthEast = 9,
    NorthWest = 7,
    SouthEast = -7,
    SouthWest = -9,
};

/// The direction `color`'s pawns move in.
[[nodiscard]] constexpr Direction forward(Color color) noexcept {
    return color == Color::White ? Direction::North : Direction::South;
}

/// One step from `square`. The caller guarantees that the step stays on the board.
[[nodiscard]] constexpr Square operator+(Square square, Direction direction) noexcept {
    return static_cast<Square>(std::to_underlying(square) + std::to_underlying(direction));
}

[[nodiscard]] constexpr Square operator-(Square square, Direction direction) noexcept {
    return static_cast<Square>(std::to_underlying(square) - std::to_underlying(direction));
}

// Castling rights --------------------------------------------------------------------------------

/// A set of castling rights (bit flags).
enum class CastlingRights : std::uint8_t {
    None = 0,
    WhiteKingside = 1,
    WhiteQueenside = 2,
    BlackKingside = 4,
    BlackQueenside = 8,
    White = WhiteKingside | WhiteQueenside,
    Black = BlackKingside | BlackQueenside,
    All = White | Black,
};
inline constexpr std::size_t kCastlingRightsCount = 16;

[[nodiscard]] constexpr CastlingRights operator|(CastlingRights a, CastlingRights b) noexcept {
    return static_cast<CastlingRights>(std::to_underlying(a) | std::to_underlying(b));
}

[[nodiscard]] constexpr CastlingRights operator&(CastlingRights a, CastlingRights b) noexcept {
    return static_cast<CastlingRights>(std::to_underlying(a) & std::to_underlying(b));
}

[[nodiscard]] constexpr CastlingRights operator~(CastlingRights rights) noexcept {
    return static_cast<CastlingRights>(~std::to_underlying(rights) &
                                       std::to_underlying(CastlingRights::All));
}

/// Whether `rights` include any of `flags`.
[[nodiscard]] constexpr bool has(CastlingRights rights, CastlingRights flags) noexcept {
    return (rights & flags) != CastlingRights::None;
}

} // namespace theia::core
