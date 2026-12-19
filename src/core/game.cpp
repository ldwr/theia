#include "core/game.hpp"

#include "core/bitboard.hpp"
#include "core/movegen.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace theia::core {
namespace {

constexpr std::size_t kTypicalGameLength = 256;

GameOutcome winFor(Color winner, Termination termination) noexcept {
    return {winner == Color::White ? GameResult::WhiteWins : GameResult::BlackWins, termination};
}

GameOutcome drawBy(Termination termination) noexcept {
    return {GameResult::Draw, termination};
}

} // namespace

std::string_view describe(GameOutcome outcome) noexcept {
    const bool whiteWins = outcome.result == GameResult::WhiteWins;
    switch (outcome.termination) {
    case Termination::None:
        return "";
    case Termination::Checkmate:
        return whiteWins ? "White wins by checkmate." : "Black wins by checkmate.";
    case Termination::Resignation:
        return whiteWins ? "White wins by resignation." : "Black wins by resignation.";
    case Termination::Timeout:
        if (outcome.result == GameResult::Draw) {
            return "Draw: time ran out, but the opponent cannot checkmate.";
        }
        return whiteWins ? "White wins on time." : "Black wins on time.";
    case Termination::Stalemate:
        return "Draw by stalemate.";
    case Termination::InsufficientMaterial:
        return "Draw: neither side can checkmate.";
    case Termination::ThreefoldRepetition:
        return "Draw by threefold repetition.";
    case Termination::FivefoldRepetition:
        return "Draw by fivefold repetition.";
    case Termination::FiftyMoveRule:
        return "Draw by the fifty-move rule.";
    case Termination::SeventyFiveMoveRule:
        return "Draw by the seventy-five-move rule.";
    case Termination::DrawAgreement:
        return "Draw by agreement.";
    case Termination::Unspecified:
        if (outcome.result == GameResult::Draw) {
            return "Draw.";
        }
        return whiteWins ? "White wins." : "Black wins.";
    }
    std::unreachable();
}

bool lacksMatingMaterial(const Position& position, Color color) noexcept {
    const Bitboard ours = position.pieces(color);
    const Bitboard theirs = position.pieces(~color);
    const Bitboard majorsAndPawns = position.pieces(PieceType::Pawn) |
                                    position.pieces(PieceType::Rook) |
                                    position.pieces(PieceType::Queen);
    if ((ours & majorsAndPawns) != 0) {
        return false;
    }
    // A lone knight mates only with help: an opponent's pawn, knight, bishop or rook hemming its
    // own king in.
    if ((ours & position.pieces(PieceType::Knight)) != 0) {
        const Bitboard blockers =
            theirs & ~position.pieces(PieceType::King) & ~position.pieces(PieceType::Queen);
        return popcount(ours) <= 2 && blockers == 0;
    }
    // Bishops mate only if bishops of both square colours, a knight or a pawn are on the board.
    if ((ours & position.pieces(PieceType::Bishop)) != 0) {
        const Bitboard bishops = position.pieces(PieceType::Bishop);
        const bool oneSquareColor = (bishops & kLightSquares) == 0 || (bishops & kDarkSquares) == 0;
        return oneSquareColor && position.pieces(PieceType::Pawn) == 0 &&
               position.pieces(PieceType::Knight) == 0;
    }
    return true;
}

Game::Game(const Position& start, DrawClaims drawClaims) : drawClaims_(drawClaims) {
    positions_.reserve(kTypicalGameLength);
    moves_.reserve(kTypicalGameLength);
    positions_.push_back(start);
    updateOutcome();
}

bool Game::play(Move move) {
    if (isOver() || !legalMoves(position()).contains(move)) {
        return false;
    }
    positions_.push_back(position().after(move));
    moves_.push_back(move);
    updateOutcome();
    return true;
}

void Game::undo() {
    if (moves_.empty()) {
        return;
    }
    moves_.pop_back();
    positions_.pop_back();
    updateOutcome();
}

void Game::resign(Color side) {
    if (!isOver()) {
        outcome_ = winFor(~side, Termination::Resignation);
    }
}

void Game::agreeDraw() {
    if (!isOver()) {
        outcome_ = drawBy(Termination::DrawAgreement);
    }
}

void Game::flagFall(Color side) {
    if (!isOver()) {
        outcome_ = lacksMatingMaterial(position(), ~side) ? drawBy(Termination::Timeout)
                                                          : winFor(~side, Termination::Timeout);
    }
}

void Game::adjudicate(GameResult result) {
    if (!isOver() && result != GameResult::Ongoing) {
        outcome_ = {result, Termination::Unspecified};
    }
}

/// Applies the rules in FIDE's order of precedence: checkmate and stalemate end the game even on
/// the move that would otherwise complete a draw by repetition or move count.
void Game::updateOutcome() {
    const Position& current = position();
    const bool automatic = drawClaims_ == DrawClaims::Automatic;
    const int repeated = repetitions();

    if (legalMoves(current).empty()) {
        outcome_ = current.inCheck() ? winFor(~current.sideToMove(), Termination::Checkmate)
                                     : drawBy(Termination::Stalemate);
    } else if (lacksMatingMaterial(current, Color::White) &&
               lacksMatingMaterial(current, Color::Black)) {
        outcome_ = drawBy(Termination::InsufficientMaterial);
    } else if (repeated >= 5) {
        outcome_ = drawBy(Termination::FivefoldRepetition);
    } else if (current.halfmoveClock() >= 150) {
        outcome_ = drawBy(Termination::SeventyFiveMoveRule);
    } else if (automatic && repeated >= 3) {
        outcome_ = drawBy(Termination::ThreefoldRepetition);
    } else if (automatic && current.halfmoveClock() >= 100) {
        outcome_ = drawBy(Termination::FiftyMoveRule);
    } else {
        outcome_ = {};
    }
}

/// How often the current position has occurred, counting itself. Only positions since the last
/// capture or pawn move, with the same side to move, can be the same.
int Game::repetitions() const noexcept {
    const std::uint64_t key = position().key();
    const std::size_t last = positions_.size() - 1;
    const auto reversible = std::min(static_cast<std::size_t>(position().halfmoveClock()), last);
    int count = 1;
    for (std::size_t back = 2; back <= reversible; back += 2) {
        if (positions_[last - back].key() == key) {
            ++count;
        }
    }
    return count;
}

} // namespace theia::core
