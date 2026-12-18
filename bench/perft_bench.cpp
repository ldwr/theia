// Measures the core against its performance budgets: perft speed, legal move generation and
// making a move. Run the release build; the numbers go into each milestone's notes.

#include "core/attacks.hpp"
#include "core/movegen.hpp"
#include "core/perft.hpp"
#include "core/position.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string_view>

using namespace theia::core;

namespace {

using Clock = std::chrono::steady_clock;

/// Keeps the optimiser from removing or hoisting work whose result is otherwise unused.
template <typename T>
void keep(T& value) {
    asm volatile("" : "+m"(value) : : "memory");
}

/// The fastest of `runs` timings of `work`, in seconds.
template <typename Work>
double fastest(int runs, Work&& work) {
    double best = 1e300;
    for (int run = 0; run < runs; ++run) {
        const auto start = Clock::now();
        work();
        best = std::min(best, std::chrono::duration<double>(Clock::now() - start).count());
    }
    return best;
}

Position fromFen(std::string_view fen) {
    const auto position = Position::fromFen(fen);
    if (!position) {
        std::fprintf(stderr, "%s\n", position.error().message.c_str());
        std::exit(1);
    }
    return *position;
}

struct Named {
    const char* name;
    std::string_view fen;
};

constexpr std::array<Named, 6> kPositions = {{
    {"start", kStartFen},
    {"kiwipete", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1"},
    {"position 3", "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1"},
    {"position 4", "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1"},
    {"position 5", "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8"},
    {"position 6", "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10"},
}};

void perftSpeed(const char* name, const Position& position, int depth, int runs) {
    std::uint64_t sequences = 0;
    const double seconds = fastest(runs, [&] {
        sequences = perft(position, depth);
        keep(sequences);
    });
    std::printf("  %-10s depth %d  %13llu  %7.3f s  %6.0f M/s\n", name, depth,
                static_cast<unsigned long long>(sequences), seconds,
                static_cast<double>(sequences) / seconds / 1e6);
}

} // namespace

int main() {
    const double tables = fastest(5, [] {
        auto rebuilt = std::make_unique<detail::AttackTables>();
        keep(*rebuilt);
    });
    std::printf("Attack tables built in %.3f ms\n\n", tables * 1e3);

    std::printf("Perft (bulk counting, one thread, best of 3)\n");
    perftSpeed("start", fromFen(kStartFen), 6, 3);
    perftSpeed("kiwipete", fromFen(kPositions[1].fen), 5, 3);

    constexpr int kRepeats = 2'000'000;
    std::printf("\nPer position, best of 5 x %d\n", kRepeats);
    std::printf("  %-10s  %6s  %12s  %12s\n", "", "moves", "legalMoves", "after(move)");
    for (const Named& named : kPositions) {
        Position position = fromFen(named.fen);
        const MoveList moves = legalMoves(position);

        const double generate = fastest(5, [&] {
            for (int i = 0; i < kRepeats; ++i) {
                keep(position);
                MoveList generated = legalMoves(position);
                keep(generated);
            }
        });
        const double make = fastest(5, [&] {
            for (int i = 0; i < kRepeats; ++i) {
                keep(position);
                Position next = position.after(moves[static_cast<std::size_t>(i) % moves.size()]);
                keep(next);
            }
        });
        std::printf("  %-10s  %6zu  %9.1f ns  %9.1f ns\n", named.name, moves.size(),
                    generate / kRepeats * 1e9, make / kRepeats * 1e9);
    }
}
