#pragma once

#include "core/bitboard.hpp"
#include "core/move.hpp"
#include "core/parse_error.hpp"
#include "core/types.hpp"

#include <array>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>

namespace theia::core {

inline constexpr std::string_view kStartFen =
    "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

/// How strictly Position::fromFen checks the position it reads.
enum class Validation : std::uint8_t {
    Strict,  ///< Exactly one king per side, as in any real game.
    Relaxed, ///< Kings may be missing, for lessons such as "a lone rook on d4".
};

/// A chess position. Positions never change: a move produces a new one (copy-make). At 144
/// trivially copyable bytes, copying one is cheaper than undoing a move would be.
class Position {
public:
    /// Reads a FEN. The move counters may be left out; they default to "0 1".
    [[nodiscard]] static std::expected<Position, ParseError>
    fromFen(std::string_view fen, Validation validation = Validation::Strict);

    [[nodiscard]] static Position startingPosition();

    [[nodiscard]] std::string fen() const;

    /// The position after `move`, which must be legal here.
    [[nodiscard]] Position after(Move move) const noexcept;

    [[nodiscard]] Color sideToMove() const noexcept { return sideToMove_; }
    [[nodiscard]] CastlingRights castlingRights() const noexcept { return castlingRights_; }
    /// Where a pawn may capture en passant, or Square::None. Set only when such a capture is
    /// legal, so positions that differ in nothing else compare (and hash) equal.
    [[nodiscard]] Square enPassantSquare() const noexcept { return enPassantSquare_; }
    /// Half-moves since the last capture or pawn move (for the fifty-move rule).
    [[nodiscard]] int halfmoveClock() const noexcept { return halfmoveClock_; }
    [[nodiscard]] int fullmoveNumber() const noexcept { return fullmoveNumber_; }
    /// Zobrist key: equal positions have equal keys.
    [[nodiscard]] std::uint64_t key() const noexcept { return key_; }

    [[nodiscard]] Piece pieceOn(Square square) const noexcept { return board_[toIndex(square)]; }
    [[nodiscard]] Bitboard occupied() const noexcept { return byColor_[0] | byColor_[1]; }
    [[nodiscard]] Bitboard pieces(Color color) const noexcept { return byColor_[toIndex(color)]; }
    [[nodiscard]] Bitboard pieces(PieceType type) const noexcept { return byType_[toIndex(type)]; }
    [[nodiscard]] Bitboard pieces(Color color, PieceType type) const noexcept {
        return pieces(color) & pieces(type);
    }

    /// Pieces of both colours that attack `target` when `occupied` are the blocking squares.
    [[nodiscard]] Bitboard attackersTo(Square target, Bitboard occupied) const noexcept;

    /// Pieces giving check to the side to move; empty if it has no king.
    [[nodiscard]] Bitboard checkers() const noexcept;
    [[nodiscard]] bool inCheck() const noexcept { return checkers() != 0; }

    /// Whether the pawn on `from` may capture en passant onto `target` without exposing its own
    /// king. The one move whose legality depends on two squares emptying at once.
    [[nodiscard]] bool isLegalEnPassant(Square from, Square target) const noexcept;

    friend bool operator==(const Position&, const Position&) noexcept = default;

private:
    Position() = default;

    template <Color Us>
    [[nodiscard]] Position afterMove(Move move) const noexcept;

    void put(Piece piece, Square square) noexcept;
    void remove(Square square) noexcept;
    void relocate(Square from, Square to) noexcept;
    void setEnPassantIfCapturable(Square target) noexcept;
    void setCastlingRights(CastlingRights rights) noexcept;

    static constexpr std::array<Piece, kSquareCount> emptyBoard() noexcept {
        std::array<Piece, kSquareCount> board{};
        board.fill(Piece::None);
        return board;
    }

    std::array<Bitboard, kPieceTypeCount> byType_{};
    std::array<Bitboard, kColorCount> byColor_{};
    std::array<Piece, kSquareCount> board_ = emptyBoard();
    std::uint64_t key_ = 0;
    std::uint16_t halfmoveClock_ = 0;
    std::uint16_t fullmoveNumber_ = 1;
    Color sideToMove_ = Color::White;
    CastlingRights castlingRights_ = CastlingRights::None;
    Square enPassantSquare_ = Square::None;
};

} // namespace theia::core
