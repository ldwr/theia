#include "engine/uci_engine.hpp"

#include "core/notation.hpp"
#include "engine/process.hpp"

#include <array>
#include <condition_variable>
#include <deque>
#include <format>
#include <mutex>
#include <ranges>
#include <thread>
#include <utility>

namespace theia::engine {
namespace {

using namespace std::chrono_literals;

/// How long the engine gets to quit when asked before it is ended.
constexpr auto kQuitTimeout = 1s;

template <typename... Visitors>
struct Overloaded : Visitors... {
    using Visitors::operator()...;
};

std::string positionCommand(const core::Position& start, std::span<const core::Move> moves) {
    std::string command = start == core::Position::startingPosition()
                              ? std::string{"position startpos"}
                              : std::format("position fen {}", start.fen());
    if (!moves.empty()) {
        command += " moves";
        for (const core::Move move : moves) {
            command += ' ';
            command += core::toUci(move);
        }
    }
    command += '\n';
    return command;
}

std::string goCommand(const SearchLimit& searchLimit) {
    return std::visit(
        Overloaded{
            [](MoveTime limit) { return std::format("go movetime {}\n", limit.time.count()); },
            [](NodeLimit limit) { return std::format("go nodes {}\n", limit.nodes); },
            [](DepthLimit limit) { return std::format("go depth {}\n", limit.plies); },
            [](const Clocks& clocks) {
                return std::format("go wtime {} btime {} winc {} binc {}\n", clocks.white.count(),
                                   clocks.black.count(), clocks.whiteIncrement.count(),
                                   clocks.blackIncrement.count());
            },
        },
        searchLimit);
}

/// The moves of `line` (UCI notation, separated by spaces) up to the first that is not legal.
std::vector<core::Move> legalLine(core::Position position, std::string_view line) {
    std::vector<core::Move> moves;
    for (const auto word : std::views::split(line, ' ')) {
        const auto move = core::parseUci(position, std::string_view{word});
        if (!move) {
            break;
        }
        moves.push_back(*move);
        position = position.after(*move);
    }
    return moves;
}

std::string crashReason(std::optional<std::uint32_t> exitCode) {
    if (!exitCode) {
        return "The engine stopped responding.";
    }
    // Windows reports a crash as an NTSTATUS code such as 0xC0000005, best read in hexadecimal.
    return *exitCode >= 0x80000000U
               ? std::format("The engine crashed (exit code {:#010x}).", *exitCode)
               : std::format("The engine stopped unexpectedly (exit code {}).", *exitCode);
}

/// A search sent to the engine whose BestMove has not arrived yet.
struct PendingSearch {
    SearchId id;
    core::Position position; ///< The searched position, against which moves are checked.
    bool cancelled = false;  ///< Superseded: its results are dropped.
};

} // namespace

struct UciEngine::State {
    State(Process started, std::function<void()> wakeUp)
        : process(std::move(started)), wake(std::move(wakeUp)) {}

    State(const State&) = delete;
    State& operator=(const State&) = delete;

    /// Asks the engine to quit, ends it if it has not within kQuitTimeout, and joins the reader.
    ~State() {
        {
            const std::scoped_lock lock{mutex};
            quitting = true;
            process.write("quit\n");
        }
        if (!process.waitForExit(kQuitTimeout)) {
            process.terminate();
        }
        if (reader.joinable()) {
            reader.join();
        }
    }

    /// Sends `commands` now, or once the engine is ready. Requires `mutex`.
    void send(std::string_view commands) {
        if (ready) {
            process.write(commands);
        } else {
            unsent += commands;
        }
    }

    /// Cancels every search in progress. Requires `mutex`.
    void cancelSearches() {
        if (!searches.empty() && !searches.back().cancelled) {
            send("stop\n");
        }
        for (PendingSearch& search : searches) {
            search.cancelled = true;
        }
    }

    /// Queues `event`, then releases `lock` and wakes the consumer if the queue was empty.
    void deliver(std::unique_lock<std::mutex>& lock, EngineEvent event) {
        const bool first = events.empty();
        events.push_back(std::move(event));
        lock.unlock();
        eventsArrived.notify_one();
        if (first && wake) {
            wake();
        }
    }

    /// The background thread: reads the engine's output line by line until it ends.
    void readOutput() {
        std::string received;
        std::array<char, 4096> buffer{};
        while (const std::size_t count = process.read(buffer)) {
            received.append(buffer.data(), count);
            std::size_t start = 0;
            for (std::size_t end = received.find('\n'); end != std::string::npos;
                 end = received.find('\n', start)) {
                std::string_view line{received.data() + start, end - start};
                if (line.ends_with('\r')) {
                    line.remove_suffix(1);
                }
                handle(line);
                start = end + 1;
            }
            received.erase(0, start);
        }

        process.waitForExit(kQuitTimeout);
        std::unique_lock lock{mutex};
        if (!quitting) {
            deliver(lock, Crashed{crashReason(process.exitCode())});
        }
    }

