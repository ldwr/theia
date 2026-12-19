// theia_cli: chess against a UCI engine in the console, or the engine against itself.
//
//   theia_cli [--white | --black | --self] [--movetime <ms>] [--elo <rating>] [--fen <fen>]
//             [--engine <path>]
//
// You play by typing moves in algebraic ("Nf3", "exd5", "O-O") or UCI ("g1f3") notation, or
// "resign". If the engine stops unexpectedly, it is restarted and asked again.

#include "core/game.hpp"
#include "core/notation.hpp"
#include "core/pgn.hpp"
#include "core/position.hpp"
#include "engine/uci_engine.hpp"

#include <array>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <expected>
#include <filesystem>
#include <format>
#include <iostream>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

using namespace theia;
using namespace std::chrono_literals;

namespace {

/// How long a search may take beyond its time limit before the engine counts as hung.
constexpr auto kAnswerGrace = 10s;
/// How often a crashed engine is restarted within one game.
constexpr int kMaxRestarts = 3;

template <typename... Args>
void say(std::format_string<Args...> format, Args&&... args) {
    const std::string text = std::format(format, std::forward<Args>(args)...);
    std::fwrite(text.data(), 1, text.size(), stdout);
    std::fflush(stdout);
}

constexpr std::string_view kUsage =
    "usage: theia_cli [--white | --black | --self] [--movetime <ms>] [--elo <rating>]\n"
    "                 [--fen <fen>] [--engine <path>]\n";

enum class Mode : std::uint8_t { White, Black, Self };

struct Options {
    Mode mode = Mode::White;
    std::chrono::milliseconds moveTime = 500ms;
    std::optional<int> elo;
    core::Position start = core::Position::startingPosition();
    std::filesystem::path engine;
};

std::optional<int> readNumber(std::string_view text) {
    int value = 0;
    const auto [stop, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || stop != text.data() + text.size()) {
        return std::nullopt;
    }
    return value;
}

std::optional<Mode> readMode(std::string_view option) {
    if (option == "--white") {
        return Mode::White;
    }
    if (option == "--black") {
        return Mode::Black;
    }
    if (option == "--self") {
        return Mode::Self;
    }
    return std::nullopt;
}

std::expected<Options, std::string> readOptions(std::span<char*> arguments) {
    Options options;
    options.engine = std::filesystem::path{arguments[0]}.parent_path() / "stockfish.exe";
    for (std::size_t i = 1; i < arguments.size(); ++i) {
        const std::string_view name = arguments[i];
        if (const auto mode = readMode(name)) {
            options.mode = *mode;
            continue;
        }
        if (i + 1 == arguments.size()) {
            return std::unexpected(std::format("'{}' needs a value.", name));
        }
        const std::string_view value = arguments[++i];
        if (name == "--movetime" || name == "--elo") {
            const auto number = readNumber(value);
            if (!number || *number <= 0) {
                return std::unexpected(std::format("'{}' is not a valid {}.", value, name));
            }
            if (name == "--movetime") {
                options.moveTime = std::chrono::milliseconds{*number};
            } else {
                options.elo = number;
            }
        } else if (name == "--fen") {
            auto position = core::Position::fromFen(value);
            if (!position) {
                return std::unexpected(position.error().message);
            }
            options.start = *position;
        } else if (name == "--engine") {
            options.engine = value;
        } else {
            return std::unexpected(std::format("Unknown option '{}'.", name));
        }
    }
    return options;
}

/// The board as text, seen from `side`.
std::string drawBoard(const core::Position& position, core::Color side) {
    constexpr std::string_view kPieces = "PNBRQKpnbrqk";
    std::string board = "  +-----------------+\n";
    for (int row = 0; row < 8; ++row) {
        const int rank = side == core::Color::White ? 7 - row : row;
        board += std::format("{} |", rank + 1);
        for (int column = 0; column < 8; ++column) {
            const int file = side == core::Color::White ? column : 7 - column;
            const core::Piece piece = position.pieceOn(
                core::makeSquare(static_cast<core::File>(file), static_cast<core::Rank>(rank)));
            board += ' ';
            board += piece == core::Piece::None ? '.' : kPieces[core::toIndex(piece)];
        }
        board += " |\n";
    }
    board += "  +-----------------+\n";
    board += side == core::Color::White ? "    a b c d e f g h\n" : "    h g f e d c b a\n";
    return board;
}

/// "+0.35" or "#-3", from White's point of view.
std::string describeScore(engine::Score score, core::Color sideToMove) {
    const int sign = sideToMove == core::Color::White ? 1 : -1;
    if (score.unit == engine::Score::Unit::MateIn) {
        return std::format("#{}", sign * score.value);
    }
    return std::format("{:+.2f}", sign * score.value / 100.0);
}

std::string describeOutcome(core::GameOutcome outcome) {
    using enum core::Termination;
    const std::string_view winner =
        outcome.result == core::GameResult::WhiteWins ? "White" : "Black";
    switch (outcome.termination) {
    case Checkmate:
        return std::format("{} wins by checkmate.", winner);
    case Resignation:
        return std::format("{} wins by resignation.", winner);
    case Timeout:
        return std::format("{} wins on time.", winner);
    case Stalemate:
        return "Draw by stalemate.";
    case InsufficientMaterial:
        return "Draw: neither side can checkmate.";
    case ThreefoldRepetition:
        return "Draw by threefold repetition.";
    case FivefoldRepetition:
        return "Draw by fivefold repetition.";
    case FiftyMoveRule:
        return "Draw by the fifty-move rule.";
    case SeventyFiveMoveRule:
        return "Draw by the seventy-five-move rule.";
    case DrawAgreement:
        return "Draw by agreement.";
    case None:
    case Unspecified:
        break;
    }
    return "The game ended.";
}

/// The engine, restarted if it stops unexpectedly.
class Opponent {
public:
    static std::expected<Opponent, std::string> start(const Options& options) {
        auto engine = startEngine(options);
        if (!engine) {
            return std::unexpected(engine.error());
        }
        return Opponent{options, std::move(*engine)};
    }

