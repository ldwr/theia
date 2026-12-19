#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>

namespace theia::ui {

enum class Sound : std::uint8_t { Move, Capture, Check, GameEnd };

/// Plays the app's sounds on its own thread, which sleeps while nothing is playing. Without a
/// sound device, or if a file is missing, it stays silent.
class Audio {
public:
    /// Returns at once; the device is opened and the files in `folder` are read in the background.
    explicit Audio(std::filesystem::path folder);

    Audio(Audio&&) noexcept;
    Audio& operator=(Audio&&) noexcept;
    ~Audio();

    /// Plays `sound` as soon as possible.
    void play(Sound sound);

private:
    struct State;

    std::unique_ptr<State> state_;
};

} // namespace theia::ui
