// A minimal UCI engine for testing the engine client without Stockfish. It plays its first legal
// move, and behaves in ways a test can ask for:
//
//   go movetime <ms>             waits for "stop" before answering (a search in progress)
//   go <anything else>           answers at once
//   setoption name MultiPV ...   reports that many lines
//   setoption name Crash ...     exits with code 3 at the next "go"
//
// Each line of play it reports ends with an illegal move, which the client must cut off.

#include "core/movegen.hpp"
#include "core/notation.hpp"
#include "core/position.hpp"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>

using namespace theia::core;

namespace {

void send(std::string_view line) {
    std::cout << line << '\n' << std::flush;
}

/// The position named by "position startpos|fen <fen> [moves <move>...]".
Position readPosition(std::string_view command) {
    const std::size_t movesAt = command.find(" moves ");
    const std::string_view setup = command.substr(0, movesAt);
    Position position = Position::startingPosition();
    if (const std::size_t fenAt = setup.find("fen "); fenAt != std::string_view::npos) {
        position = *Position::fromFen(setup.substr(fenAt + 4));
    }
    if (movesAt != std::string_view::npos) {
        std::string_view moves = command.substr(movesAt + 7);
        while (!moves.empty()) {
            const std::size_t end = std::min(moves.find(' '), moves.size());
            position = position.after(*parseUci(position, moves.substr(0, end)));
            moves.remove_prefix(std::min(end + 1, moves.size()));
        }
    }
    return position;
}

void answer(const Position& position, int lines) {
    const MoveList moves = legalMoves(position);
    if (moves.empty()) {
        send("info depth 0 score mate 0");
        send("bestmove (none)");
        return;
    }
    for (int line = 1; line <= std::min<int>(lines, static_cast<int>(moves.size())); ++line) {
        const Move move = moves[static_cast<std::size_t>(line - 1)];
        send("info depth 1 seldepth 1 multipv " + std::to_string(line) + " score cp " +
             std::to_string(10 * line) + " nodes 20 nps 1000 time 2 pv " + toUci(move) + " a1a1");
    }
    send("bestmove " + toUci(moves[0]));
}

} // namespace

int main() {
    constexpr std::string_view kSetLines = "setoption name MultiPV value ";
    Position position = Position::startingPosition();
    int lines = 1;
    bool crash = false;
    for (std::string line; std::getline(std::cin, line);) {
        const std::string_view command = line;
        if (command == "uci") {
            send("id name Fake");
            send("option name MultiPV type spin default 1 min 1 max 500");
            send("uciok");
        } else if (command == "isready") {
            send("readyok");
        } else if (command.starts_with(kSetLines)) {
            const std::string_view count = command.substr(kSetLines.size());
            std::from_chars(count.data(), count.data() + count.size(), lines);
        } else if (command.starts_with("setoption name Crash")) {
            crash = true;
        } else if (command.starts_with("position")) {
            position = readPosition(command);
        } else if (command.starts_with("go")) {
            if (crash) {
                std::_Exit(3);
            }
            if (command.starts_with("go movetime")) {
                while (std::getline(std::cin, line) && line != "stop") {
                    if (line == "quit") {
                        return 0;
                    }
                }
            }
            answer(position, lines);
        } else if (command == "quit") {
            return 0;
        }
    }
}
