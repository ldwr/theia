#include "core/movegen.hpp"

#include "core/attacks.hpp"
#include "core/bitboard.hpp"
#include "core/move.hpp"
#include "core/position.hpp"
#include "core/types.hpp"

#include <array>

namespace theia::core {
namespace {

/// Generates only legal moves, without trying them: it first works out which squares resolve a
/// check and which pieces are pinned, then lets each piece move only within those limits.
template <Color Us>
class LegalMoveGenerator {
public:
    LegalMoveGenerator(const Position& position, MoveList& moves) noexcept
        : position_(position), moves_(moves), ours_(position.pieces(Us)),
          theirs_(position.pieces(kThem)), occupied_(ours_ | theirs_) {}

    void generate() noexcept {
        const Bitboard king = position_.pieces(Us, PieceType::King);
        if (king != 0) {
            const Square kingSquare = lowestSquare(king);
            const Bitboard checkers = position_.attackersTo(kingSquare, occupied_) & theirs_;
            // The king must not step along the line of a slider that checks it, so its own
            // square does not block when finding the squares the enemy attacks.
            unsafe_ = attackedByThem(occupied_ ^ king);
            addMoves(kingSquare, kingAttacks(kingSquare) & ~ours_ & ~unsafe_);
            if (moreThanOne(checkers)) {
                return; // Double check: only the king can move.
            }
            if (checkers != 0) {
                targets_ &= pathTo(kingSquare, lowestSquare(checkers));
            } else {
                addCastling();
            }
            findPins(kingSquare);
        }
        addPawnMoves();
        addKnightMoves();
        addSliderMoves();
    }

private:
    static constexpr Color kThem = ~Us;
    static constexpr Direction kUp = forward(Us);
    static constexpr Direction kUpEast =
        Us == Color::White ? Direction::NorthEast : Direction::SouthEast;
    static constexpr Direction kUpWest =
        Us == Color::White ? Direction::NorthWest : Direction::SouthWest;
    static constexpr Bitboard kThirdRank = bitboardOf(relativeRank(Us, Rank::Three));
    static constexpr Bitboard kLastRank = bitboardOf(relativeRank(Us, Rank::Eight));
    static constexpr std::array kPromotions = {PieceType::Queen, PieceType::Rook, PieceType::Bishop,
                                               PieceType::Knight};

    [[nodiscard]] Bitboard attackedByThem(Bitboard occupied) const noexcept {
        const Bitboard queens = position_.pieces(kThem, PieceType::Queen);
        Bitboard attacked = pawnAttacks(kThem, position_.pieces(kThem, PieceType::Pawn));
        for (const Square from : squares(position_.pieces(kThem, PieceType::Knight))) {
            attacked |= knightAttacks(from);
        }
        for (const Square from : squares(position_.pieces(kThem, PieceType::Bishop) | queens)) {
            attacked |= bishopAttacks(from, occupied);
        }
        for (const Square from : squares(position_.pieces(kThem, PieceType::Rook) | queens)) {
            attacked |= rookAttacks(from, occupied);
        }
        for (const Square from : squares(position_.pieces(kThem, PieceType::King))) {
            attacked |= kingAttacks(from);
        }
        return attacked;
    }

    /// A piece is pinned when it is the only one of ours between our king and an enemy slider.
    /// Each pin ray (from the king up to and including the pinner) is recorded by kind, since a
    /// pinned piece may still move along its own ray.
    void findPins(Square kingSquare) noexcept {
        const Bitboard queens = position_.pieces(kThem, PieceType::Queen);
        const Bitboard rooks = position_.pieces(kThem, PieceType::Rook) | queens;
        const Bitboard bishops = position_.pieces(kThem, PieceType::Bishop) | queens;
        for (const Square pinner : squares(rookAttacks(kingSquare, theirs_) & rooks)) {
            const Bitboard ray = pathTo(kingSquare, pinner);
            if (popcount(ray & ours_) == 1) {
                pinnedOrthogonally_ |= ray;
            }
        }
        for (const Square pinner : squares(bishopAttacks(kingSquare, theirs_) & bishops)) {
            const Bitboard ray = pathTo(kingSquare, pinner);
            if (popcount(ray & ours_) == 1) {
                pinnedDiagonally_ |= ray;
            }
        }
    }

    void addCastling() noexcept {
        const auto squaresOf = [](auto... relative) {
            return (bitboardOf(relativeSquare(Us, relative)) | ...);
        };
        const Square king = relativeSquare(Us, Square::E1);
        const CastlingRights rights = position_.castlingRights();
        const CastlingRights kingside =
            Us == Color::White ? CastlingRights::WhiteKingside : CastlingRights::BlackKingside;
        const CastlingRights queenside =
            Us == Color::White ? CastlingRights::WhiteQueenside : CastlingRights::BlackQueenside;

        const Bitboard kingsidePath = squaresOf(Square::F1, Square::G1);
        if (has(rights, kingside) && ((occupied_ | unsafe_) & kingsidePath) == 0) {
            moves_.push({king, relativeSquare(Us, Square::G1), MoveFlag::KingsideCastle});
        }
        // Queenside, the rook passes b1 but the king does not, so b1 only needs to be empty.
        const Bitboard queensideKingPath = squaresOf(Square::C1, Square::D1);
        const Bitboard queensideEmpty = queensideKingPath | squaresOf(Square::B1);
        if (has(rights, queenside) && (occupied_ & queensideEmpty) == 0 &&
            (unsafe_ & queensideKingPath) == 0) {
            moves_.push({king, relativeSquare(Us, Square::C1), MoveFlag::QueensideCastle});
        }
    }

