#include "ui/audio.hpp"

#include <miniaudio.h>

#include <array>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <stop_token>
#include <thread>
#include <utility>

namespace theia::ui {
namespace {

using namespace std::chrono_literals;

/// File names in the order of Sound.
constexpr std::array<const wchar_t*, 4> kFiles = {L"move.wav", L"capture.wav", L"check.wav",
                                                  L"end.wav"};

/// Longer than the longest sound: when nothing has been played for this long, all is quiet.
constexpr auto kQuietAfter = 2s;

/// The sound device and the sounds, decoded and ready. Used by one thread only.
class Speaker {
public:
    explicit Speaker(const std::filesystem::path& folder) {
        ma_engine_config config = ma_engine_config_init();
        config.noAutoStart = MA_TRUE;
        if (ma_engine_init(&config, &engine_) != MA_SUCCESS) {
            return;
        }
        hasDevice_ = true;
        for (std::size_t i = 0; i < kFiles.size(); ++i) {
            constexpr ma_uint32 kFlags =
                MA_SOUND_FLAG_DECODE | MA_SOUND_FLAG_NO_PITCH | MA_SOUND_FLAG_NO_SPATIALIZATION;
            loaded_[i] = ma_sound_init_from_file_w(&engine_, (folder / kFiles[i]).c_str(), kFlags,
                                                   nullptr, nullptr, &sounds_[i]) == MA_SUCCESS;
        }
    }

    Speaker(const Speaker&) = delete;
    Speaker& operator=(const Speaker&) = delete;

    ~Speaker() {
        for (std::size_t i = 0; i < kFiles.size(); ++i) {
            if (loaded_[i]) {
                ma_sound_uninit(&sounds_[i]);
            }
        }
        if (hasDevice_) {
            ma_engine_uninit(&engine_);
        }
    }

    void play(Sound sound) {
        const auto index = static_cast<std::size_t>(std::to_underlying(sound));
        if (!loaded_[index]) {
            return;
        }
        ma_sound_seek_to_pcm_frame(&sounds_[index], 0);
        ma_sound_start(&sounds_[index]);
        ma_engine_start(&engine_);
    }

    /// Stops the device, which otherwise keeps asking for samples of silence.
    void rest() {
        if (hasDevice_) {
            ma_engine_stop(&engine_);
        }
    }

private:
    ma_engine engine_{};
    std::array<ma_sound, kFiles.size()> sounds_{};
    std::array<bool, kFiles.size()> loaded_{};
    bool hasDevice_ = false;
};

} // namespace

struct Audio::State {
    explicit State(std::filesystem::path soundFolder)
        : folder(std::move(soundFolder)),
          thread([this](const std::stop_token& stop) { run(stop); }) {}

    void run(const std::stop_token& stop) {
        Speaker speaker{folder};
        const auto isRequested = [this] { return requested; };
        std::unique_lock lock{mutex};
        while (arrived.wait(lock, stop, isRequested)) {
            do {
                const Sound sound = next;
                requested = false;
                lock.unlock();
                speaker.play(sound);
                lock.lock();
            } while (arrived.wait_for(lock, stop, kQuietAfter, isRequested));
            speaker.rest();
        }
    }

    std::filesystem::path folder;

    std::mutex mutex; // Guards `requested` and `next`.
    std::condition_variable_any arrived;
    bool requested = false;
    Sound next = Sound::Move;

    std::jthread thread; // Last: it stops before anything it uses is destroyed.
};

Audio::Audio(std::filesystem::path folder) : state_(std::make_unique<State>(std::move(folder))) {}
Audio::Audio(Audio&&) noexcept = default;
Audio& Audio::operator=(Audio&&) noexcept = default;
Audio::~Audio() = default;

void Audio::play(Sound sound) {
    {
        const std::scoped_lock lock{state_->mutex};
        state_->requested = true;
        state_->next = sound;
    }
    state_->arrived.notify_one();
}

} // namespace theia::ui
