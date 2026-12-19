#pragma once

#include <chrono>
#include <cstdint>
#include <string_view>
#include <variant>

namespace theia::engine {

/// An engine's evaluation, from the point of view of the side to move.
struct Score {
    enum class Unit : std::uint8_t {
        Centipawns,
        MateIn, ///< Moves until mate; negative when the side to move is being mated.
    };

    Unit unit = Unit::Centipawns;
    int value = 0;

    friend constexpr bool operator==(Score, Score) noexcept = default;
};

/// "uciok": the engine has listed its identity and options.
struct UciOk {
    friend constexpr bool operator==(UciOk, UciOk) noexcept = default;
};

/// "readyok": the engine has finished everything it was asked to do so far.
struct ReadyOk {
    friend constexpr bool operator==(ReadyOk, ReadyOk) noexcept = default;
};

/// An "info" line that reports a scored line of play.
struct UciInfo {
    int line = 1; ///< 1 for the best line; more with MultiPV.
    int depth = 0;
    Score score;
    std::uint64_t nodes = 0;
    std::chrono::milliseconds time{};
    std::string_view pv; ///< The moves in UCI notation, separated by spaces.

    friend constexpr bool operator==(const UciInfo&, const UciInfo&) noexcept = default;
};

/// "bestmove": the search has ended.
struct UciBestMove {
    std::string_view move; ///< In UCI notation; "(none)" or "0000" when there is no legal move.

    friend constexpr bool operator==(UciBestMove, UciBestMove) noexcept = default;
};

/// Anything else: identity, options, progress reports, provisional scores, unknown lines.
struct UciIgnored {
    friend constexpr bool operator==(UciIgnored, UciIgnored) noexcept = default;
};

using UciLine = std::variant<UciIgnored, UciOk, ReadyOk, UciInfo, UciBestMove>;

/// Reads one line of engine output (without its line break). The views in the result point into
/// `line`.
[[nodiscard]] UciLine parseUciLine(std::string_view line) noexcept;

} // namespace theia::engine
