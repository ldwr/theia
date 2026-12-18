#include "core/position.hpp"

#include "core/attacks.hpp"
#include "core/bitboard.hpp"
#include "core/notation.hpp"
#include "core/types.hpp"
#include "core/zobrist.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <charconv>
#include <cstddef>
#include <expected>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace theia::core {
namespace {

/// FEN letters in Piece order.
constexpr std::string_view kPieceLetters = "PNBRQKpnbrqk";

/// The four castling rights: their FEN letter and the squares the king and rook start on.
struct CastlingSide {
    CastlingRights right;
    char letter;
    Color color;
    Square king;
    Square rook;
};

constexpr std::array<CastlingSide, 4> kCastlingSides = {{
    {CastlingRights::WhiteKingside, 'K', Color::White, Square::E1, Square::H1},
    {CastlingRights::WhiteQueenside, 'Q', Color::White, Square::E1, Square::A1},
    {CastlingRights::BlackKingside, 'k', Color::Black, Square::E8, Square::H8},
    {CastlingRights::BlackQueenside, 'q', Color::Black, Square::E8, Square::A8},
}};

/// The castling rights that survive a move touching each square: moving a king or rook, or
/// capturing a rook, gives up the rights that depend on it.
constexpr std::array<CastlingRights, kSquareCount> kRightsKept = [] {
    std::array<CastlingRights, kSquareCount> kept{};
    kept.fill(CastlingRights::All);
    for (const CastlingSide& side : kCastlingSides) {
        kept[toIndex(side.king)] = kept[toIndex(side.king)] & ~side.right;
        kept[toIndex(side.rook)] = kept[toIndex(side.rook)] & ~side.right;
    }
    return kept;
}();

std::unexpected<ParseError> fenError(std::string_view reason) {
    return std::unexpected(ParseError{std::format("Invalid FEN: {}.", reason)});
}

std::vector<std::string_view> splitFields(std::string_view text) {
    std::vector<std::string_view> fields;
    std::size_t start = text.find_first_not_of(' ');
    while (start != std::string_view::npos) {
        const std::size_t end = std::min(text.find(' ', start), text.size());
        fields.push_back(text.substr(start, end - start));
        start = text.find_first_not_of(' ', end);
    }
    return fields;
}

std::expected<std::array<Piece, kSquareCount>, ParseError> parsePlacement(std::string_view text) {
    std::array<Piece, kSquareCount> board{};
    board.fill(Piece::None);
    std::size_t rank = 7;
    std::size_t file = 0;
    for (const char c : text) {
        if (c == '/') {
            if (file != 8 || rank == 0) {
                return fenError("the board must be 8 ranks of 8 squares");
            }
            --rank;
            file = 0;
        } else if (c >= '1' && c <= '8') {
            file += static_cast<std::size_t>(c - '0');
            if (file > 8) {
                return fenError("a rank has more than 8 squares");
            }
        } else if (const std::size_t piece = kPieceLetters.find(c);
                   piece != std::string_view::npos && file < 8) {
            board[rank * 8 + file++] = static_cast<Piece>(piece);
        } else {
            return fenError(std::format("unexpected '{}' in the board", c));
        }
    }
    if (rank != 0 || file != 8) {
        return fenError("the board must be 8 ranks of 8 squares");
    }
    return board;
}

std::expected<CastlingRights, ParseError> parseCastling(std::string_view text) {
    if (text == "-") {
        return CastlingRights::None;
    }
    CastlingRights rights = CastlingRights::None;
    for (const char c : text) {
        const auto* side = std::ranges::find(kCastlingSides, c, &CastlingSide::letter);
        if (side == kCastlingSides.end() || has(rights, side->right)) {
            return fenError(std::format("bad castling rights '{}'", text));
        }
        rights = rights | side->right;
    }
    return rights;
}

std::expected<int, ParseError> parseCounter(std::string_view text, int minimum,
                                            std::string_view name) {
    int value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size() || value < minimum ||
        value > 0xFFFF) {
        return fenError(std::format("bad {} '{}'", name, text));
    }
    return value;
}

