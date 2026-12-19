#include "app/opponent.hpp"

#include <utility>
#include <variant>

namespace theia::app {
namespace {

/// How often an engine that keeps stopping is restarted within one game.
constexpr int kMaxRestarts = 3;

} // namespace

Opponent::Opponent(std::filesystem::path program, std::function<void()> wake)
    : program_(std::move(program)), wake_(std::move(wake)), level_(engine::levels().front()) {}

void Opponent::newGame(const engine::Level& level) {
    level_ = level;
    search_.reset();
    problem_.clear();
    restarts_ = 0;
    if (engine_) {
        engine_->newGame();
        engine::applyLevel(*engine_, level_);
    }
}

void Opponent::think(const core::Game& game) {
    problem_.clear();
    if (engine::UciEngine* engine = runningEngine()) {
        search_ = engine->search(game.startingPosition(), game.moves(),
                                 engine::MoveTime{level_.moveTime});
    }
}

void Opponent::cancel() {
    problem_.clear();
    if (search_ && engine_) {
        engine_->stop();
    }
    search_.reset();
}

std::optional<core::Move> Opponent::takeMove(const core::Game& game) {
    if (!engine_) {
        return std::nullopt;
    }
    std::optional<core::Move> move;
    std::optional<std::string> crash;
    for (const engine::EngineEvent& event : engine_->takeEvents()) {
        if (const auto* best = std::get_if<engine::BestMove>(&event)) {
            if (search_ != best->search) {
                continue;
            }
            search_.reset();
            if (best->move == core::Move::none()) {
                problem_ = "The engine found no move.";
            } else {
                move = best->move;
            }
        } else if (const auto* crashed = std::get_if<engine::Crashed>(&event)) {
            crash = crashed->reason;
        }
    }
    if (crash) {
        engine_.reset(); // The next think() starts it again.
        if (std::exchange(search_, std::nullopt)) {
            if (restarts_++ < kMaxRestarts) {
                think(game);
            } else {
                problem_ = *crash;
            }
        }
    }
    return move;
}

engine::UciEngine* Opponent::runningEngine() {
    if (!engine_) {
        auto started = engine::UciEngine::start(program_, wake_);
        if (!started) {
            problem_ = started.error();
            return nullptr;
        }
        engine_ = std::move(*started);
        engine::applyLevel(*engine_, level_);
    }
    return &*engine_;
}

} // namespace theia::app
