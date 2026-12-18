#include "core/see.hpp"

#include "core/attacks.hpp"
#include "core/bitboard.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

namespace theia::core {
namespace {

int valueOf(PieceType piece) noexcept {
    return kPieceValues[toIndex(piece)];
}

constexpr std::array kCheapestFirst = {PieceType::Pawn, PieceType::Knight, PieceType::Bishop,
                                       PieceType::Rook, PieceType::Queen,  PieceType::King};

} // namespace

int staticExchange(const Position& position, Move move) noexcept {
    const Square target = move.to();
    PieceType onTarget = typeOf(position.pieceOn(move.from()));
    Bitboard occupied = position.occupied() ^ bitboardOf(move.from());

    // gains[n]: material won by the side making capture n, if the exchange ended there.
    std::array<int, 32> gains{};
    if (move.flag() == MoveFlag::EnPassant) {
        gains[0] = valueOf(PieceType::Pawn);
        occupied ^= bitboardOf(makeSquare(fileOf(target), rankOf(move.from())));
    } else if (move.isCapture()) {
        gains[0] = valueOf(typeOf(position.pieceOn(target)));
    }
    if (move.isPromotion()) {
        onTarget = move.promotionPiece();
        gains[0] += valueOf(onTarget) - valueOf(PieceType::Pawn);
    }

    const Bitboard diagonal =
        position.pieces(PieceType::Bishop) | position.pieces(PieceType::Queen);
    const Bitboard orthogonal =
        position.pieces(PieceType::Rook) | position.pieces(PieceType::Queen);
    Bitboard attackers = position.attackersTo(target, occupied) & occupied;
    Color side = ~position.sideToMove();
    std::size_t depth = 0;

    while (depth + 1 < gains.size()) {
        const Bitboard ours = attackers & position.pieces(side);
        const auto* cheapest = std::ranges::find_if(
            kCheapestFirst, [&](PieceType piece) { return (ours & position.pieces(piece)) != 0; });
        if (cheapest == kCheapestFirst.end()) {
            break;
        }
        const Bitboard from = bitboardOf(lowestSquare(ours & position.pieces(*cheapest)));
        ++depth;
        gains[depth] = valueOf(onTarget) - gains[depth - 1];
        onTarget = *cheapest;
        side = ~side;

        // Removing the capturer may uncover a slider behind it.
        occupied ^= from;
        attackers |= (bishopAttacks(target, occupied) & diagonal) |
                     (rookAttacks(target, occupied) & orthogonal);
        attackers &= occupied;
    }

    // Unwind: each side either stops (keeping what it had) or continues, whichever is better.
    for (; depth > 0; --depth) {
        gains[depth - 1] = -std::max(-gains[depth - 1], gains[depth]);
    }
    return gains[0];
}

} // namespace theia::core
