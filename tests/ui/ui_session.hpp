#pragma once

#include <imgui.h>

#include <functional>
#include <initializer_list>
#include <utility>

namespace theia::test {

/// A Dear ImGui context without a window: frames are built but never shown, and the mouse and
/// keyboard are whatever the test says. Every input is followed by a frame, as in the app. Only one
/// may exist at a time.
class UiSession {
public:
    /// `frame` builds the UI, between ImGui::NewFrame() and ImGui::Render().
    UiSession(ImVec2 size, std::function<void()> frame) : frame_(std::move(frame)) {
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = size;
        io.IniFilename = nullptr;
        // Glyphs are rasterised on demand, for a renderer that does not exist.
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    }

    /// Builds one frame, `seconds` after the last.
    void draw(float seconds = 1.0F / 60.0F) {
        ImGui::GetIO().DeltaTime = seconds;
        ImGui::NewFrame();
        frame_();
        ImGui::Render();
    }

    void moveTo(ImVec2 point) {
        ImGui::GetIO().AddMousePosEvent(point.x, point.y);
        draw();
    }

    void press(ImVec2 point, ImGuiMouseButton button = ImGuiMouseButton_Left) {
        moveTo(point);
        ImGui::GetIO().AddMouseButtonEvent(button, true);
        draw();
    }

    void release(ImVec2 point, ImGuiMouseButton button = ImGuiMouseButton_Left) {
        moveTo(point);
        ImGui::GetIO().AddMouseButtonEvent(button, false);
        draw();
    }

    void click(ImVec2 point, ImGuiMouseButton button = ImGuiMouseButton_Left) {
        press(point, button);
        release(point, button);
    }

    void drag(ImVec2 from, ImVec2 to, ImGuiMouseButton button = ImGuiMouseButton_Left) {
        press(from, button);
        release(to, button);
    }

    void tap(ImGuiKey key) {
        for (const bool down : {true, false}) {
            ImGui::GetIO().AddKeyEvent(key, down);
            draw();
        }
    }

private:
    /// First member, so ImGui exists before the constructor's body and until the end.
    struct Context {
        Context() { ImGui::CreateContext(); }
        Context(const Context&) = delete;
        Context& operator=(const Context&) = delete;
        ~Context() { ImGui::DestroyContext(); }
    } context_;

    std::function<void()> frame_;
};

} // namespace theia::test
