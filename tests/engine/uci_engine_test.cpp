#include "core/movegen.hpp"
#include "core/notation.hpp"
#include "core/position.hpp"
#include "engine/uci_engine.hpp"
#include "events.hpp"

#include <doctest/doctest.h>

#include <atomic>
#include <chrono>
#include <variant>

using namespace theia;
using namespace theia::engine;
using namespace std::chrono_literals;

namespace {

UciEngine fakeEngine(std::function<void()> wake = {}) {
    auto engine = UciEngine::start(THEIA_FAKE_ENGINE, std::move(wake));
    REQUIRE_MESSAGE(engine.has_value(), (engine ? "" : engine.error()));
    return std::move(*engine);
}

core::Position startingPosition() {
    return core::Position::startingPosition();
}

} // namespace

TEST_CASE("an engine that does not exist cannot start") {
    const auto engine = UciEngine::start("no such engine.exe");
    REQUIRE_FALSE(engine.has_value());
    CHECK(engine.error().starts_with("Cannot start the engine: "));
}

TEST_CASE("commands wait for the handshake") {
    UciEngine engine = fakeEngine();
    // Sent before the engine is ready.
    const SearchId id = engine.search(startingPosition(), {}, DepthLimit{1});
    const auto events = test::eventsUntil<BestMove>(engine);
    REQUIRE(events.size() == 3);
    CHECK(std::holds_alternative<Ready>(events[0]));
    const auto& info = std::get<SearchInfo>(events[1]);
    CHECK(info.search == id);
    CHECK(info.score == Score{.unit = Score::Unit::Centipawns, .value = 10});
    REQUIRE(info.pv.size() == 1); // the fake's illegal "a1a1" is cut off
    const auto& best = std::get<BestMove>(events[2]);
    CHECK(best.search == id);
    CHECK(best.move == info.pv[0]);
}

TEST_CASE("searches start from the given position and moves") {
    UciEngine engine = fakeEngine();
    const auto start = core::Position::fromFen("4k3/8/8/8/8/8/8/R3K3 w Q - 0 1");
    REQUIRE(start);
    const core::Move castle = *core::parseSan(*start, "O-O-O");
    engine.search(*start, std::span{&castle, 1}, DepthLimit{1});
    const auto events = test::eventsUntil<BestMove>(engine);
    const core::Position searched = start->after(castle);
    CHECK(core::legalMoves(searched).contains(std::get<BestMove>(events.back()).move));
}

TEST_CASE("several lines of play") {
    UciEngine engine = fakeEngine();
    engine.search(startingPosition(), {}, DepthLimit{1}, 3);
    int lines = 0;
    for (const EngineEvent& event : test::eventsUntil<BestMove>(engine)) {
        if (const auto* info = std::get_if<SearchInfo>(&event)) {
            CHECK(info->line == ++lines);
        }
    }
    CHECK(lines == 3);
}

TEST_CASE("a new search cancels the one in progress") {
    UciEngine engine = fakeEngine();
    // The fake searches with a time limit until told to stop.
    const SearchId first = engine.search(startingPosition(), {}, MoveTime{1h});
    const SearchId second = engine.search(startingPosition(), {}, DepthLimit{1});
    for (const EngineEvent& event : test::eventsUntil<BestMove>(engine)) {
        if (const auto* best = std::get_if<BestMove>(&event)) {
            CHECK(best->search == second);
        }
        if (const auto* info = std::get_if<SearchInfo>(&event)) {
            CHECK(info->search != first);
        }
    }
}

TEST_CASE("stop ends a search, which still reports its move") {
    UciEngine engine = fakeEngine();
    const SearchId id = engine.search(startingPosition(), {}, MoveTime{1h});
    engine.stop();
    const auto events = test::eventsUntil<BestMove>(engine);
    CHECK(std::get<BestMove>(events.back()).search == id);
}

TEST_CASE("a position without legal moves has no best move") {
    UciEngine engine = fakeEngine();
    const auto mated = core::Position::fromFen("7k/6Q1/6K1/8/8/8/8/8 b - - 0 1");
    REQUIRE(mated);
    engine.search(*mated, {}, DepthLimit{1});
    const auto events = test::eventsUntil<BestMove>(engine);
    CHECK(std::get<BestMove>(events.back()).move == core::Move::none());
}

TEST_CASE("a crash is reported") {
    UciEngine engine = fakeEngine();
    engine.setOption("Crash", "now");
    engine.search(startingPosition(), {}, DepthLimit{1});
    const auto events = test::eventsUntil<Crashed>(engine);
    CHECK(std::get<Crashed>(events.back()).reason ==
          "The engine stopped unexpectedly (exit code 3).");
}

TEST_CASE("an engine can be replaced by a new one, as after a crash") {
    UciEngine engine = fakeEngine();
    engine.setOption("Crash", "now");
    engine.search(startingPosition(), {}, DepthLimit{1});
    CHECK_FALSE(test::eventsUntil<Crashed>(engine).empty());

    engine = fakeEngine();
    engine.search(startingPosition(), {}, MoveTime{1h}); // still searching when replaced below
    CHECK_FALSE(test::eventsUntil<Ready>(engine).empty());
    engine = fakeEngine();
    engine.search(startingPosition(), {}, DepthLimit{1});
    CHECK_FALSE(test::eventsUntil<BestMove>(engine).empty());
}

TEST_CASE("the consumer is woken once per batch of events") {
    std::atomic<int> wakes = 0;
    {
        UciEngine engine = fakeEngine([&wakes] { ++wakes; });
        engine.search(startingPosition(), {}, DepthLimit{1}, 5);
        const auto events = test::eventsUntil<BestMove>(engine);
        CHECK(wakes >= 1);
        CHECK(wakes <= static_cast<int>(events.size()));
    }
}

TEST_CASE("the engine quits promptly when no longer needed") {
    const auto started = std::chrono::steady_clock::now();
    {
        UciEngine engine = fakeEngine();
        engine.search(startingPosition(), {}, MoveTime{1h});
        CHECK_FALSE(test::eventsUntil<Ready>(engine).empty());
    }
    CHECK(std::chrono::steady_clock::now() - started < 900ms);
}
