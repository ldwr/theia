#pragma once

#include "core/move.hpp"
#include "core/position.hpp"
#include "core/types.hpp"

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace theia::core {

enum class GameResult : std::uint8_t { Ongoing, WhiteWins, BlackWins, Draw };

enum class Termination : std::uint8_t {
    None,
    Checkmate,
    Stalemate,
    InsufficientMaterial,
    ThreefoldRepetition,
    FivefoldRepetition,
    FiftyMoveRule,
    SeventyFiveMoveRule,
    Resignation,
    DrawAgreement,
    Timeout,
    Unspecified, ///< A result recorded without a reason, e.g. read from a PGN.
};

struct GameOutcome {
    GameResult result = GameResult::Ongoing;
    Termination termination = Termination::None;

    friend constexpr bool operator==(GameOutcome, GameOutcome) noexcept = default;
};

/// The outcome as a sentence, such as "White wins by checkmate."; empty while the game is on.
[[nodiscard]] std::string_view describe(GameOutcome outcome) noexcept;

/// When the threefold-repetition and fifty-move draws end a game. Under FIDE rules they must be
/// claimed; fivefold repetition and the 75-move rule end it automatically either way.
enum class DrawClaims : std::uint8_t {
    Automatic, ///< Claimed at once, as online play does. For games played in the app.
    Never,     ///< Not claimed. For imported games, which often play on past such a draw.
};

/// Whether `color` could not checkmate even with the opponent's help (FIDE's "dead position"
/// test for one side, as used when a flag falls).
[[nodiscard]] bool lacksMatingMaterial(const Position& position, Color color) noexcept;

/// A game: its positions, the moves between them and how it ended.
class Game {
public:
    explicit Game(const Position& start = Position::startingPosition(),
                  DrawClaims drawClaims = DrawClaims::Automatic);

    [[nodiscard]] const Position& position() const noexcept { return positions_.back(); }
    [[nodiscard]] const Position& startingPosition() const noexcept { return positions_.front(); }
    /// positions()[i] is the position before moves()[i]; there is one more position than moves.
    [[nodiscard]] std::span<const Position> positions() const noexcept { return positions_; }
    [[nodiscard]] std::span<const Move> moves() const noexcept { return moves_; }

    [[nodiscard]] GameOutcome outcome() const noexcept { return outcome_; }
    [[nodiscard]] bool isOver() const noexcept { return outcome_.result != GameResult::Ongoing; }

    /// Plays `move` if the game is still on and the move is legal; returns whether it did.
    [[nodiscard]] bool play(Move move);
    /// Takes back the last move, reopening the game if it had ended.
    void undo();

    void resign(Color side);
    void agreeDraw();
    /// `side` ran out of time: a loss, or a draw if the opponent cannot possibly mate.
    void flagFall(Color side);
    /// Records a result reached outside the rules, such as one read from a PGN.
    void adjudicate(GameResult result);

private:
    void updateOutcome();
    [[nodiscard]] int repetitions() const noexcept;

    std::vector<Position> positions_;
    std::vector<Move> moves_;
    GameOutcome outcome_;
    DrawClaims drawClaims_;
};

} // namespace theia::core
