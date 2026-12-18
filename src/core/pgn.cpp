#include "core/pgn.hpp"

#include "core/notation.hpp"
#include "core/position.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <expected>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace theia::core {
namespace {

constexpr std::size_t kLineWidth = 80;

struct RosterTag {
    std::string_view name;
    std::string_view unknown;
};

/// The Seven Tag Roster, in its required order, with each tag's "unknown" value.
constexpr std::array<RosterTag, 7> kRoster = {{
    {"Event", "?"},
    {"Site", "?"},
    {"Date", "????.??.??"},
    {"Round", "?"},
    {"White", "?"},
    {"Black", "?"},
    {"Result", "*"},
}};

std::unexpected<ParseError> pgnError(std::string_view reason) {
    const std::string_view stop = reason.ends_with('.') ? "" : ".";
    return std::unexpected(ParseError{std::format("Invalid PGN: {}{}", reason, stop)});
}

std::string_view resultToken(GameResult result) {
    switch (result) {
    case GameResult::WhiteWins:
        return "1-0";
    case GameResult::BlackWins:
        return "0-1";
    case GameResult::Draw:
        return "1/2-1/2";
    case GameResult::Ongoing:
        return "*";
    }
    std::unreachable();
}

std::optional<GameResult> resultFromToken(std::string_view token) {
    for (const GameResult result :
         {GameResult::WhiteWins, GameResult::BlackWins, GameResult::Draw, GameResult::Ongoing}) {
        if (token == resultToken(result)) {
            return result;
        }
    }
    return std::nullopt;
}

/// "12." or "12..." for the move about to be played in `position`.
std::string moveNumber(const Position& position) {
    return std::format("{}{}", position.fullmoveNumber(),
                       position.sideToMove() == Color::White ? "." : "...");
}

/// Walks the text of a PGN, handing out tags and movetext symbols.
class PgnScanner {
public:
    explicit PgnScanner(std::string_view text) noexcept : text_(text) {}

    [[nodiscard]] bool atEnd() const noexcept { return next_ >= text_.size(); }
    [[nodiscard]] char peek() const noexcept { return atEnd() ? '\0' : text_[next_]; }

    /// Skips everything that is not a tag or a symbol: whitespace, {comments}, ; comments,
    /// (variations), $glyphs and % escape lines.
    std::expected<void, ParseError> skipFiller() {
        while (!atEnd()) {
            const char c = peek();
            if (std::isspace(static_cast<unsigned char>(c)) != 0) {
                ++next_;
            } else if (c == ';' || (c == '%' && startsLine())) {
                skipPast('\n');
            } else if (c == '{') {
                if (!skipPast('}')) {
                    return pgnError("a comment is not closed with '}'");
                }
            } else if (c == '(') {
                if (const auto skipped = skipVariation(); !skipped) {
                    return skipped;
                }
            } else if (c == '$') {
                ++next_;
                while (std::isdigit(static_cast<unsigned char>(peek())) != 0) {
                    ++next_;
                }
            } else {
                return {};
            }
        }
        return {};
    }

    /// Reads `[Name "value"]`; the scanner must be at the '['.
    std::expected<PgnTag, ParseError> readTag() {
        ++next_;
        skipSpaces();
        PgnTag tag;
        while (std::isalnum(static_cast<unsigned char>(peek())) != 0 || peek() == '_') {
            tag.name += text_[next_++];
        }
        skipSpaces();
        if (tag.name.empty() || peek() != '"') {
            return pgnError("a tag must look like [Name \"value\"]");
        }
        ++next_;
        while (!atEnd() && peek() != '"') {
            if (peek() == '\\' && next_ + 1 < text_.size()) {
                ++next_;
            }
            tag.value += text_[next_++];
        }
        if (atEnd()) {
            return pgnError(std::format("the value of tag {} is not closed with '\"'", tag.name));
        }
        ++next_;
        skipSpaces();
        if (peek() != ']') {
            return pgnError(std::format("tag {} is not closed with ']'", tag.name));
        }
        ++next_;
        return tag;
    }

    /// Reads a movetext symbol: a move, move number or result, e.g. "1.", "e4", "1-0".
    std::string_view readSymbol() noexcept {
        const std::size_t start = next_;
        while (!atEnd() && std::isspace(static_cast<unsigned char>(peek())) == 0 &&
               !std::string_view{"{}();[]$"}.contains(peek())) {
            ++next_;
        }
        return text_.substr(start, next_ - start);
    }

private:
    [[nodiscard]] bool startsLine() const noexcept {
        return next_ == 0 || text_[next_ - 1] == '\n';
    }

    void skipSpaces() noexcept {
        while (peek() == ' ') {
            ++next_;
        }
    }

    /// Moves past the next `end`; returns false if there is none.
    bool skipPast(char end) noexcept {
        const std::size_t found = text_.find(end, next_);
        next_ = found == std::string_view::npos ? text_.size() : found + 1;
        return found != std::string_view::npos;
    }

    std::expected<void, ParseError> skipVariation() {
        ++next_;
        while (true) {
            if (const auto skipped = skipFiller(); !skipped) {
                return skipped;
            }
            if (atEnd()) {
                return pgnError("a variation is not closed with ')'");
            }
            if (peek() == ')') {
                ++next_;
                return {};
            }
            if (readSymbol().empty()) {
                ++next_;
            }
        }
    }