/// Whether `color`'s material could arise in a game: at most 8 pawns, and no more promoted
/// pieces than pawns missing. This also keeps every position within MoveList's capacity.
bool hasPossibleMaterial(const Position& position, Color color) {
    const auto extra = [&](PieceType type, int usual) {
        return std::max(0, popcount(position.pieces(color, type)) - usual);
    };
    const int pawns = popcount(position.pieces(color, PieceType::Pawn));
    const int promoted = extra(PieceType::Knight, 2) + extra(PieceType::Bishop, 2) +
                         extra(PieceType::Rook, 2) + extra(PieceType::Queen, 1);
    return pawns <= 8 && promoted <= 8 - pawns;
}

std::expected<void, ParseError> validate(const Position& position, Validation validation) {
    for (const Color color : {Color::White, Color::Black}) {
        const std::string_view name = color == Color::White ? "White" : "Black";
        const int kings = popcount(position.pieces(color, PieceType::King));
        if (kings > 1 || (kings == 0 && validation == Validation::Strict)) {
            return fenError(std::format("{} must have exactly one king", name));
        }
        if (!hasPossibleMaterial(position, color)) {
            return fenError(std::format("{} has more pieces than a game allows", name));
        }
    }
    if ((position.pieces(PieceType::Pawn) & (kRank1 | kRank8)) != 0) {
        return fenError("pawns cannot stand on the first or last rank");
    }
    for (const CastlingSide& side : kCastlingSides) {
        if (has(position.castlingRights(), side.right) &&
            (position.pieceOn(side.king) != makePiece(side.color, PieceType::King) ||
             position.pieceOn(side.rook) != makePiece(side.color, PieceType::Rook))) {
            return fenError("castling rights need the king and rook on their starting squares");
        }
    }
    const Color waiting = ~position.sideToMove();
    const Bitboard waitingKing = position.pieces(waiting, PieceType::King);
    if (waitingKing != 0 && (position.attackersTo(lowestSquare(waitingKing), position.occupied()) &
                             position.pieces(position.sideToMove())) != 0) {
        return fenError("the side that just moved is in check");
    }
    return {};
}

} // namespace

std::expected<Position, ParseError> Position::fromFen(std::string_view fen, Validation validation) {
    const std::vector<std::string_view> fields = splitFields(fen);
    if (fields.size() != 6 && fields.size() != 4) {
        return fenError("expected 6 fields (or 4 without the move counters)");
    }

    const auto board = parsePlacement(fields[0]);
    if (!board) {
        return std::unexpected(board.error());
    }
    Position position;
    for (std::size_t index = 0; index < kSquareCount; ++index) {
        if ((*board)[index] != Piece::None) {
            position.put((*board)[index], static_cast<Square>(index));
        }
    }

    if (fields[1] != "w" && fields[1] != "b") {
        return fenError(std::format("the side to move must be 'w' or 'b', not '{}'", fields[1]));
    }
    if (fields[1] == "b") {
        position.sideToMove_ = Color::Black;
        position.key_ ^= zobrist::kKeys.blackToMove;
    }

    const auto castling = parseCastling(fields[2]);
    if (!castling) {
        return std::unexpected(castling.error());
    }
    position.setCastlingRights(*castling);

    if (fields.size() == 6) {
        const auto halfmoves = parseCounter(fields[4], 0, "halfmove clock");
        const auto fullmoves = parseCounter(fields[5], 1, "move number");
        if (!halfmoves || !fullmoves) {
            return std::unexpected(!halfmoves ? halfmoves.error() : fullmoves.error());
        }
        position.halfmoveClock_ = static_cast<std::uint16_t>(*halfmoves);
        position.fullmoveNumber_ = static_cast<std::uint16_t>(*fullmoves);
    }

    if (const auto valid = validate(position, validation); !valid) {
        return std::unexpected(valid.error());
    }

    if (fields[3] != "-") {
        const std::optional<Square> target = parseSquare(fields[3]);
        const Color us = position.sideToMove_;
        const Direction up = forward(us);
        const bool followsDoublePush =
            target && relativeRank(us, rankOf(*target)) == Rank::Six &&
            position.pieceOn(*target) == Piece::None &&
            position.pieceOn(*target + up) == Piece::None &&
            position.pieceOn(*target - up) == makePiece(~us, PieceType::Pawn);
        if (!followsDoublePush) {
            return fenError(std::format("en passant square '{}' does not follow a double pawn push",
                                        fields[3]));
        }
        position.setEnPassantIfCapturable(*target);
    }
    return position;
}

