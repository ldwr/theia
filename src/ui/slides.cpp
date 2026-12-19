#include "ui/slides.hpp"

#include "core/bitboard.hpp"

#include <algorithm>
#include <cstdlib>

namespace theia::ui {
namespace {

using namespace core;

/// In king moves.
int distance(Square a, Square b) noexcept {
    const auto gap = [](std::size_t x, std::size_t y) {
        return std::abs(static_cast<int>(x) - static_cast<int>(y));
    };
    return std::max(gap(toIndex(fileOf(a)), toIndex(fileOf(b))),
                    gap(toIndex(rankOf(a)), toIndex(rankOf(b))));
}

} // namespace

SlideOrigins slidesBetween(const Position& before, const Position& after) noexcept {
    Bitboard left = 0;
    Bitboard arrived = 0;
    for (const Square square : squares(before.occupied() | after.occupied())) {
        if (before.pieceOn(square) != after.pieceOn(square)) {
            left |= before.occupied() & bitboardOf(square);
            arrived |= after.occupied() & bitboardOf(square);
        }
    }

    SlideOrigins origins{};
    origins.fill(Square::None);
    for (const Square to : squares(arrived)) {
        Square& nearest = origins[toIndex(to)];
        for (const Square from : squares(left)) {
            if (before.pieceOn(from) == after.pieceOn(to) &&
                (nearest == Square::None || distance(from, to) < distance(nearest, to))) {
                nearest = from;
            }
        }
        if (nearest != Square::None) {
            left &= ~bitboardOf(nearest);
        }
    }
    return origins;
}

} // namespace theia::ui
