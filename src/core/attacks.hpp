#pragma once

#include "core/bitboard.hpp"
#include "core/types.hpp"

#include <immintrin.h>

#include <array>
#include <cstddef>
#include <cstdint>

#ifndef __BMI2__
#error "Theia needs BMI2 (PEXT) for slider attacks: build with -march=native or -march=x86-64-v3."
#endif

namespace theia::core {

namespace detail {

/// Attack lookup tables. Built once, before main(), and read-only afterwards: the only global
/// state in the program.
struct AttackTables {
    /// One square's slice of the shared slider table: attacks are found at
    /// `offset + pext(occupied, mask)`, where `mask` holds the squares that can block.
    struct SliderSlot {
        Bitboard mask;
        std::uint32_t offset;
    };

    static constexpr std::size_t kRookEntries = 102'400;
    static constexpr std::size_t kBishopEntries = 5'248;

    AttackTables() noexcept;

    std::array<std::array<Bitboard, kSquareCount>, kColorCount> pawn{};
    std::array<Bitboard, kSquareCount> knight{};
    std::array<Bitboard, kSquareCount> king{};
    std::array<SliderSlot, kSquareCount> rook{};
    std::array<SliderSlot, kSquareCount> bishop{};
    std::array<Bitboard, kRookEntries + kBishopEntries> sliders{};
    std::array<std::array<Bitboard, kSquareCount>, kSquareCount> path{};
};

extern const AttackTables kAttacks;

[[nodiscard]] inline Bitboard sliderAttacks(const AttackTables::SliderSlot& slot,
                                            Bitboard occupied) noexcept {
    return kAttacks.sliders[slot.offset + _pext_u64(occupied, slot.mask)];
}

} // namespace detail

/// Squares a pawn of `color` on `square` attacks.
[[nodiscard]] inline Bitboard pawnAttacks(Color color, Square square) noexcept {
    return detail::kAttacks.pawn[toIndex(color)][toIndex(square)];
}

/// Squares attacked by all of `color`'s pawns in `pawns`.
[[nodiscard]] constexpr Bitboard pawnAttacks(Color color, Bitboard pawns) noexcept {
    return color == Color::White
               ? shift(pawns, Direction::NorthEast) | shift(pawns, Direction::NorthWest)
               : shift(pawns, Direction::SouthEast) | shift(pawns, Direction::SouthWest);
}

[[nodiscard]] inline Bitboard knightAttacks(Square square) noexcept {
    return detail::kAttacks.knight[toIndex(square)];
}

[[nodiscard]] inline Bitboard kingAttacks(Square square) noexcept {
    return detail::kAttacks.king[toIndex(square)];
}

[[nodiscard]] inline Bitboard bishopAttacks(Square square, Bitboard occupied) noexcept {
    return detail::sliderAttacks(detail::kAttacks.bishop[toIndex(square)], occupied);
}

[[nodiscard]] inline Bitboard rookAttacks(Square square, Bitboard occupied) noexcept {
    return detail::sliderAttacks(detail::kAttacks.rook[toIndex(square)], occupied);
}

[[nodiscard]] inline Bitboard queenAttacks(Square square, Bitboard occupied) noexcept {
    return bishopAttacks(square, occupied) | rookAttacks(square, occupied);
}

/// The squares from `from` (exclusive) to `to` (inclusive) when they share a rank, file or
/// diagonal; otherwise just `to`. Resolving a check means moving to one of these squares.
[[nodiscard]] inline Bitboard pathTo(Square from, Square to) noexcept {
    return detail::kAttacks.path[toIndex(from)][toIndex(to)];
}

} // namespace theia::core