Position Position::startingPosition() {
    const auto start = fromFen(kStartFen);
    assert(start);
    return *start;
}

std::string Position::fen() const {
    std::string fen;
    for (std::size_t rank = 8; rank-- > 0;) {
        int empty = 0;
        for (std::size_t file = 0; file < 8; ++file) {
            const Piece piece = board_[rank * 8 + file];
            if (piece == Piece::None) {
                ++empty;
                continue;
            }
            if (empty > 0) {
                fen += static_cast<char>('0' + std::exchange(empty, 0));
            }
            fen += kPieceLetters[toIndex(piece)];
        }
        if (empty > 0) {
            fen += static_cast<char>('0' + empty);
        }
        fen += rank > 0 ? '/' : ' ';
    }

    fen += sideToMove_ == Color::White ? "w " : "b ";
    for (const CastlingSide& side : kCastlingSides) {
        if (has(castlingRights_, side.right)) {
            fen += side.letter;
        }
    }
    if (castlingRights_ == CastlingRights::None) {
        fen += '-';
    }
    const std::string enPassant =
        enPassantSquare_ == Square::None ? "-" : squareName(enPassantSquare_);
    fen += std::format(" {} {} {}", enPassant, halfmoveClock_, fullmoveNumber_);
    return fen;
}

Position Position::after(Move move) const noexcept {
    return sideToMove_ == Color::White ? afterMove<Color::White>(move)
                                       : afterMove<Color::Black>(move);
}

template <Color Us>
Position Position::afterMove(Move move) const noexcept {
    const Square from = move.from();
    const Square to = move.to();
    const Piece piece = pieceOn(from);
    assert(piece != Piece::None && colorOf(piece) == Us);

    Position next = *this;
    if (enPassantSquare_ != Square::None) {
        next.key_ ^= zobrist::kKeys.enPassantFile[toIndex(fileOf(enPassantSquare_))];
        next.enPassantSquare_ = Square::None;
    }

    if (move.flag() == MoveFlag::EnPassant) {
        next.remove(to - forward(Us));
    } else if (move.isCapture()) {
        next.remove(to);
    }

    if (move.isPromotion()) {
        next.remove(from);
        next.put(makePiece(Us, move.promotionPiece()), to);
    } else {
        next.relocate(from, to);
    }

    if (move.flag() == MoveFlag::KingsideCastle) {
        next.relocate(relativeSquare(Us, Square::H1), relativeSquare(Us, Square::F1));
    } else if (move.flag() == MoveFlag::QueensideCastle) {
        next.relocate(relativeSquare(Us, Square::A1), relativeSquare(Us, Square::D1));
    }

    next.setCastlingRights(castlingRights_ & kRightsKept[toIndex(from)] & kRightsKept[toIndex(to)]);
    next.halfmoveClock_ = typeOf(piece) == PieceType::Pawn || move.isCapture()
                              ? 0
                              : static_cast<std::uint16_t>(halfmoveClock_ + 1);
    if constexpr (Us == Color::Black) {
        ++next.fullmoveNumber_;
    }
    next.sideToMove_ = ~Us;
    next.key_ ^= zobrist::kKeys.blackToMove;

    if (move.flag() == MoveFlag::DoublePush) {
        next.setEnPassantIfCapturable(from + forward(Us));
    }
    return next;
}

