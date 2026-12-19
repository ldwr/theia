#include "engine/uci_parse.hpp"

#include <doctest/doctest.h>

#include <chrono>
#include <variant>

using namespace theia::engine;
using namespace std::chrono_literals;

namespace {

bool ignored(std::string_view line) {
    return std::holds_alternative<UciIgnored>(parseUciLine(line));
}

} // namespace

// The lines are as Stockfish 19 prints them.
TEST_CASE("handshake replies") {
    CHECK(parseUciLine("uciok") == UciLine{UciOk{}});
    CHECK(parseUciLine("readyok") == UciLine{ReadyOk{}});
    CHECK(ignored("id name Stockfish 19"));
    CHECK(ignored("option name Threads type spin default 1 min 1 max 1024"));
    CHECK(ignored(""));
}

TEST_CASE("info lines with a score and a line of play") {
    CHECK(parseUciLine("info depth 18 seldepth 25 multipv 2 score cp -31 wdl 12 950 38 nodes "
                       "1043525 nps 1653764 hashfull 395 tbhits 0 time 631 pv e7e5 g1f3 b8c6") ==
          UciLine{UciInfo{.line = 2,
                          .depth = 18,
                          .score = {.unit = Score::Unit::Centipawns, .value = -31},
                          .nodes = 1043525,
                          .time = 631ms,
                          .pv = "e7e5 g1f3 b8c6"}});
    CHECK(parseUciLine("info depth 5 seldepth 2 multipv 1 score mate -1 nodes 410 nps 205000 "
                       "time 2 pv g8h8") ==
          UciLine{UciInfo{.line = 1,
                          .depth = 5,
                          .score = {.unit = Score::Unit::MateIn, .value = -1},
                          .nodes = 410,
                          .time = 2ms,
                          .pv = "g8h8"}});
}

TEST_CASE("info lines that are not results are ignored") {
    CHECK(ignored("info string NNUE evaluation using nn-1a298aa575a0.nnue enabled"));
    CHECK(ignored("info depth 12 currmove e2e4 currmovenumber 1"));
    CHECK(ignored(
        "info depth 20 seldepth 30 multipv 1 score cp 25 lowerbound nodes 1 time 9 pv e2e4"));
    CHECK(ignored(
        "info depth 20 seldepth 30 multipv 1 score cp 25 upperbound nodes 1 time 9 pv e2e4"));
    CHECK(ignored("info depth 0 score mate 0")); // checkmated: no line of play
    CHECK(ignored("info depth x score cp 10 pv e2e4"));
    CHECK(ignored("info depth 3 score pawns 10 pv e2e4"));
}

TEST_CASE("bestmove") {
    CHECK(parseUciLine("bestmove e2e4 ponder e7e5") == UciLine{UciBestMove{"e2e4"}});
    CHECK(parseUciLine("bestmove e7e8q") == UciLine{UciBestMove{"e7e8q"}});
    CHECK(parseUciLine("bestmove (none)") == UciLine{UciBestMove{"(none)"}});
    CHECK(ignored("bestmove"));
}

TEST_CASE("spacing is flexible") {
    CHECK(parseUciLine("  bestmove \t g1f3  ") == UciLine{UciBestMove{"g1f3"}});
    const auto info = parseUciLine("info  score  cp 7   pv  d2d4 d7d5");
    REQUIRE(std::holds_alternative<UciInfo>(info));
    CHECK(std::get<UciInfo>(info).pv == "d2d4 d7d5");
}
