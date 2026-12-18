#pragma once

#include "core/types.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>

namespace theia::core {

/// What kind of move it is. Bit 2 marks captures and bit 3 promotions; for promotions the low two
/// bits give the piece (knight, bishop, rook, queen).
enum class MoveFlag : std::uint8_t {
    Quiet = 0,
    DoublePush = 1,
    KingsideCastle = 2,
    QueensideCastle = 3,
    Capture = 4,
    EnPassant = 5,
    KnightPromotion = 8,
    BishopPromotion = 9,
    RookPromotion = 10,
    QueenPromotion = 11,
    KnightPromotionCapture = 12,
    BishopPromotionCapture = 13,
    RookPromotionCapture = 14,
    QueenPromotionCapture = 15,
};

/// A move in 16 bits: from (6), to (6), flag (4).
class Move {
public:
    /// Leaves the move uninitialised, so move lists cost nothing to create.
    Move() = default;

    constexpr Move(Square from, Square to, MoveFlag flag = MoveFlag::Quiet) noexcept
        : bits_(static_cast<std::uint16_t>(toIndex(from) | (toIndex(to) << 6U) |
                                           (toIndex(flag) << 12U))) {}

    /// A promotion to `piece` (knight to queen).
    [[nodiscard]] static constexpr Move promotion(Square from, Square to, PieceType piece,
                                                  bool capture) noexcept {
        assert(piece >= PieceType::Knight && piece <= PieceType::Queen);
        const std::size_t flag = toIndex(MoveFlag::KnightPromotion) +
                                 (toIndex(piece) - toIndex(PieceType::Knight)) +
                                 (capture ? toIndex(MoveFlag::Capture) : 0);
        return {from, to, static_cast<MoveFlag>(flag)};
    }

    /// Never a legal move (a1 to a1).
    [[nodiscard]] static constexpr Move none() noexcept { return {Square::A1, Square::A1}; }

    [[nodiscard]] constexpr Square from() const noexcept {
        return static_cast<Square>(bits_ & 0x3FU);
    }
    [[nodiscard]] constexpr Square to() const noexcept {
        return static_cast<Square>((bits_ >> 6U) & 0x3FU);
    }
    [[nodiscard]] constexpr MoveFlag flag() const noexcept {
        return static_cast<MoveFlag>(bits_ >> 12U);
    }

    [[nodiscard]] constexpr bool isCapture() const noexcept { return (bits_ & 0x4000U) != 0; }
    [[nodiscard]] constexpr bool isPromotion() const noexcept { return (bits_ & 0x8000U) != 0; }
    [[nodiscard]] constexpr bool isCastle() const noexcept {
        return flag() == MoveFlag::KingsideCastle || flag() == MoveFlag::QueensideCastle;
    }

    /// The piece a pawn promotes to; only for promotions.
    [[nodiscard]] constexpr PieceType promotionPiece() const noexcept {
        assert(isPromotion());
        return static_cast<PieceType>(toIndex(PieceType::Knight) + ((bits_ >> 12U) & 3U));
    }

    friend constexpr bool operator==(Move, Move) noexcept = default;

private:
    std::uint16_t bits_;
};

/// A fixed-capacity list of moves that lives on the stack and never allocates. 256 is above the
/// most legal moves any position allows (218).
class MoveList {
public:
    static constexpr std::size_t kCapacity = 256;

    constexpr void push(Move move) noexcept {
        assert(size_ < kCapacity);
        moves_[size_++] = move;
    }

    [[nodiscard]] constexpr std::size_t size() const noexcept { return size_; }
    [[nodiscard]] constexpr bool empty() const noexcept { return size_ == 0; }
    [[nodiscard]] constexpr Move operator[](std::size_t index) const noexcept {
        assert(index < size_);
        return moves_[index];
    }

    [[nodiscard]] constexpr const Move* begin() const noexcept { return moves_.data(); }
    [[nodiscard]] constexpr const Move* end() const noexcept { return moves_.data() + size_; }

    [[nodiscard]] constexpr bool contains(Move move) const noexcept {
        return std::ranges::contains(*this, move);
    }

private:
    std::array<Move, kCapacity> moves_;
    std::size_t size_ = 0;
};

} // namespace theia::core
