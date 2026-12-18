#include "core/notation.hpp"

#include "core/bitboard.hpp"
#include "core/movegen.hpp"
#include "core/types.hpp"

#include <algorithm>
#include <cctype>
#include <format>
#include <optional>
#include <string>
#include <string_view>

namespace theia::core {
namespace {

/// SAN letters in PieceType order (pawns have none).
constexpr std::string_view kPieceLetters = "PNBRQK";

std::unexpected<ParseError> moveError(std::string_view text, std::string_view reason) {
    return std::unexpected(ParseError{std::format("'{}' {}.", text, reason)});
}

char fileLetter(Square square) {
    return static_cast<char>('a' + toIndex(fileOf(square)));
}

char rankDigit(Square square) {
    return static_cast<char>('1' + toIndex(rankOf(square)));
}

std::optional<PieceType> pieceFromLetter(char letter) {
    const std::size_t index = kPieceLetters.find(letter);
    if (index == std::string_view::npos || index == 0) {
        return std::nullopt;
    }
    return static_cast<PieceType>(index);
}

/// What SAN needs to tell `move` apart from other moves of the same kind of piece to the same
/// square: nothing, the file, the rank, or both, in that order of preference.
std::string disambiguation(const Position& position, Move move, PieceType piece) {
    Bitboard rivals = 0;
    for (const Move other : legalMoves(position)) {
        if (other.to() == move.to() && other.from() != move.from() &&
            typeOf(position.pieceOn(other.from())) == piece) {
            rivals |= bitboardOf(other.from());
        }
    }
    if (rivals == 0) {
        return "";
    }
    if ((rivals & bitboardOf(fileOf(move.from()))) == 0) {
        return {fileLetter(move.from())};
    }
    if ((rivals & bitboardOf(rankOf(move.from()))) == 0) {
        return {rankDigit(move.from())};
    }
    return squareName(move.from());
}

/// A SAN move taken apart; any part may be missing from the text.
struct SanParts {
    PieceType piece = PieceType::Pawn;
    std::optional<File> fromFile;
    std::optional<Rank> fromRank;
    Square to = Square::None;
    std::optional<PieceType> promotion;
};

std::optional<SanParts> splitSan(std::string_view san) {
    SanParts parts;
    if (const auto piece = pieceFromLetter(san.empty() ? ' ' : san.front())) {
        parts.piece = *piece;
        san.remove_prefix(1);
    }
    if (san.size() >= 3 && std::isalpha(static_cast<unsigned char>(san.back())) != 0) {
        parts.promotion = pieceFromLetter(
            static_cast<char>(std::toupper(static_cast<unsigned char>(san.back()))));
        if (!parts.promotion) {
            return std::nullopt;
        }
        san.remove_suffix(1);
        if (san.back() == '=') {
            san.remove_suffix(1);
        }
    }
    if (san.size() < 2) {
        return std::nullopt;
    }
    const std::optional<Square> to = parseSquare(san.substr(san.size() - 2));
    if (!to) {
        return std::nullopt;
    }
    parts.to = *to;
    san.remove_suffix(2);

    for (const char c : san) {
        if (c >= 'a' && c <= 'h' && !parts.fromFile) {
            parts.fromFile = static_cast<File>(c - 'a');
        } else if (c >= '1' && c <= '8' && !parts.fromRank) {
            parts.fromRank = static_cast<Rank>(c - '1');
        } else if (c != 'x' && c != ':' && c != '-') {
            return std::nullopt;
        }
    }
    return parts;
}

bool matches(const Position& position, Move move, const SanParts& parts) {
    const std::optional<PieceType> promotion =
        move.isPromotion() ? std::optional{move.promotionPiece()} : std::nullopt;
    return !move.isCastle() && move.to() == parts.to &&
           typeOf(position.pieceOn(move.from())) == parts.piece && promotion == parts.promotion &&
           (!parts.fromFile || fileOf(move.from()) == *parts.fromFile) &&
           (!parts.fromRank || rankOf(move.from()) == *parts.fromRank);
}

} // namespace

std::string squareName(Square square) {
    return {fileLetter(square), rankDigit(square)};
}

std::optional<Square> parseSquare(std::string_view text) noexcept {
    if (text.size() != 2 || text[0] < 'a' || text[0] > 'h' || text[1] < '1' || text[1] > '8') {
        return std::nullopt;
    }
    return makeSquare(static_cast<File>(text[0] - 'a'), static_cast<Rank>(text[1] - '1'));
}

std::string toUci(Move move) {
    std::string uci = squareName(move.from()) + squareName(move.to());
    if (move.isPromotion()) {
        uci += static_cast<char>(std::tolower(
            static_cast<unsigned char>(kPieceLetters[toIndex(move.promotionPiece())])));
    }
    return uci;
}

std::expected<Move, ParseError> parseUci(const Position& position, std::string_view text) {
    const MoveList moves = legalMoves(position);
    const auto* found = std::ranges::find_if(moves, [&](Move move) { return toUci(move) == text; });
    if (found == moves.end()) {
        return moveError(text, "is not a legal move");
    }
    return *found;
}

std::string toSan(const Position& position, Move move) {
    std::string san;
    if (move.isCastle()) {
        san = move.flag() == MoveFlag::KingsideCastle ? "O-O" : "O-O-O";
    } else {
        const PieceType piece = typeOf(position.pieceOn(move.from()));
        if (piece == PieceType::Pawn) {
            if (move.isCapture()) {
                san += fileLetter(move.from());
            }
        } else {
            san += kPieceLetters[toIndex(piece)];
            san += disambiguation(position, move, piece);
        }
        if (move.isCapture()) {
            san += 'x';
        }
        san += squareName(move.to());
        if (move.isPromotion()) {
            san += '=';
            san += kPieceLetters[toIndex(move.promotionPiece())];
        }
    }

    const Position next = position.after(move);
    if (next.inCheck()) {
        san += legalMoves(next).empty() ? '#' : '+';
    }
    return san;
}

std::expected<Move, ParseError> parseSan(const Position& position, std::string_view text) {
    std::string_view san = text;
    while (!san.empty() && std::string_view{"+#!?"}.contains(san.back())) {
        san.remove_suffix(1);
    }

    const MoveList moves = legalMoves(position);
    const bool kingside = san == "O-O" || san == "0-0";
    if (kingside || san == "O-O-O" || san == "0-0-0") {
        const MoveFlag flag = kingside ? MoveFlag::KingsideCastle : MoveFlag::QueensideCastle;
        const auto* castle =
            std::ranges::find_if(moves, [&](Move move) { return move.flag() == flag; });
        if (castle == moves.end()) {
            return moveError(text, "is not legal here: castling is not allowed");
        }
        return *castle;
    }

    const std::optional<SanParts> parts = splitSan(san);
    if (!parts) {
        return parseUci(position, text).transform_error([&](const ParseError&) {
            return ParseError{std::format("'{}' is not a move.", text)};
        });
    }

    std::optional<Move> found;
    for (const Move move : moves) {
        if (matches(position, move, *parts)) {
            if (found) {
                return moveError(text, "is ambiguous: more than one piece can make it");
            }
            found = move;
        }
    }
    if (!found) {
        // UCI for a piece move ("g1f3") reads as a pawn move and matches nothing.
        return parseUci(position, text);
    }
    return *found;
}

} // namespace theia::core
