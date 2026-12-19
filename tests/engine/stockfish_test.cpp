// Tests against the real Stockfish, built by tools/build_stockfish.ps1. Skipped if it is missing.

#include "core/game.hpp"
#include "core/movegen.hpp"
#include "core/notation.hpp"
#include "core/position.hpp"
#include "engine/strength.hpp"
#include "engine/uci_engine.hpp"
#include "events.hpp"

#include <doctest/doctest.h>

#include <cstdio>
#include <variant>

using namespace theia;
using namespace theia::engine;

namespace {

// Evaluated while doctest registers the tests, where an exception could not be caught: C file
// functions never throw.
bool stockfishMissing() noexcept {
    std::FILE* file = std::fopen(THEIA_STOCKFISH, "rb");
    if (file == nullptr) {
        return true;
    }
    std::fclose(file);
    return false;
}

UciEngine stockfish() {
    auto engine = UciEngine::start(THEIA_STOCKFISH);
    REQUIRE_MESSAGE(engine.has_value(), (engine ? "" : engine.error()));
    return std::move(*engine);
}

} // namespace

TEST_SUITE("integration" * doctest::skip(stockfishMissing())) {
    TEST_CASE("Stockfish finds mate in one") {
        UciEngine engine = stockfish();
        const auto position = core::Position::fromFen("6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1");
        REQUIRE(position);
        engine.search(*position, {}, DepthLimit{10});
        const auto events = test::eventsUntil<BestMove>(engine);
        CHECK(core::toSan(*position, std::get<BestMove>(events.back()).move) == "Rd8#");

        const auto* last = std::get_if<SearchInfo>(&events[events.size() - 2]);
        REQUIRE(last != nullptr);
        CHECK(last->score == Score{.unit = Score::Unit::MateIn, .value = 1});
    }

    TEST_CASE("Stockfish reports several lines") {
        UciEngine engine = stockfish();
        engine.search(core::Position::startingPosition(), {}, DepthLimit{8}, 3);
        int deepest = 0;
        for (const EngineEvent& event : test::eventsUntil<BestMove>(engine)) {
            if (const auto* info = std::get_if<SearchInfo>(&event)) {
                CHECK(!info->pv.empty());
                deepest = std::max(deepest, info->line);
            }
        }
        CHECK(deepest == 3);
    }

    TEST_CASE("Stockfish plays a whole game against itself") {
        UciEngine engine = stockfish();
        core::Game game;
        while (!game.isOver()) {
            engine.search(game.startingPosition(), game.moves(), NodeLimit{2000});
            const auto events = test::eventsUntil<BestMove>(engine);
            REQUIRE(game.play(std::get<BestMove>(events.back()).move));
        }
        CHECK(game.moves().size() > 10);
    }

    TEST_CASE("Stockfish plays at every level") {
        UciEngine engine = stockfish();
        for (const Level& level : levels()) {
            CAPTURE(level.name);
            applyLevel(engine, level);
            engine.search(core::Position::startingPosition(), {}, NodeLimit{2000});
            const auto events = test::eventsUntil<BestMove>(engine);
            CHECK(std::get<BestMove>(events.back()).move != core::Move::none());
        }
    }
}
