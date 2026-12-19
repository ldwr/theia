#pragma once

#include "core/move.hpp"
#include "core/position.hpp"
#include "engine/uci_parse.hpp"

#include <chrono>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace theia::engine {

/// Identifies one search: events carry the id of the search they belong to.
using SearchId = std::uint32_t;

/// Search for a fixed time.
struct MoveTime {
    std::chrono::milliseconds time;
};

/// Search a fixed number of nodes (positions).
struct NodeLimit {
    std::uint64_t nodes;
};

/// Search to a fixed depth in plies.
struct DepthLimit {
    int plies;
};

/// Play on a clock: the engine decides how much of its time to use.
struct Clocks {
    std::chrono::milliseconds white;
    std::chrono::milliseconds black;
    std::chrono::milliseconds whiteIncrement{};
    std::chrono::milliseconds blackIncrement{};
};

/// When a search ends.
using SearchLimit = std::variant<MoveTime, NodeLimit, DepthLimit, Clocks>;

/// The engine has started and answers commands.
struct Ready {};

/// A line of play the engine currently considers, with its evaluation.
struct SearchInfo {
    SearchId search;
    int line;  ///< 1 for the best line; more with several lines.
    int depth; ///< In plies.
    Score score;
    std::uint64_t nodes;
    std::chrono::milliseconds time;
    std::vector<core::Move> pv; ///< Legal moves from the searched position.
};

/// A search has ended with the engine's choice.
struct BestMove {
    SearchId search;
    core::Move move; ///< Move::none() when the position has no legal move.
};

/// The engine stopped unexpectedly. Start a new one to continue.
struct Crashed {
    std::string reason; ///< A message fit to show the user.
};

using EngineEvent = std::variant<Ready, SearchInfo, BestMove, Crashed>;

/// A UCI chess engine running in its own process.
///
/// Every command returns at once: the engine's replies arrive as events, read by a background
/// thread. Commands given before the engine is ready are sent as soon as it is. Moves in events
/// are always legal: lines are cut at the first move that is not.
///
/// The commands and takeEvents()/waitForEvents() must be called from one thread.
class UciEngine {
public:
    /// Starts the engine program. `wake` is called, from the background thread, when events
    /// arrive while none were waiting to be taken; it may be empty.
    [[nodiscard]] static std::expected<UciEngine, std::string>
    start(const std::filesystem::path& program, std::function<void()> wake = {});

    UciEngine(UciEngine&&) noexcept;
    /// Replaces this engine: the old one is shut down as by the destructor.
    UciEngine& operator=(UciEngine&&) noexcept;
    /// Asks the engine to quit, and ends it if it has not within a second.
    ~UciEngine();

    void setOption(std::string_view name, std::string_view value);

    /// Tells the engine the next search is from a new game; any search in progress is cancelled.
    void newGame();

    /// Searches the position reached by playing `moves` (all legal) from `start`, reporting the
    /// best `lines` lines of play. A search still in progress is cancelled: no more events arrive
    /// for it.
    SearchId search(const core::Position& start, std::span<const core::Move> moves,
                    SearchLimit limit, int lines = 1);

    /// Ends the current search early; its BestMove still arrives.
    void stop();

    /// The events that have arrived, oldest first.
    [[nodiscard]] std::vector<EngineEvent> takeEvents();

    /// Like takeEvents(), but first waits up to `timeout` for at least one event.
    [[nodiscard]] std::vector<EngineEvent> waitForEvents(std::chrono::milliseconds timeout);

private:
    struct State;

    explicit UciEngine(std::unique_ptr<State> state) noexcept;

    std::unique_ptr<State> state_;
};

} // namespace theia::engine