Bitboard Position::attackersTo(Square target, Bitboard occupied) const noexcept {
    const Bitboard diagonal = pieces(PieceType::Bishop) | pieces(PieceType::Queen);
    const Bitboard orthogonal = pieces(PieceType::Rook) | pieces(PieceType::Queen);
    return (pawnAttacks(Color::White, target) & pieces(Color::Black, PieceType::Pawn)) |
           (pawnAttacks(Color::Black, target) & pieces(Color::White, PieceType::Pawn)) |
           (knightAttacks(target) & pieces(PieceType::Knight)) |
           (kingAttacks(target) & pieces(PieceType::King)) |
           (bishopAttacks(target, occupied) & diagonal) |
           (rookAttacks(target, occupied) & orthogonal);
}

Bitboard Position::checkers() const noexcept {
    const Bitboard king = pieces(sideToMove_, PieceType::King);
    if (king == 0) {
        return 0;
    }
    return attackersTo(lowestSquare(king), occupied()) & pieces(~sideToMove_);
}

bool Position::isLegalEnPassant(Square from, Square target) const noexcept {
    const Bitboard king = pieces(sideToMove_, PieceType::King);
    if (king == 0) {
        return true;
    }
    const Square captured = makeSquare(fileOf(target), rankOf(from));
    const Bitboard occupiedAfter =
        (occupied() ^ bitboardOf(from) ^ bitboardOf(captured)) | bitboardOf(target);
    const Bitboard enemies = pieces(~sideToMove_) ^ bitboardOf(captured);
    return (attackersTo(lowestSquare(king), occupiedAfter) & enemies) == 0;
}

void Position::put(Piece piece, Square square) noexcept {
    const Bitboard bit = bitboardOf(square);
    byType_[toIndex(typeOf(piece))] |= bit;
    byColor_[toIndex(colorOf(piece))] |= bit;
    board_[toIndex(square)] = piece;
    key_ ^= zobrist::kKeys.pieceOn[toIndex(piece)][toIndex(square)];
}

void Position::remove(Square square) noexcept {
    const Piece piece = pieceOn(square);
    const Bitboard bit = bitboardOf(square);
    byType_[toIndex(typeOf(piece))] ^= bit;
    byColor_[toIndex(colorOf(piece))] ^= bit;
    board_[toIndex(square)] = Piece::None;
    key_ ^= zobrist::kKeys.pieceOn[toIndex(piece)][toIndex(square)];
}

void Position::relocate(Square from, Square to) noexcept {
    const Piece piece = pieceOn(from);
    const Bitboard bits = bitboardOf(from) | bitboardOf(to);
    byType_[toIndex(typeOf(piece))] ^= bits;
    byColor_[toIndex(colorOf(piece))] ^= bits;
    board_[toIndex(from)] = Piece::None;
    board_[toIndex(to)] = piece;
    const auto& keys = zobrist::kKeys.pieceOn[toIndex(piece)];
    key_ ^= keys[toIndex(from)] ^ keys[toIndex(to)];
}

void Position::setEnPassantIfCapturable(Square target) noexcept {
    const Bitboard capturers =
        pawnAttacks(~sideToMove_, target) & pieces(sideToMove_, PieceType::Pawn);
    for (const Square from : squares(capturers)) {
        if (isLegalEnPassant(from, target)) {
            enPassantSquare_ = target;
            key_ ^= zobrist::kKeys.enPassantFile[toIndex(fileOf(target))];
            return;
        }
    }
}

void Position::setCastlingRights(CastlingRights rights) noexcept {
    key_ ^= zobrist::kKeys.castling[toIndex(castlingRights_)] ^
            zobrist::kKeys.castling[toIndex(rights)];
    castlingRights_ = rights;
}

} // namespace theia::core
