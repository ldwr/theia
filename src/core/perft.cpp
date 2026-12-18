#include "core/perft.hpp"

#include "core/movegen.hpp"

namespace theia::core {

std::uint64_t perft(const Position& position, int depth) noexcept {
    if (depth == 0) {
        return 1;
    }
    const MoveList moves = legalMoves(position);
    if (depth == 1) {
        return moves.size();
    }
    std::uint64_t sequences = 0;
    for (const Move move : moves) {
        sequences += perft(position.after(move), depth - 1);
    }
    return sequences;
}

} // namespace theia::core
