#include "core/attacks.hpp"

#include "core/bitboard.hpp"
#include "core/types.hpp"

#include <immintrin.h>

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <span>

namespace theia::core::detail {
namespace {

constexpr std::array kRookDirections = {Direction::North, Direction::South, Direction::East,
                                        Direction::West};
constexpr std::array kBishopDirections = {Direction::NorthEast, Direction::NorthWest,
                                          Direction::SouthEast, Direction::SouthWest};
constexpr std::array kAllDirections = {
    Direction::North,     Direction::South,     Direction::East,      Direction::West,
    Direction::NorthEast, Direction::NorthWest, Direction::SouthEast, Direction::SouthWest};

/// Squares reached by sliding from `from` along each direction, up to and including the first
/// occupied square.
Bitboard slide(Square from, std::span<const Direction> directions, Bitboard occupied) noexcept {
    Bitboard attacks = 0;
    for (const Direction direction : directions) {
        Bitboard ray = bitboardOf(from);
        while ((ray = shift(ray, direction)) != 0) {
            attacks |= ray;
            if ((ray & occupied) != 0) {
                break;
            }
        }
    }
    return attacks;
}

/// Squares whose occupancy changes a slider's attacks from `from`: its empty-board rays minus the
/// final square of each ray, since a blocker there changes nothing.
Bitboard blockerMask(Square from, std::span<const Direction> directions) noexcept {
    const Bitboard edges = ((kRank1 | kRank8) & ~bitboardOf(rankOf(from))) |
                           ((kFileA | kFileH) & ~bitboardOf(fileOf(from)));
    return slide(from, directions, 0) & ~edges;
}

/// Fills one slider's slots and its part of the shared table. Returns the next free offset.
std::uint32_t fillSlider(std::array<AttackTables::SliderSlot, kSquareCount>& slots,
                         std::span<Bitboard> table, std::uint32_t offset,
                         std::span<const Direction> directions) noexcept {
    for (std::size_t index = 0; index < kSquareCount; ++index) {
        const auto from = static_cast<Square>(index);
        const Bitboard mask = blockerMask(from, directions);
        slots[index] = {.mask = mask, .offset = offset};
        // pdep enumerates every subset of the mask in pext order, so entry i is the attack set
        // for the blockers whose pext is i.
        const std::uint64_t subsets = std::uint64_t{1} << popcount(mask);
        for (std::uint64_t i = 0; i < subsets; ++i) {
            table[offset + i] = slide(from, directions, _pdep_u64(i, mask));
        }
        offset += static_cast<std::uint32_t>(subsets);
    }
    return offset;
}

Bitboard knightJumps(Bitboard from) noexcept {
    using enum Direction;
    const Bitboard north = shift(shift(from, North), North);
    const Bitboard south = shift(shift(from, South), South);
    const Bitboard east = shift(shift(from, East), East);
    const Bitboard west = shift(shift(from, West), West);
    return shift(north, East) | shift(north, West) | shift(south, East) | shift(south, West) |
           shift(east, North) | shift(east, South) | shift(west, North) | shift(west, South);
}

} // namespace

AttackTables::AttackTables() noexcept {
    for (std::size_t index = 0; index < kSquareCount; ++index) {
        const auto square = static_cast<Square>(index);
        const Bitboard from = bitboardOf(square);

        pawn[toIndex(Color::White)][index] = pawnAttacks(Color::White, from);
        pawn[toIndex(Color::Black)][index] = pawnAttacks(Color::Black, from);
        knight[index] = knightJumps(from);
        for (const Direction direction : kAllDirections) {
            king[index] |= shift(from, direction);
        }

        for (std::size_t to = 0; to < kSquareCount; ++to) {
            path[index][to] = Bitboard{1} << to;
        }
        for (const Direction direction : kAllDirections) {
            Bitboard ray = 0;
            Bitboard step = from;
            while ((step = shift(step, direction)) != 0) {
                ray |= step;
                path[index][toIndex(lowestSquare(step))] = ray;
            }
        }
    }

    const std::uint32_t bishopStart = fillSlider(rook, sliders, 0, kRookDirections);
    [[maybe_unused]] const std::uint32_t end =
        fillSlider(bishop, sliders, bishopStart, kBishopDirections);
    assert(bishopStart == kRookEntries && end == kRookEntries + kBishopEntries);
}

const AttackTables kAttacks;

} // namespace theia::core::detail