    /// The engine's move in the game's current position, announced with its evaluation.
    std::expected<core::Move, std::string> reply(const core::Game& game) {
        for (int restarts = 0;; ++restarts) {
            engine_.search(game.startingPosition(), game.moves(),
                           engine::MoveTime{options_.moveTime});
            auto move = awaitMove(game.position());
            if (move || restarts == kMaxRestarts) {
                return move;
            }
            say("{} Restarting it.\n", move.error());
            auto restarted = startEngine(options_);
            if (!restarted) {
                return std::unexpected(restarted.error());
            }
            engine_ = std::move(*restarted);
        }
    }

private:
    Opponent(Options options, engine::UciEngine engine)
        : options_(std::move(options)), engine_(std::move(engine)) {}

    static std::expected<engine::UciEngine, std::string> startEngine(const Options& options) {
        auto engine = engine::UciEngine::start(options.engine);
        if (engine && options.elo) {
            engine->setOption("UCI_LimitStrength", "true");
            engine->setOption("UCI_Elo", std::to_string(*options.elo));
        }
        return engine;
    }

    std::expected<core::Move, std::string> awaitMove(const core::Position& position) {
        std::optional<engine::SearchInfo> best;
        while (true) {
            const auto events = engine_.waitForEvents(options_.moveTime + kAnswerGrace);
            if (events.empty()) {
                return std::unexpected("The engine did not answer.");
            }
            for (const engine::EngineEvent& event : events) {
                if (const auto* info = std::get_if<engine::SearchInfo>(&event);
                    info && info->line == 1) {
                    best = *info;
                } else if (const auto* crash = std::get_if<engine::Crashed>(&event)) {
                    return std::unexpected(crash->reason);
                } else if (const auto* chosen = std::get_if<engine::BestMove>(&event)) {
                    if (chosen->move == core::Move::none()) {
                        return std::unexpected("The engine found no move.");
                    }
                    say("{}", core::toSan(position, chosen->move));
                    if (best) {
                        say("   ({}, depth {})", describeScore(best->score, position.sideToMove()),
                            best->depth);
                    }
                    say("\n");
                    return chosen->move;
                }
            }
        }
    }

    Options options_;
    engine::UciEngine engine_;
};

std::string moveNumber(const core::Position& position) {
    return std::format("{}.{}", position.fullmoveNumber(),
                       position.sideToMove() == core::Color::White ? "" : "..");
}

/// Asks the player for a move until a legal one is played; false if they quit.
bool playerMoves(core::Game& game, core::Color player) {
    say("\n{}", drawBoard(game.position(), player));
    while (true) {
        say("{} Your move: ", moveNumber(game.position()));
        std::string line;
        if (!std::getline(std::cin, line)) {
            return false;
        }
        if (line == "resign") {
            game.resign(player);
            return true;
        }
        const auto move = core::parseSan(game.position(), line);
        if (move && game.play(*move)) {
            return true;
        }
        say("{}\n", move ? "That move cannot be played now." : move.error().message);
    }
}

/// Plays one game; returns the exit code.
int play(std::span<char*> arguments) {
    const auto options = readOptions(arguments);
    if (!options) {
        say("{}\n{}", options.error(), kUsage);
        return 2;
    }
    auto opponent = Opponent::start(*options);
    if (!opponent) {
        say("{}\n", opponent.error());
        return 1;
    }

    core::Game game{options->start};
    while (!game.isOver()) {
        const core::Color toMove = game.position().sideToMove();
        const bool playerToMove = (options->mode == Mode::White && toMove == core::Color::White) ||
                                  (options->mode == Mode::Black && toMove == core::Color::Black);
        if (playerToMove) {
            if (!playerMoves(game, toMove)) {
                return 0;
            }
            continue;
        }
        say("{} ", moveNumber(game.position()));
        const auto move = opponent->reply(game);
        if (!move) {
            say("{}\n", move.error());
            return 1;
        }
        if (!game.play(*move)) {
            say("The engine chose a move that cannot be played.\n");
            return 1;
        }
    }

    const std::string engineName =
        options->elo ? std::format("Stockfish ({})", *options->elo) : "Stockfish";
    const std::array<core::PgnTag, 2> players = {{
        {"White", options->mode == Mode::White ? "You" : engineName},
        {"Black", options->mode == Mode::Black ? "You" : engineName},
    }};
    say("\n{}\n{}\n\n{}",
        drawBoard(game.position(),
                  options->mode == Mode::Black ? core::Color::Black : core::Color::White),
        describeOutcome(game.outcome()), core::writePgn(game, players));
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    try {
        return play(std::span{argv, static_cast<std::size_t>(argc)});
    } catch (const std::exception& error) {
        std::fprintf(stderr, "theia_cli: %s\n", error.what());
        return 1;
    }
}