    void handle(std::string_view line) {
        std::visit(Overloaded{
                       [](UciIgnored) {},
                       [this](UciOk) {
                           const std::scoped_lock lock{mutex};
                           process.write("isready\n");
                       },
                       [this](ReadyOk) { onReady(); },
                       [this](const UciInfo& info) { onInfo(info); },
                       [this](UciBestMove best) { onBestMove(best); },
                   },
                   parseUciLine(line));
    }

    void onReady() {
        std::unique_lock lock{mutex};
        if (ready || quitting) {
            return;
        }
        ready = true;
        process.write(std::exchange(unsent, {}));
        deliver(lock, Ready{});
    }

    void onInfo(const UciInfo& info) {
        std::unique_lock lock{mutex};
        if (searches.empty() || searches.front().cancelled) {
            return;
        }
        const PendingSearch& search = searches.front();
        deliver(lock, SearchInfo{.search = search.id,
                                 .line = info.line,
                                 .depth = info.depth,
                                 .score = info.score,
                                 .nodes = info.nodes,
                                 .time = info.time,
                                 .pv = legalLine(search.position, info.pv)});
    }

    void onBestMove(UciBestMove best) {
        std::unique_lock lock{mutex};
        if (searches.empty()) {
            return;
        }
        const PendingSearch search = searches.front();
        searches.pop_front();
        if (!search.cancelled) {
            const auto move = core::parseUci(search.position, best.move);
            deliver(lock, BestMove{.search = search.id, .move = move.value_or(core::Move::none())});
        }
    }

    Process process;
    std::function<void()> wake;

    std::mutex mutex; // Guards everything below it, and every write to the engine.
    std::condition_variable eventsArrived;
    std::vector<EngineEvent> events;
    std::deque<PendingSearch> searches; // In the order they were sent.
    std::string unsent;                 // Commands given before the engine was ready.
    bool ready = false;
    bool quitting = false;

    // Used only by the thread giving commands.
    SearchId lastSearch = 0;
    int lines = 1;

    std::thread reader;
};

std::expected<UciEngine, std::string> UciEngine::start(const std::filesystem::path& program,
                                                       std::function<void()> wake) {
    auto process = Process::start(program);
    if (!process) {
        return std::unexpected(process.error());
    }
    auto state = std::make_unique<State>(std::move(*process), std::move(wake));
    state->process.write("uci\n");
    state->reader = std::thread{[&state = *state] { state.readOutput(); }};
    return UciEngine{std::move(state)};
}

UciEngine::UciEngine(std::unique_ptr<State> state) noexcept : state_(std::move(state)) {}
UciEngine::UciEngine(UciEngine&&) noexcept = default;
UciEngine& UciEngine::operator=(UciEngine&&) noexcept = default;
UciEngine::~UciEngine() = default;

void UciEngine::setOption(std::string_view name, std::string_view value) {
    const std::scoped_lock lock{state_->mutex};
    state_->send(std::format("setoption name {} value {}\n", name, value));
}

void UciEngine::newGame() {
    const std::scoped_lock lock{state_->mutex};
    state_->cancelSearches();
    state_->send("ucinewgame\n");
}

SearchId UciEngine::search(const core::Position& start, std::span<const core::Move> moves,
                           SearchLimit limit, int lines) {
    State& state = *state_;
    core::Position position = start;
    for (const core::Move move : moves) {
        position = position.after(move);
    }

    std::string commands;
    if (lines != state.lines) {
        commands = std::format("setoption name MultiPV value {}\n", lines);
        state.lines = lines;
    }
    commands += positionCommand(start, moves);
    commands += goCommand(limit);

    const SearchId id = ++state.lastSearch;
    const std::scoped_lock lock{state.mutex};
    state.cancelSearches();
    state.searches.push_back({.id = id, .position = position});
    state.send(commands);
    return id;
}

void UciEngine::stop() {
    const std::scoped_lock lock{state_->mutex};
    if (!state_->searches.empty() && !state_->searches.back().cancelled) {
        state_->send("stop\n");
    }
}

std::vector<EngineEvent> UciEngine::takeEvents() {
    const std::scoped_lock lock{state_->mutex};
    return std::exchange(state_->events, {});
}

std::vector<EngineEvent> UciEngine::waitForEvents(std::chrono::milliseconds timeout) {
    std::unique_lock lock{state_->mutex};
    state_->eventsArrived.wait_for(lock, timeout, [this] { return !state_->events.empty(); });
    return std::exchange(state_->events, {});
}

} // namespace theia::engine