    std::string_view text_;
    std::size_t next_ = 0;
};

/// The move in a symbol such as "12.Nf3" or "12...Nf3"; empty for a bare move number.
std::string_view withoutMoveNumber(std::string_view symbol) noexcept {
    const std::size_t digits = symbol.find_first_not_of("0123456789");
    if (digits == 0 || digits == std::string_view::npos || symbol[digits] != '.') {
        return symbol;
    }
    return symbol.substr(std::min(symbol.find_first_not_of('.', digits), symbol.size()));
}

std::string escaped(std::string_view value) {
    std::string out;
    for (const char c : value) {
        if (c == '"' || c == '\\') {
            out += '\\';
        }
        out += c;
    }
    return out;
}

/// Reads the tag pairs that open a game.
std::expected<std::vector<PgnTag>, ParseError> readTags(PgnScanner& scanner) {
    std::vector<PgnTag> tags;
    while (true) {
        if (const auto skipped = scanner.skipFiller(); !skipped) {
            return std::unexpected(skipped.error());
        }
        if (scanner.peek() != '[') {
            return tags;
        }
        auto tag = scanner.readTag();
        if (!tag) {
            return std::unexpected(tag.error());
        }
        tags.push_back(std::move(*tag));
    }
}

/// The position the game starts from: the FEN tag's, if there is one.
std::expected<Position, ParseError> startOf(std::span<const PgnTag> tags) {
    const auto fen = std::ranges::find(tags, "FEN", &PgnTag::name);
    if (fen == tags.end()) {
        return Position::startingPosition();
    }
    return Position::fromFen(fen->value).transform_error([](const ParseError& error) {
        return ParseError{std::format("Invalid PGN: the FEN tag is not valid: {}", error.message)};
    });
}

/// Plays the movetext into `game`, up to the result token or the next game's tags.
std::expected<void, ParseError> readMoves(PgnScanner& scanner, Game& game) {
    while (true) {
        if (const auto skipped = scanner.skipFiller(); !skipped) {
            return skipped;
        }
        if (scanner.atEnd() || scanner.peek() == '[') {
            return {}; // The next game starts.
        }
        const std::string_view symbol = scanner.readSymbol();
        if (symbol.empty()) {
            return pgnError(std::format("unexpected '{}' in the moves", scanner.peek()));
        }
        if (const auto result = resultFromToken(symbol)) {
            game.adjudicate(*result);
            return {};
        }
        const std::string_view san = withoutMoveNumber(symbol);
        if (san.empty()) {
            continue;
        }
        const std::string number = moveNumber(game.position());
        const auto move = parseSan(game.position(), san);
        if (!move) {
            return pgnError(std::format("at {} {}", number, move.error().message));
        }
        if (!game.play(*move)) {
            return pgnError(std::format("at {} {} the game is already over", number, san));
        }
    }
}

} // namespace

std::expected<PgnGame, ParseError> readPgn(std::string_view text) {
    PgnScanner scanner{text};
    auto tags = readTags(scanner);
    if (!tags) {
        return std::unexpected(tags.error());
    }
    const auto start = startOf(*tags);
    if (!start) {
        return std::unexpected(start.error());
    }
    Game game{*start, DrawClaims::Never};
    if (const auto played = readMoves(scanner, game); !played) {
        return std::unexpected(played.error());
    }
    return PgnGame{.tags = std::move(*tags), .game = std::move(game)};
}

std::string writePgn(const Game& game, std::span<const PgnTag> tags) {
    std::string pgn;
    const auto writeTag = [&](std::string_view name, std::string_view value) {
        pgn += std::format("[{} \"{}\"]\n", name, escaped(value));
    };
    const std::string_view result = resultToken(game.outcome().result);
    const auto rosterValue = [&](const RosterTag& roster) -> std::string_view {
        if (roster.name == "Result") {
            return result;
        }
        const auto tag = std::ranges::find(tags, roster.name, &PgnTag::name);
        return tag != tags.end() ? std::string_view{tag->value} : roster.unknown;
    };

    for (const RosterTag& roster : kRoster) {
        writeTag(roster.name, rosterValue(roster));
    }
    const std::string startFen = game.startingPosition().fen();
    if (startFen != kStartFen) {
        writeTag("SetUp", "1");
        writeTag("FEN", startFen);
    }
    for (const PgnTag& tag : tags) {
        const bool written = std::ranges::contains(kRoster, tag.name, &RosterTag::name) ||
                             tag.name == "SetUp" || tag.name == "FEN";
        if (!written) {
            writeTag(tag.name, tag.value);
        }
    }
    pgn += '\n';

    std::string line;
    const auto append = [&](std::string_view token) {
        if (!line.empty() && line.size() + 1 + token.size() > kLineWidth) {
            pgn += line + '\n';
            line.clear();
        }
        if (!line.empty()) {
            line += ' ';
        }
        line += token;
    };
    const auto positions = game.positions();
    const auto moves = game.moves();
    for (std::size_t i = 0; i < moves.size(); ++i) {
        if (positions[i].sideToMove() == Color::White || i == 0) {
            append(moveNumber(positions[i]));
        }
        append(toSan(positions[i], moves[i]));
    }
    append(result);
    pgn += line + '\n';
    return pgn;
}

} // namespace theia::core
