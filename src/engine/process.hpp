#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace theia::engine {

/// A child program whose standard input and output are pipes to this one.
///
/// The child runs in a job that Windows ends together with the Process object, and also when this
/// program exits for any reason, so a crash here never leaves an engine running.
///
/// One thread may block in read() while another calls write().
class Process {
public:
    /// Starts `program` in its own folder. The error is a message fit to show the user.
    [[nodiscard]] static std::expected<Process, std::string>
    start(const std::filesystem::path& program);

    Process(Process&&) noexcept;
    Process& operator=(Process&&) noexcept;
    ~Process();

    /// Writes all of `text` to the child's input; false if the child no longer reads it.
    bool write(std::string_view text) noexcept;

    /// Waits for output from the child and copies what is there into `buffer`. Returns how many
    /// bytes it copied: 0 once the child has exited and all its output has been read.
    [[nodiscard]] std::size_t read(std::span<char> buffer) noexcept;

    /// Waits up to `timeout` for the child to exit; returns whether it has.
    bool waitForExit(std::chrono::milliseconds timeout) noexcept;

    /// Ends the child at once.
    void terminate() noexcept;

    /// The child's exit code, once it has exited.
    [[nodiscard]] std::optional<std::uint32_t> exitCode() const noexcept;

private:
    struct Handles;

    explicit Process(std::unique_ptr<Handles> handles) noexcept;

    std::unique_ptr<Handles> handles_;
};

} // namespace theia::engine