    void addPawnMoves() noexcept {
        const Bitboard pawns = position_.pieces(Us, PieceType::Pawn);
        const Bitboard empty = ~occupied_;

        // A pawn pinned along its file may still advance; any other pin stops it pushing.
        const Bitboard pushers = pawns & ~pinnedDiagonally_;
        const Bitboard singles =
            (shift(pushers & ~pinnedOrthogonally_, kUp) |
             (shift(pushers & pinnedOrthogonally_, kUp) & pinnedOrthogonally_)) &
            empty;
        const Bitboard doubles = shift(singles & kThirdRank, kUp) & empty & targets_;

        // A pawn pinned along a diagonal may still capture along it.
        const Bitboard capturers = pawns & ~pinnedOrthogonally_;
        const auto captures = [&](Direction step) {
            return (shift(capturers & ~pinnedDiagonally_, step) |
                    (shift(capturers & pinnedDiagonally_, step) & pinnedDiagonally_)) &
                   theirs_ & targets_;
        };

        addPawnSteps(singles & targets_, kUp, false);
        for (const Square to : squares(doubles)) {
            moves_.push({to - kUp - kUp, to, MoveFlag::DoublePush});
        }
        addPawnSteps(captures(kUpEast), kUpEast, true);
        addPawnSteps(captures(kUpWest), kUpWest, true);
        addEnPassant();
    }

    void addPawnSteps(Bitboard targets, Direction step, bool capture) noexcept {
        const MoveFlag flag = capture ? MoveFlag::Capture : MoveFlag::Quiet;
        for (const Square to : squares(targets & ~kLastRank)) {
            moves_.push({to - step, to, flag});
        }
        for (const Square to : squares(targets & kLastRank)) {
            for (const PieceType piece : kPromotions) {
                moves_.push(Move::promotion(to - step, to, piece, capture));
            }
        }
    }

    /// En passant empties two squares at once, which pin masks cannot express, so each capture
    /// is checked directly. It is rare enough for that to cost nothing.
    void addEnPassant() noexcept {
        const Square target = position_.enPassantSquare();
        if (target == Square::None) {
            return;
        }
        const Bitboard capturers =
            pawnAttacks(kThem, target) & position_.pieces(Us, PieceType::Pawn);
        for (const Square from : squares(capturers)) {
            if (position_.isLegalEnPassant(from, target)) {
                moves_.push({from, target, MoveFlag::EnPassant});
            }
        }
    }

    void addKnightMoves() noexcept {
        const Bitboard pinned = pinnedOrthogonally_ | pinnedDiagonally_;
        for (const Square from : squares(position_.pieces(Us, PieceType::Knight) & ~pinned)) {
            addMoves(from, knightAttacks(from) & targets_);
        }
    }

    /// Queens move as both bishop and rook; a slider pinned along one kind of line can only move
    /// along that line, and not at all along the other kind.
    void addSliderMoves() noexcept {
        const Bitboard queens = position_.pieces(Us, PieceType::Queen);
        const Bitboard diagonal =
            (position_.pieces(Us, PieceType::Bishop) | queens) & ~pinnedOrthogonally_;
        const Bitboard orthogonal =
            (position_.pieces(Us, PieceType::Rook) | queens) & ~pinnedDiagonally_;
        for (const Square from : squares(diagonal)) {
            const Bitboard pin =
                contains(pinnedDiagonally_, from) ? pinnedDiagonally_ : ~Bitboard{0};
            addMoves(from, bishopAttacks(from, occupied_) & targets_ & pin);
        }
        for (const Square from : squares(orthogonal)) {
            const Bitboard pin =
                contains(pinnedOrthogonally_, from) ? pinnedOrthogonally_ : ~Bitboard{0};
            addMoves(from, rookAttacks(from, occupied_) & targets_ & pin);
        }
    }

    void addMoves(Square from, Bitboard targets) noexcept {
        for (const Square to : squares(targets & theirs_)) {
            moves_.push({from, to, MoveFlag::Capture});
        }
        for (const Square to : squares(targets & ~theirs_)) {
            moves_.push({from, to});
        }
    }

    const Position& position_;
    MoveList& moves_;
    Bitboard ours_;
    Bitboard theirs_;
    Bitboard occupied_;
    Bitboard unsafe_ = 0;             ///< Squares the enemy attacks, our king aside.
    Bitboard targets_ = ~ours_;       ///< Where non-king pieces may go (narrowed when in check).
    Bitboard pinnedOrthogonally_ = 0; ///< Rook-like pin rays.
    Bitboard pinnedDiagonally_ = 0;   ///< Bishop-like pin rays.
};

} // namespace

MoveList legalMoves(const Position& position) noexcept {
    MoveList moves;
    if (position.sideToMove() == Color::White) {
        LegalMoveGenerator<Color::White>{position, moves}.generate();
    } else {
        LegalMoveGenerator<Color::Black>{position, moves}.generate();
    }
    return moves;
}

} // namespace theia::core
