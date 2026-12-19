#pragma once

#include <cstdint>
#include <expected>
#include <functional>
#include <memory>
#include <string>

namespace theia::ui {

/// What a frame asks of the next one.
enum class NextFrame : std::uint8_t {
    OnEvent,     ///< Sleep until input, a resize or an explicit wake-up arrives.
    Immediately, ///< Draw again at the display's refresh rate (animations).
};

struct WindowSpec {
    std::string title;
    int width; ///< Client size at 100 % display scaling; scaled up on high-DPI monitors.
    int height;
    int minWidth; ///< The smallest client size, also at 100 %.
    int minHeight;
};

/// The application window: GLFW, an OpenGL 3.3 core context and Dear ImGui, owned together.
///
/// GLFW and ImGui are process-wide libraries, so only one Window may exist at a time.
class Window {
public:
    [[nodiscard]] static std::expected<Window, std::string> create(const WindowSpec& spec);

    Window(Window&&) noexcept;
    Window& operator=(Window&&) noexcept;
    ~Window();

    /// Runs the event loop until the user closes the window. `frame` builds the UI: it is called
    /// once per drawn frame, between ImGui::NewFrame() and ImGui::Render(). While every frame
    /// returns NextFrame::OnEvent the loop sleeps, so an idle window uses no CPU.
    void run(std::move_only_function<NextFrame()> frame);

    /// Makes a sleeping window draw a frame. May be called from any thread.
    static void wake() noexcept;

private:
    struct State;

    explicit Window(std::unique_ptr<State> state) noexcept;

    std::unique_ptr<State> state_;
};

} // namespace theia::ui
