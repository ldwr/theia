#pragma once

#include "engine/uci_engine.hpp"

#include <doctest/doctest.h>

#include <chrono>
#include <variant>
#include <vector>

namespace theia::engine::test {

/// The engine's events up to and including the first of type `Last`, failing the test if it
/// does not arrive in time or the engine crashes first.
template <typename Last>
std::vector<EngineEvent> eventsUntil(UciEngine& engine,
                                     std::chrono::milliseconds timeout = std::chrono::seconds{10}) {
    std::vector<EngineEvent> collected;
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline) {
        const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
            deadline - std::chrono::steady_clock::now());
        for (EngineEvent& event : engine.waitForEvents(remaining)) {
            collected.push_back(std::move(event));
            if (std::holds_alternative<Last>(collected.back())) {
                return collected;
            }
            if (const auto* crash = std::get_if<Crashed>(&collected.back())) {
                FAIL(crash->reason);
            }
        }
    }
    FAIL("the engine did not answer in time");
    return collected;
}

} // namespace theia::engine::test
