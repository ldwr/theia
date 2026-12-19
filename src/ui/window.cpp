#include "ui/window.hpp"

#include "ui/theme.hpp"

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cstdio>
#include <format>
#include <string_view>
#include <utility>

namespace theia::ui {
namespace {

constexpr int kGlVersionMajor = 3;
constexpr int kGlVersionMinor = 3;
constexpr const char* kGlslVersion = "#version 330 core";

// After input, ImGui needs a few frames to settle: hover state follows the mouse one frame late,
// and auto-sized windows measure themselves on their first frame. The loop draws this many frames
// after every wake-up before it sleeps again.
constexpr int kSettleFrames = 3;

std::string glfwErrorText(std::string_view what) {
    const char* description = nullptr;
    glfwGetError(&description);
    return std::format("{}: {}", what, description != nullptr ? description : "unknown GLFW error");
}

/// Owns glfwInit() / glfwTerminate().
class GlfwSession {
public:
    [[nodiscard]] static std::expected<GlfwSession, std::string> start() {
        glfwSetErrorCallback([](int code, const char* description) {
            std::fprintf(stderr, "GLFW error %#x: %s\n", static_cast<unsigned>(code), description);
        });
        if (glfwInit() == GLFW_FALSE) {
            return std::unexpected(glfwErrorText("cannot initialise GLFW"));
        }
        return GlfwSession{};
    }

    GlfwSession(GlfwSession&& other) noexcept : active_(std::exchange(other.active_, false)) {}
    GlfwSession& operator=(GlfwSession&&) = delete;
    ~GlfwSession() {
        if (active_) {
            glfwTerminate();
        }
    }

private:
    GlfwSession() = default;

    bool active_ = true;
};

struct GlfwWindowDeleter {
    void operator()(GLFWwindow* window) const noexcept { glfwDestroyWindow(window); }
};
using GlfwWindow = std::unique_ptr<GLFWwindow, GlfwWindowDeleter>;

/// Owns the ImGui context and its GLFW and OpenGL 3 backends.
class ImGuiSession {
public:
    [[nodiscard]] static std::expected<ImGuiSession, std::string> start(GLFWwindow* window) {
        IMGUI_CHECKVERSION();
        ImGuiContext* context = ImGui::CreateContext();

        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr; // The layout is fixed by the app; nothing to persist.
        io.LogFilename = nullptr;
        applyTheme(ImGui::GetStyle());

        if (!ImGui_ImplGlfw_InitForOpenGL(window, true)) {
            ImGui::DestroyContext(context);
            return std::unexpected("cannot initialise the ImGui GLFW backend");
        }
        if (!ImGui_ImplOpenGL3_Init(kGlslVersion)) {
            ImGui_ImplGlfw_Shutdown();
            ImGui::DestroyContext(context);
            return std::unexpected("cannot initialise the ImGui OpenGL backend");
        }
        return ImGuiSession{context};
    }

    ImGuiSession(ImGuiSession&& other) noexcept
        : context_(std::exchange(other.context_, nullptr)) {}
    ImGuiSession& operator=(ImGuiSession&&) = delete;
    ~ImGuiSession() {
        if (context_ != nullptr) {
            ImGui_ImplOpenGL3_Shutdown();
            ImGui_ImplGlfw_Shutdown();
            ImGui::DestroyContext(context_);
        }
    }

private:
    explicit ImGuiSession(ImGuiContext* context) noexcept : context_(context) {}

    ImGuiContext* context_;
};

/// ImGui trickles input through its queue: a press and release that arrive together are applied
/// on separate frames. Sleeping with events still queued would leave a click half-delivered.
bool hasQueuedInput() {
    return !ImGui::GetCurrentContext()->InputEventsQueue.empty();
}

/// Sets the live ImGui style to `base` scaled for a monitor with the given content scale.
void applyContentScale(const ImGuiStyle& base, float scale) {
    ImGuiStyle& style = ImGui::GetStyle();
    style = base;
    style.ScaleAllSizes(scale);
    style.FontScaleDpi = scale;
}

} // namespace

// Lives on the heap so its address is stable: GLFW callbacks reach it via the user pointer.
// Members are destroyed in reverse order: ImGui, then the window, then GLFW itself.
struct Window::State {
    GlfwSession glfw;
    GlfwWindow window;
    ImGuiSession imgui;
    ImGuiStyle baseStyle; // Unscaled; the live style is this scaled to the monitor's DPI.
    int minWidth;         // Unscaled, like the style.
    int minHeight;
    std::move_only_function<NextFrame()> frame;
    NextFrame next = NextFrame::OnEvent;
    bool drawing = false;

