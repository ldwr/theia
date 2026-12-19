#include "engine/uci_parse.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <system_error>

namespace theia::engine {
namespace {

/// The words of a line, one at a time.
class Words {
public:
    explicit Words(std::string_view text) noexcept : rest_(text) {}

    /// The next word, or an empty view at the end of the line.
    [[nodiscard]] std::string_view next() noexcept {
        skipSpace();
        const std::string_view word = rest_.substr(0, rest_.find_first_of(kSpace));
        rest_.remove_prefix(word.size());
        return word;
    }

    /// Everything not yet read, from the next word on.
    [[nodiscard]] std::string_view rest() noexcept {
        skipSpace();
        return rest_;
    }

private:
    static constexpr std::string_view kSpace = " \t";

    void skipSpace() noexcept {
        rest_.remove_prefix(std::min(rest_.find_first_not_of(kSpace), rest_.size()));
    }

    std::string_view rest_;
};

/// Reads the next word as a number into `into`; false if it is not one.
template <typename Number>
[[nodiscard]] bool readNumber(Words& words, Number& into) noexcept {
    const std::string_view word = words.next();
    const auto [stop, error] = std::from_chars(word.data(), word.data() + word.size(), into);
    return error == std::errc{} && stop == word.data() + word.size();
}

/// Reads "cp <n>" or "mate <n>".
[[nodiscard]] bool readScore(Words& words, Score& into) noexcept {
    const std::string_view unit = words.next();
    if (unit != "cp" && unit != "mate") {
        return false;
    }
    into.unit = unit == "cp" ? Score::Unit::Centipawns : Score::Unit::MateIn;
    return readNumber(words, into.value);
}

/// An info line is kept only if it has a final score and a line of play. Other keys (seldepth,
/// nps, hashfull, wdl, currmove...) are skipped a word at a time: none of their values is a key.
UciLine parseInfo(Words words) noexcept {
    UciInfo info;
    bool scored = false;
    std::int64_t milliseconds = 0;
    for (std::string_view key = words.next(); !key.empty(); key = words.next()) {
        bool valid = true;
        if (key == "pv") {
            info.pv = words.rest();
            break;
        }
        if (key == "string" || key == "lowerbound" || key == "upperbound") {
            return UciIgnored{}; // A message, or a provisional score from an unfinished search.
        }
        if (key == "score") {
            valid = readScore(words, info.score);
            scored = true;
        } else if (key == "multipv") {
            valid = readNumber(words, info.line);
        } else if (key == "depth") {
            valid = readNumber(words, info.depth);
        } else if (key == "nodes") {
            valid = readNumber(words, info.nodes);
        } else if (key == "time") {
            valid = readNumber(words, milliseconds);
        }
        if (!valid) {
            return UciIgnored{};
        }
    }
    if (!scored || info.pv.empty()) {
        return UciIgnored{};
    }
    info.time = std::chrono::milliseconds{milliseconds};
    return info;
}

} // namespace

UciLine parseUciLine(std::string_view line) noexcept {
    Words words{line};
    const std::string_view command = words.next();
    if (command == "info") {
        return parseInfo(words);
    }
    if (command == "bestmove") {
        const std::string_view move = words.next();
        return move.empty() ? UciLine{UciIgnored{}} : UciLine{UciBestMove{move}};
    }
    if (command == "uciok") {
        return UciOk{};
    }
    if (command == "readyok") {
        return ReadyOk{};
    }
    return UciIgnored{};
}

} // namespace theia::engine
