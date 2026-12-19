#pragma once

#include <chrono>
#include <thread>

namespace theia::test {

/// Checks `condition` again and again until it holds; false if it does not within ten seconds.
template <typename Condition>
[[nodiscard]] bool waitUntil(Condition condition) {
    using namespace std::chrono_literals;
    const auto deadline = std::chrono::steady_clock::now() + 10s;
    while (!condition()) {
        if (std::chrono::steady_clock::now() > deadline) {
            return false;
        }
        std::this_thread::yield(); // A sleep would last a whole tick of the system timer.
    }
    return true;
}

} // namespace theia::test