    static State& of(GLFWwindow* window) {
        return *static_cast<State*>(glfwGetWindowUserPointer(window));
    }

    [[nodiscard]] bool minimized() const {
        return glfwGetWindowAttrib(window.get(), GLFW_ICONIFIED) == GLFW_TRUE;
    }

    /// Adapts the style and the smallest window size to a monitor with the given content scale.
    void setContentScale(float scale) const {
        applyContentScale(baseStyle, scale);
        const auto scaled = [scale](int length) {
            return static_cast<int>(static_cast<float>(length) * scale);
        };
        glfwSetWindowSizeLimits(window.get(), scaled(minWidth), scaled(minHeight), GLFW_DONT_CARE,
                                GLFW_DONT_CARE);
    }

    void drawFrame() {
        // A frame may open a system dialog, whose own message loop can ask for a redraw.
        if (drawing) {
            return;
        }
        drawing = true;
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        next = frame();
        ImGui::Render();

        int width = 0;
        int height = 0;
        glfwGetFramebufferSize(window.get(), &width, &height);
        glViewport(0, 0, width, height);
        const ImVec4 background = ImGui::GetStyleColorVec4(ImGuiCol_WindowBg);
        glClearColor(background.x, background.y, background.z, 1.0F);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window.get());
        drawing = false;
    }
};

std::expected<Window, std::string> Window::create(const WindowSpec& spec) {
    auto glfw = GlfwSession::start();
    if (!glfw) {
        return std::unexpected(std::move(glfw.error()));
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, kGlVersionMajor);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, kGlVersionMinor);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
    // Hidden until the first frame is drawn, so it never flashes blank.
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);

    GlfwWindow window{
        glfwCreateWindow(spec.width, spec.height, spec.title.c_str(), nullptr, nullptr)};
    if (!window) {
        return std::unexpected(glfwErrorText("cannot create the window"));
    }
    glfwMakeContextCurrent(window.get());
    glfwSwapInterval(1);

    auto imgui = ImGuiSession::start(window.get());
    if (!imgui) {
        return std::unexpected(std::move(imgui.error()));
    }

    auto state = std::make_unique<State>(State{
        .glfw = std::move(*glfw),
        .window = std::move(window),
        .imgui = std::move(*imgui),
        .baseStyle = ImGui::GetStyle(),
        .minWidth = spec.minWidth,
        .minHeight = spec.minHeight,
        .frame = {},
    });

    GLFWwindow* handle = state->window.get();
    glfwSetWindowUserPointer(handle, state.get());

    // Windows runs a modal loop while the user drags the window edge; redrawing from the refresh
    // callback keeps the content live during the resize instead of stretching a stale frame.
    glfwSetWindowRefreshCallback(handle, [](GLFWwindow* w) {
        State& s = State::of(w);
        if (s.frame) {
            s.drawFrame();
        }
    });
    glfwSetWindowContentScaleCallback(handle, [](GLFWwindow* w, float xScale, float /*yScale*/) {
        State::of(w).setContentScale(xScale);
    });

    float xScale = 1.0F;
    float yScale = 1.0F;
    glfwGetWindowContentScale(handle, &xScale, &yScale);
    state->setContentScale(xScale);

    return Window{std::move(state)};
}

Window::Window(std::unique_ptr<State> state) noexcept : state_(std::move(state)) {}
Window::Window(Window&&) noexcept = default;
Window& Window::operator=(Window&&) noexcept = default;
Window::~Window() = default;

void Window::run(std::move_only_function<NextFrame()> frame) {
    State& s = *state_;
    s.frame = std::move(frame);

    s.drawFrame();
    glfwShowWindow(s.window.get());

    int settleFrames = kSettleFrames;
    while (glfwWindowShouldClose(s.window.get()) == GLFW_FALSE) {
        const bool idle = s.next == NextFrame::OnEvent && settleFrames == 0 && !hasQueuedInput();
        if (idle || s.minimized()) {
            glfwWaitEvents();
            settleFrames = kSettleFrames;
        } else {
            glfwPollEvents();
        }
        if (!s.minimized()) {
            s.drawFrame();
            settleFrames = std::max(settleFrames - 1, 0);
        }
    }

    s.frame = nullptr;
}

void Window::wake() noexcept {
    glfwPostEmptyEvent();
}

} // namespace theia::ui
