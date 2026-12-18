#pragma once

#include "core/types.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

/// Zobrist hashing: a position's key is the XOR of one random number per feature it has, so a
/// move updates the key with a handful of XORs. The numbers are generated at compile time.
namespace theia::core::zobrist {

struct Keys {
    std::array<std::array<std::uint64_t, kSquareCount>, kPieceCount> pieceOn;
    std::array<std::uint64_t, kCastlingRightsCount> castling; ///< Zero for no rights.
    std::array<std::uint64_t, 8> enPassantFile;
    std::uint64_t blackToMove;
};

namespace detail {

/// SplitMix64: a small, well-distributed generator, good enough for hash keys.
constexpr std::uint64_t nextRandom(std::uint64_t& state) noexcept {
    state += 0x9E37'79B9'7F4A'7C15ULL;
    std::uint64_t z = state;
    z = (z ^ (z >> 30U)) * 0xBF58'476D'1CE4'E5B9ULL;
    z = (z ^ (z >> 27U)) * 0x94D0'49BB'1331'11EBULL;
    return z ^ (z >> 31U);
}

constexpr Keys makeKeys() noexcept {
    std::uint64_t state = 0x7E1A'C4E5'5EED'0001ULL;
    Keys keys{};
    for (auto& squares : keys.pieceOn) {
        for (std::uint64_t& key : squares) {
            key = nextRandom(state);
        }
    }
    for (std::size_t rights = 1; rights < kCastlingRightsCount; ++rights) {
        keys.castling[rights] = nextRandom(state);
    }
    for (std::uint64_t& key : keys.enPassantFile) {
        key = nextRandom(state);
    }
    keys.blackToMove = nextRandom(state);
    return keys;
}

} // namespace detail

inline constexpr Keys kKeys = detail::makeKeys();

} // namespace theia::core::zobrist
