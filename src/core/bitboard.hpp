#pragma once

#include "core/types.hpp"

#include <bit>
#include <cassert>
#include <cstdint>
#include <iterator>
#include <utility>

namespace theia::core {

/// A set of squares: bit n is square n (a1 = bit 0, h8 = bit 63).
using Bitboard = std::uint64_t;

inline constexpr Bitboard kFileA = 0x0101'0101'0101'0101ULL;
inline constexpr Bitboard kFileH = kFileA << 7U;
inline constexpr Bitboard kRank1 = 0xFFULL;
inline constexpr Bitboard kRank8 = kRank1 << 56U;
inline constexpr Bitboard kLightSquares = 0x55AA'55AA'55AA'55AAULL;
inline constexpr Bitboard kDarkSquares = ~kLightSquares;

[[nodiscard]] constexpr Bitboard bitboardOf(Square square) noexcept {
    assert(square != Square::None);
    return Bitboard{1} << toIndex(square);
}

[[nodiscard]] constexpr Bitboard bitboardOf(File file) noexcept {
    return kFileA << toIndex(file);
}

[[nodiscard]] constexpr Bitboard bitboardOf(Rank rank) noexcept {
    return kRank1 << (8 * toIndex(rank));
}

[[nodiscard]] constexpr bool contains(Bitboard set, Square square) noexcept {
    return (set & bitboardOf(square)) != 0;
}

/// Every square of `set` moved one step in `direction`; squares that would leave the board drop
/// out. With a constant direction this compiles to a single shift and mask.
[[nodiscard]] constexpr Bitboard shift(Bitboard set, Direction direction) noexcept {
    switch (direction) {
    case Direction::North:
        return set << 8U;
    case Direction::South:
        return set >> 8U;
    case Direction::East:
        return (set & ~kFileH) << 1U;
    case Direction::West:
        return (set & ~kFileA) >> 1U;
    case Direction::NorthEast:
        return (set & ~kFileH) << 9U;
    case Direction::NorthWest:
        return (set & ~kFileA) << 7U;
    case Direction::SouthEast:
        return (set & ~kFileH) >> 7U;
    case Direction::SouthWest:
        return (set & ~kFileA) >> 9U;
    }
    std::unreachable();
}

[[nodiscard]] constexpr int popcount(Bitboard set) noexcept {
    return std::popcount(set);
}

[[nodiscard]] constexpr bool moreThanOne(Bitboard set) noexcept {
    return (set & (set - 1)) != 0;
}

/// The lowest square in `set`, which must not be empty.
[[nodiscard]] constexpr Square lowestSquare(Bitboard set) noexcept {
    assert(set != 0);
    return static_cast<Square>(std::countr_zero(set));
}

/// Iterates over the squares of a bitboard, lowest first.
class SquareIterator {
public:
    using value_type = Square;
    using difference_type = std::ptrdiff_t;

    constexpr explicit SquareIterator(Bitboard set) noexcept : set_(set) {}

    [[nodiscard]] constexpr Square operator*() const noexcept { return lowestSquare(set_); }

    constexpr SquareIterator& operator++() noexcept {
        set_ &= set_ - 1;
        return *this;
    }

    constexpr SquareIterator operator++(int) noexcept {
        SquareIterator previous = *this;
        ++*this;
        return previous;
    }

    [[nodiscard]] constexpr bool operator==(std::default_sentinel_t /*end*/) const noexcept {
        return set_ == 0;
    }

private:
    Bitboard set_;
};

/// The squares of `set` as a range: `for (Square s : squares(set))`.
class SquareRange {
public:
    constexpr explicit SquareRange(Bitboard set) noexcept : set_(set) {}

    [[nodiscard]] constexpr SquareIterator begin() const noexcept { return SquareIterator{set_}; }
    [[nodiscard]] static constexpr std::default_sentinel_t end() noexcept { return {}; }

private:
    Bitboard set_;
};

[[nodiscard]] constexpr SquareRange squares(Bitboard set) noexcept {
    return SquareRange{set};
}

} // namespace theia::core
